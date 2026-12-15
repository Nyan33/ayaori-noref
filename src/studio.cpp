// SPDX-License-Identifier: AGPL-3.0-only
#include "studio.hpp"
#include <algorithm>
#include "voice.hpp"
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QShortcut>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QSignalBlocker>

namespace nr::ui {
Studio::Studio(QString presetDir,bool simulate,bool embedded)
    :hosted(embedded),root(embedded?QString():std::move(presetDir)),sound(simulate) {
    jobs.setMaxThreadCount(1);
    if(hosted){
        setObjectName("noRefStudio");
        setLocale(QLocale(QLocale::English,QLocale::UnitedStates));
        ui::style(*this);
    }
    sound.changed=[this]{updateMic();};
    sound.error=[this](QString why){recording=-1;updateMic();notice(why,true);};
    sound.recorded=[this](Wave data){captured(std::move(data));};
    setWindowTitle("NoRef");setMinimumSize(870,580);
    auto bg=new Backdrop;setCentralWidget(bg);
    auto main=new QVBoxLayout(bg);main->setContentsMargins(0,0,0,0);main->setSpacing(0);
    auto header=new Plate;header->setObjectName("header");main->addWidget(header);
    auto top=new QHBoxLayout(header);top->setContentsMargins(12,0,20,0);top->setSpacing(9);
    top->addWidget(new Logo);top->addSpacing(4);
    presets=new Selector;presets->setObjectName("presets");
    presets->setAccessibleName(hosted?"NoRef project":"Presets");presets->setMinimumWidth(220);
    presets->setPlaceholderText(hosted?"Open .noref project":"Select preset");top->addWidget(presets,1);
    auto add=glyph("add",Glyph::New,"Create new");top->addWidget(add);
    auto read=glyph("open",Glyph::Open,"Open .noref");top->addWidget(read);
    saveButton=glyph("save",Glyph::Save,"Save • Ctrl+S");top->addWidget(saveButton);
    top->addSpacing(12);
    auto monitor=new Encoder("volume","Monitor level",0,100,65,65);
    monitor->setFixedSize(72,72);
    auto out=new QVBoxLayout;out->setSpacing(1);out->addWidget(label("MONITOR",11,dim,800));
    auto gain=label("65%",16,butter,800);out->addWidget(gain);top->addLayout(out);top->addWidget(monitor);
    connect(monitor,&QDial::valueChanged,this,[this,gain](int value){
        sound.setVolume(value);gain->setText(QString::number(value)+"%");
    });
    saveAsButton=glyph("saveAs",Glyph::Export,"Save as • Ctrl+Shift+S");top->insertWidget(top->indexOf(saveButton)+1,saveAsButton);
    connect(saveAsButton,&QPushButton::clicked,this,[this]{saveAs();});
    connect(new QShortcut(QKeySequence::SaveAs,this),&QShortcut::activated,saveAsButton,&QPushButton::click);
    saveButton->setEnabled(false);
    connect(add,&QPushButton::clicked,this,[this]{create();});
    connect(read,&QPushButton::clicked,this,[this]{
        auto file=QFileDialog::getOpenFileName(this,"Open",root,"NoRef (*.noref)",nullptr,QFileDialog::DontUseNativeDialog);
        if(!file.isEmpty())open(file);
    });
    connect(saveButton,&QPushButton::clicked,this,[this]{write();});
    connect(new QShortcut(QKeySequence::Save,this),&QShortcut::activated,this,[this]{if(!song.name.isEmpty())write();});
    connect(new QShortcut(QKeySequence::New,this),&QShortcut::activated,this,[this]{create();});
    connect(new QShortcut(QKeySequence::Open,this),&QShortcut::activated,read,&QPushButton::click);
    connect(presets,qOverload<int>(&QComboBox::activated),this,[this](int index){
        if(index==0)create();
        else if(hosted && index==1)findChild<QPushButton*>("open")->click();
        else if(index>0 && !presets->itemData(index).toString().isEmpty())open(presets->itemData(index).toString());
        refreshList();
    });
    page=new QVBoxLayout;page->setContentsMargins(18,16,18,8);main->addLayout(page,1);
    status=label("48 kHz   •   mono",12,dim);status->setContentsMargins(22,4,10,9);main->addWidget(status);
    if(hosted)status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    refreshList();home();
}
Studio::~Studio(){
    syncPanel={};
    sound.stop();
    jobs.waitForDone();
}
void Studio::notice(QString text,bool fail){
    status->setText(text);status->setToolTip(text);
    status->setStyleSheet(QString("color:%1").arg(fail?pink.name():white.name()));
}
void Studio::refreshList(){
    auto lock=QSignalBlocker(presets);
    presets->clear();presets->addItem(icon(Glyph::New,sky),"Create new");
    if(hosted)presets->addItem(icon(Glyph::Open,white),"Open .noref…");
    else for(const auto& f:QDir(root).entryInfoList({"*.noref"},QDir::Files|QDir::NoSymLinks,QDir::Time))
        presets->addItem(f.completeBaseName(),f.absoluteFilePath());
    if(!path.isEmpty()&&presets->findData(path)<0)presets->addItem(song.name,path);
    if(!path.isEmpty())presets->setItemText(presets->findData(path),song.name);
    if(path.isEmpty()&&!song.name.isEmpty()){
        presets->addItem(song.name+"   /   draft");
        presets->setCurrentIndex(presets->count()-1);
    }else presets->setCurrentIndex(path.isEmpty()?-1:presets->findData(path));
    saveButton->setEnabled(!song.name.isEmpty());saveAsButton->setEnabled(!song.name.isEmpty());
}
bool Studio::leave(){
    if(rendering){notice("Wait for the render to finish.");return false;}
    if(sound.capture.active()&&QMessageBox::question(this,"Stop recording?",
        "Discard the current recording?",QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Discard)return false;
    halt();if(!dirty)return true;
    auto b=QMessageBox::question(this,"NoRef","Save your changes?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    return b==QMessageBox::Discard||(b==QMessageBox::Save&&write());
}
void Studio::create(){
    if(!leave())return;
    bool ok=false;
    auto name=QInputDialog::getText(this,hosted?"New project":"New preset",hosted?"Project name":"Preset name",QLineEdit::Normal,"",&ok).trimmed();
    if(!ok)return;
    if(name.isEmpty()||name.size()>48||name.startsWith('.')||name.endsWith('.')||
            name.contains(QRegularExpression(R"([\\/:*?"<>|])"))){notice("Choose a valid name without file path characters.",true);return;}
    if(hosted){
        closer();song=Session{};song.name=name;path.clear();selected=0;resetCuts();
        changed();refreshList();edit();notice("Draft only. Save a .noref to keep the original takes.");
        return;
    }
    auto file=QDir(root).absoluteFilePath(name+".noref");
    if(QFileInfo::exists(file)){notice("A preset with this name already exists.",true);return;}
    try{
        Session fresh;fresh.name=name;require(QDir().mkpath(root),"Preset folder is unavailable");
        save(fresh,file);open(file,false);
    }catch(const std::exception& e){notice(e.what(),true);}
}
void Studio::open(QString file,bool ask){
    if(file==path|| (ask&&!leave()))return;
    try{
        auto ready=load(file);closer();song=std::move(ready);path=file;dirty=false;resetCuts();selected=0;
        setWindowTitle("NoRef   /   "+song.name);refreshList();
        const bool onlyBank=(song.a.audio||song.b.audio)&&
            std::none_of(song.takes.begin(),song.takes.end(),[](auto& t){return bool(t.raw);});
        if(onlyBank)deck(!song.a.audio);else edit();
        notice(song.name+"   •   48 kHz");
    }catch(const std::exception& e){notice(e.what(),true);}
}
bool Studio::write(){
    if(rendering)return false;
    if(sound.capture.active()){notice("Finish recording before saving.",true);return false;}
    if(path.isEmpty())return saveAs();
    try{save(song,path);dirty=false;setWindowTitle("NoRef   /   "+song.name);notice("Saved: "+QFileInfo(path).fileName());return true;}
    catch(const std::exception& e){notice(e.what(),true);return false;}
}
bool Studio::saveAs(){
    if(sound.capture.active()||rendering||song.name.isEmpty()){notice("Finish the current operation before saving.",true);return false;}
    QFileDialog dialog(this,hosted?"Save NoRef project as":"Save preset as",path.isEmpty()?QString():QFileInfo(path).absolutePath(),"NoRef (*.noref)");
    dialog.setOption(QFileDialog::DontUseNativeDialog,true);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("noref");
    dialog.selectFile(path.isEmpty()?song.name+".noref":QFileInfo(path).completeBaseName()+" copy.noref");
    if(dialog.exec()!=QDialog::Accepted)return false;
    const auto dst=dialog.selectedFiles().first();
    if(QFileInfo(dst).suffix().compare("noref",Qt::CaseInsensitive)){
        notice("Use the .noref extension for a project.",true);return false;
    }
    try{
        Session pending=song;pending.name=QFileInfo(dst).completeBaseName();
        save(pending,dst);path=dst;song.name=pending.name;dirty=false;
        refreshList();setWindowTitle("NoRef   /   "+song.name);notice("Saved: "+QFileInfo(path).fileName());
        return true;
    }catch(const std::exception& e){notice(e.what(),true);return false;}
}
void Studio::closer(){
    halt();mic={};extra={};tabs={};
    while(auto p=page->takeAt(0)){
        if(auto w=p->widget()){w->hide();w->deleteLater();}
        delete p;
    }
}
void Studio::keyPressEvent(QKeyEvent* e){
    if(e->key()==Qt::Key_Escape&&sound.busy()){halt();e->accept();return;}
    QMainWindow::keyPressEvent(e);
}
void Studio::closeEvent(QCloseEvent* e){
    // Native close in a companion hides the draft; the host owns destruction.
    if(hosted||leave())e->accept();else e->ignore();
}
void Studio::hideEvent(QHideEvent* e){
    if(hosted){++windowEpoch;halt();}
    QMainWindow::hideEvent(e);
}
void Studio::home(){
    auto box=new Plate;box->setObjectName("card");page->addWidget(box);
    auto row=new QHBoxLayout(box);row->setContentsMargins(42,22,42,22);
    auto col=new QVBoxLayout;row->addLayout(col,10);col->setSpacing(12);
    col->addStretch();
    auto title=label("New vocal set",39,white,900);
    col->addWidget(title);
    auto hint=label("Record five vowels for your chromatic.\nKeep extra syllables and shouts on Deck B.",16,dim,500);
    col->addWidget(hint);col->addSpacing(14);
    auto start=button("start","Create new","","primary");
    start->setFixedSize(218,50);start->setIcon(icon(Glyph::New,ink));
    connect(start,&QPushButton::clicked,this,[this]{create();});
    col->addWidget(start);col->addStretch();
    // The starter panel doubles as a recent-preset selector.
    auto right=new QVBoxLayout;row->addLayout(right,11);right->setSpacing(9);
    right->addStretch();
    auto recent=hosted?QFileInfoList():QDir(root).entryInfoList({"*.noref"},QDir::Files|QDir::NoSymLinks,QDir::Time);
    if(!recent.empty()){
        right->addWidget(label("RECENT PRESETS",12,butter,800));
        for(auto item:recent.mid(0,4)){
            auto jump=button("recent"+item.completeBaseName(),item.completeBaseName());
            right->addWidget(jump);
            connect(jump,&QPushButton::clicked,this,[this,item]{open(item.absoluteFilePath());});
        }
    }else{
        right->addWidget(label("VOICE BANKS",12,butter,800));
        right->addWidget(label("A     Chromatic notes",22,white));
        right->addWidget(label("B     Atonals",22,white));
        right->addSpacing(18);
        auto load=button("readHome",hosted?"Open project":"Open preset");
        load->setFixedSize(190,48);load->setIcon(icon(Glyph::Open,white));
        connect(load,&QPushButton::clicked,findChild<QPushButton*>("open"),&QPushButton::click);
        right->addWidget(load);
    }
    right->addStretch();
}

void Monitor::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);QRectF r=rect().adjusted(1,1,-1,-1);
    ui::screen(p,r);
    r.adjust(15,14,-15,-24);
    p.setFont(ui::font(11,700));
    const auto window=freeTime&&live&&live->active()?std::max(0.,live->seconds()-5):0.;
    for(int s=0;s<=5;++s){
        int x=int(r.left()+r.width()*s/5.);
        p.setPen(QColor("#354144"));p.drawLine(x,int(r.top()),x,int(r.bottom()));
        p.setPen(dim);p.drawText(QRect(x-16,int(r.bottom())+2,32,20),Qt::AlignCenter,QString::number(s+window,'f',window>0?1:0)+"s");
    }
    const bool running=live&&live->active();
    auto data=running?live->live():(audio?std::span<const float>(*audio):std::span<const float>{});
    if(freeTime&&running)data=data.last(std::min<size_t>(data.size(),5*live->frequency()));
    const double ratio=running?std::min(1.,live->seconds()/Seconds):(audio?1:0);
    const int w=std::lround(r.width()*ratio),mid=int(r.center().y());
    p.setPen(QPen(QColor("#2b383b"),1));p.drawLine(int(r.left()),mid,int(r.right()),mid);
    if(!running&&pitch.valid()){
        auto a=r.left()+w*double(pitch.first)/data.size();
        auto b=r.left()+w*double(pitch.last)/data.size();
        p.fillRect(QRectF(a,r.top(),b-a,r.height()),QColor(74,203,170,16));
        p.setPen(QPen(QColor("#64a99d"),2));p.drawLine(QPointF(a,r.top()),QPointF(b,r.top()));
    }
    if(w>0&&!data.empty()){
        p.setPen(QPen(running?pink:sky,1.35));
        for(int i=0;i<w;++i){
            const auto start=data.size()*i/w;
            const auto n=std::max<size_t>(1,data.size()*(i+1)/w-start);
            const auto [low,high]=std::minmax_element(data.begin()+start,data.begin()+start+n);
            double x=r.left()+i,amp=.49*r.height();
            p.drawLine(QPointF(x,mid-std::min(1.f,*high)*amp-.7),QPointF(x,mid-std::max(-1.f,*low)*amp+.7));
        }
    }
    if(running){
        p.setPen(QPen(butter,2));p.drawLine(QPointF(r.left()+w,r.top()),QPointF(r.left()+w,r.bottom()));
    }else if(data.empty()){
        p.setPen(dim);p.setFont(ui::font(14,700));p.drawText(r.adjusted(0,-37,0,-12),Qt::AlignCenter,freeTime?"Start your take. Stop when you like.":"Ready for a five-second take");
    }
}
void Studio::changed(){
    dirty=true;setWindowTitle("NoRef   /   "+song.name+" *");
}
void Studio::halt(){
    bool was=sound.capture.active();
    sound.stop();recording=-1;updateMic();
    if(was)notice("Recording cancelled. Previous take kept.");
}
void Studio::captured(Wave data){
    if(recording==5){recording=-1;keepB(std::move(data));return;}
    if(recording<0||recording>=5)return;
    const int i=recording;recording=-1;
    const auto voice=estimate(*data);
    cuts[0].clear();song.replace(i,std::move(data));song.takes[i].pitch=voice.pitch;changed();
    selected=i;updateMic();
    if(voice.pitch.valid())notice(QString("Captured %1   /   5.000 s   /   240,000 frames").arg(Vowels[i]));
    else notice(voice.reason,true);
}
void Studio::transform(QString message,std::function<Session(Session)> run,std::function<void()> complete,bool commit){
    if(rendering||sound.capture.active())return;
    halt();rendering=true;centralWidget()->setEnabled(false);notice(message);
    struct Result {Session song;QString error;};
    const auto epoch=windowEpoch;
    auto watcher=new QFutureWatcher<Result>(this);
    connect(watcher,&QFutureWatcher<Result>::finished,this,[this,watcher,complete,commit,epoch]{
        auto result=watcher->result();
        watcher->deleteLater();rendering=false;centralWidget()->setEnabled(true);
        if(syncPanel)syncPanel();
        // Never start an audition or publish a bank after the window closed.
        if(!commit && hosted && (epoch!=windowEpoch || !isVisible())){
            notice("Cancelled when NoRef closed. Your draft is unchanged.");return;
        }
        if(!result.error.isEmpty()){notice(result.error,true);return;}
        if(commit){song=std::move(result.song);changed();}complete();
    });
    watcher->setFuture(QtConcurrent::run(&jobs,[run=std::move(run),source=song]() mutable ->Result{
        try{return {run(std::move(source)),{}};}
        catch(const std::bad_alloc&){return {{},"Not enough memory. Reduce the number or length of notes."};}
        catch(const std::exception& e){return {{},QString::fromUtf8(e.what())};}
    }));
}
void Studio::centerTakes(){
    if(song.ready())return;
    transform("Centering voices… Originals stay untouched.",centered,[this]{
        tuned=true;updateMic();
        notice("All five voices centered on "+pitchName(song.reference)+". Compare each take with its original.");
    });
}
void Studio::armVowel(){
    if(sound.capture.active()){halt();return;}
    if(!confirmRebuild())return;
    tuned=false;recording=selected;notice(QString("Recording %1    •    Esc cancels this take").arg(Vowels[selected]));
    sound.start(true);
}
void Studio::updateMic(){
    updateTabs();updateB();
    if(!mic.trace)return;
    const bool active=sound.capture.active();
    for(int i=0;i<5;i++){
        auto& t=song.takes[i];
        mic.choose[i]->setChecked(i==selected);
        mic.choose[i]->setEnabled(!active||i==selected);
        mic.raw[i]->setEnabled(!active&&bool(t.raw));
        mic.length[i]->setText(!t.raw?"—":!t.pitch.valid()?"Retake":QString::number(t.pitch.hz,'f',0)+" Hz");
    }
    const auto& pitch=song.takes[selected].pitch;
    mic.trace->pitch=pitch;
    const auto& take=song.takes[selected];
    const int key=commonKey(song.takes);
    mic.center->setEnabled(!active&&key>=0&&!song.ready());
    mic.center->setText(song.ready()?"Centered on "+pitchName(song.reference):
        key<0?"Center all":"Center all on "+pitchName(key));
    mic.center->setAccessibleName(mic.center->text());
    mic.listen->setEnabled(!active&&bool(take.centered));
    mic.trace->audio=tuned&&take.centered?take.centered:take.raw;mic.trace->update();
    mic.which->setText(QString(Vowels[selected])+(tuned&&take.centered?"   "+pitchName(song.reference):""));
    mic.seconds->setText(QString::number(active?sound.capture.remaining():5.,'f',2)+" s");
    mic.record->setIcon(icon(active?Glyph::Stop:Glyph::Mic,ink));
    mic.record->setText(active?"Cancel":(song.takes[selected].raw?"Retake ":"Record ")+QString(Vowels[selected]));
    mic.record->setAccessibleName(mic.record->text());
    mic.stop->setEnabled(sound.playing());
    if(!active&&song.takes[selected].raw){
        mic.help->setText(pitch.valid()?QString("Raw: %1 Hz    /    %2% confidence    /    %3 s steady").arg(pitch.hz,0,'f',1)
                .arg(qRound(pitch.confidence*100)).arg((pitch.last-pitch.first)/double(Rate),0,'f',2):
            "Low confidence. Hold one steady vowel and retake.");
    } else mic.help->setText(active&&sound.capture.level()>.985f?"Input is clipping. Lower your mic gain and retake.":
        (selected==4?"Say ‘you’, then hold the vowel.":"Hold one comfortable pitch. Leave a short breath at each end."));
}
void Studio::edit(){
    tuned=false;
    auto overall=console(Mode::Voice);
    auto head=new QHBoxLayout;overall->addLayout(head);
    head->addWidget(label("Vocal takes",22,white,800));head->addStretch();
    mic.center=button("center","Center all","Tune all five voices to a common note","primary");
    head->addWidget(mic.center);
    connect(mic.center,&QPushButton::clicked,this,[this]{centerTakes();});
    auto row=new QHBoxLayout;row->setSpacing(24);overall->addLayout(row,1);
    auto left=new QVBoxLayout;left->setSpacing(10);row->addLayout(left,9);
    for(int i=0;i<5;++i){
        auto line=new QHBoxLayout;left->addLayout(line);line->setSpacing(9);
        line->addWidget(label(QString("0%1").arg(i+1),14,dim));
        auto btn=mic.choose[i]=button("take"+QString::number(i),Vowels[i],QString("Select %1").arg(Vowels[i]));
        btn->setCheckable(true);btn->setMinimumHeight(48);btn->setFont(ui::font(19,800));
        line->addWidget(btn,1);
        auto span=mic.length[i]=label("",12,dim);span->setMinimumWidth(57);span->setAlignment(Qt::AlignCenter);line->addWidget(span);
        auto play=mic.raw[i]=glyph("raw"+QString::number(i),Glyph::Play,QString("Listen to raw %1").arg(Vowels[i]));line->addWidget(play);
        connect(btn,&QPushButton::clicked,this,[this,i]{if(!sound.capture.active()){halt();selected=i;tuned=false;}updateMic();});
        connect(play,&QPushButton::clicked,this,[this,i]{
            if(!song.takes[i].raw||sound.capture.active())return;
            selected=i;tuned=false;sound.play(*song.takes[i].raw);updateMic();
        });
    }
    auto right=new QVBoxLayout;row->addLayout(right,17);right->setSpacing(11);
    auto name=new QHBoxLayout;right->addLayout(name);
    mic.which=label("",39,sky,900);name->addWidget(mic.which);name->addStretch();
    mic.seconds=label("",28,butter,800);name->addWidget(mic.seconds);
    mic.trace=new Monitor;mic.trace->live=&sound.capture;right->addWidget(mic.trace,1);
    mic.help=label("",14,dim);mic.help->setWordWrap(true);right->addWidget(mic.help);
    auto bar=new QHBoxLayout;right->addLayout(bar);
    mic.record=button("record","","","record");mic.record->setMinimumSize(178,45);bar->addWidget(mic.record);
    mic.stop=glyph("stop",Glyph::Stop,"Stop preview • Esc");bar->addWidget(mic.stop);bar->addStretch();
    mic.listen=button("centered","Centered","Listen to the selected centered take","yellow");
    mic.listen->setIcon(icon(Glyph::Play,ink));mic.listen->setMinimumHeight(45);bar->addWidget(mic.listen);
    connect(mic.listen,&QPushButton::clicked,this,[this]{
        const auto& audio=song.takes[selected].centered;
        if(!audio||sound.capture.active())return;
        tuned=true;sound.play(*audio);updateMic();
    });
    connect(mic.record,&QPushButton::clicked,this,[this]{armVowel();});
    connect(mic.stop,&QPushButton::clicked,this,[this]{halt();});
    updateMic();
}
}
