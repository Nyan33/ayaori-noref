// SPDX-License-Identifier: AGPL-3.0-only
#include "studio.hpp"
#include <algorithm>
#include "scale.hpp"
#include "slices.hpp"
#ifdef NOREF_PLAYER
#include "piano.hpp"
#endif
#include "export.hpp"
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QShortcut>
#include <QLineEdit>
#include <QScrollBar>

namespace nr::ui {
namespace {
class MapKeys final:public QWidget{
    const Session& song;
    int first=0;
    int columns()const{return std::clamp((width()-28)/68,1,song.settings.count);}
    qreal step()const{return (width()-28.)/columns();}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        ui::screen(p,rect());
        auto seq=plan(song.settings);reveal();
        auto thick=ui::font(16,750);
        p.setPen(dim);p.setFont(ui::font(12,650));
        p.drawText(rect().adjusted(18,9,-18,-16),Qt::AlignTop|Qt::AlignLeft,
            QString("%1    /    %2 notes    /    %3").arg(pitchName(seq.front().key)).arg(seq.size()).arg(pitchName(seq.back().key)));
        p.setPen(butter);p.drawText(rect().adjusted(18,9,-18,-16),Qt::AlignTop|Qt::AlignRight,
            QString("Preview   %1   /   %2").arg(selected+1).arg(seq.size()));
        for(int i=first;i<first+columns();++i){
            auto& note=seq[i];
            QRectF r(14+step()*(i-first),30,step(),height()-43);
            const bool active=selected==i;
            if(active)p.fillRect(r.adjusted(1,0,-1,0),QColor(255,176,75,27));
            p.setPen(QColor("#344143"));p.drawLine(r.topLeft(),r.bottomLeft());
            p.setFont(thick);p.setPen(active?butter:white);
            p.drawText(r.adjusted(0,0,0,-21),Qt::AlignCenter,pitchName(note.key));
            p.setFont(ui::font(13,650));p.setPen(active?butter:sky);
            p.drawText(r.adjusted(0,20,0,0),Qt::AlignCenter,Vowels[note.vowel]);
            if(active)p.fillRect(r.adjusted(1,r.height()-2,-1,0),butter);
        }
    }
    void reveal(){
        selected=std::clamp(selected,0,song.settings.count-1);
        first=std::clamp(first,0,song.settings.count-columns());
        if(selected<first)first=selected;
        if(selected>=first+columns())first=selected-columns()+1;
    }
    void mousePressEvent(QMouseEvent* e)override{
        if(e->position().x()<14||e->position().x()>width()-14||e->position().y()<30)return;
        select(first+int((e->position().x()-14)/step()));if(hear)hear(selected);
    }
    void keyPressEvent(QKeyEvent* e)override{
        if(e->key()==Qt::Key_Left)select(selected-1);
        else if(e->key()==Qt::Key_Right)select(selected+1);
        else if(e->key()==Qt::Key_Space&&hear)hear(selected);
        else QWidget::keyPressEvent(e);
    }
public:
    int selected=0;
    std::function<void(int)> hear;
    explicit MapKeys(const Session& s):song(s){
        setMinimumHeight(90);setMaximumHeight(148);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setObjectName("plan");setCursor(Qt::PointingHandCursor);
        setAccessibleName("Chromatic preview keys");setFocusPolicy(Qt::StrongFocus);
        setToolTip("Click to hear a note. Arrow keys move the selection; Space plays.");
    }
    void select(int idx){selected=idx;reveal();update();}
};
QSpinBox* number(QString id,QString name,int lo,int hi,int value,QString suffix=""){
    auto box=new QSpinBox;box->setObjectName(id);box->setRange(lo,hi);box->setValue(value);
    box->setButtonSymbols(QAbstractSpinBox::NoButtons);box->setAccessibleName(name);
    box->setAlignment(Qt::AlignCenter);box->setFont(ui::font(14,650));box->setKeyboardTracking(false);
    box->setFixedWidth(110);box->setSuffix(suffix);
    QObject::connect(box,&QSpinBox::editingFinished,box,[box]{box->findChild<QLineEdit*>()->deselect();});
    return box;
}
}
QVBoxLayout* Studio::console(Mode current){
    closer();mode=current;
    auto panel=new Plate;panel->setObjectName("card");page->addWidget(panel);
    auto layout=new QVBoxLayout(panel);layout->setContentsMargins(25,18,25,24);layout->setSpacing(10);
    auto nav=new QHBoxLayout;layout->addLayout(nav);
    const char* names[]={"Vowels","Chromatic","Deck A","Deck B"};
    const char* ids[]={"vowels","scale","deckA","deckB"};
    for(int i=0;i<4;++i){
        auto tab=tabs[i]=button(ids[i],i==3&&!song.b.audio?"+ Deck B":names[i]);
        tab->setCheckable(true);tab->setChecked(int(mode)==i);
        nav->addWidget(tab);
        connect(tab,&QPushButton::clicked,this,[this,i]{
            if(int(mode)==i){updateTabs();return;}
            if(i==0)edit();else if(i==1)scale();else if(i==3&&!song.b.audio)recordB();else deck(i==3);
        });
    }
    nav->addStretch();nav->addWidget(label("48 kHz   /   MONO",11,dim));
    updateTabs();return layout;
}
void Studio::updateTabs(){
    if(syncPanel)syncPanel();
    for(int i=0;i<4;i++)if(auto w=tabs[i]){
        w->setChecked(i==int(mode));
        w->setEnabled(!sound.capture.active()&&(i==1?song.ready():i==2?!!song.a.audio:true));
    }
}
bool Studio::confirmRebuild(){
    if(!song.a.audio)return true;
    return QMessageBox::question(this,"Replace Deck A?",
        "This replaces Deck A and its cue edits. Save a separate .noref first to keep the current version.",
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
}
void Studio::scale(){
    auto layout=console(Mode::Scale);
    auto keys=new MapKeys(song);layout->addWidget(keys);
    auto controls=new QHBoxLayout;controls->setSpacing(8);layout->addLayout(controls,3);
    auto& cfg=song.settings;
    auto set=[this,keys](int& field,int v){
        if(field!=v){field=v;changed();}
        keys->select(keys->selected);
    };
    auto strip=[&](QString id,QString name,int lo,int hi,int value,int reset,QWidget* display,QWidget* mode=nullptr){
        auto inset=new QFrame;inset->setObjectName("strip");
        inset->setStyleSheet("QFrame#strip{background:rgba(9,12,15,28);border:1px solid #22272a;border-bottom-color:#515555;border-radius:4px;}");
        auto col=new QVBoxLayout(inset);col->setSpacing(4);col->setContentsMargins(2,7,2,9);controls->addWidget(inset,1);
        auto title=label(name,12,dim,750);title->setFixedHeight(19);title->setAlignment(Qt::AlignCenter);col->addWidget(title);
        auto dial=new Encoder(id,name,lo,hi,value,reset);col->addWidget(dial,1,Qt::AlignHCenter);
        col->addWidget(display,0,Qt::AlignHCenter);
        if(mode)col->addWidget(mode,0,Qt::AlignHCenter);else col->addSpacing(42);
        return dial;
    };
    auto first=new Selector;first->setObjectName("first");first->setAccessibleName("First note");
    first->setFixedWidth(110);for(int i=LowKey;i<=HighKey;++i)first->addItem(pitchName(i),i);
    first->setCurrentIndex(cfg.first-LowKey);
    auto start=strip("startDial","FIRST NOTE",LowKey,HighKey,cfg.first,48,first);
    auto count=number("count","Number of notes",1,HighKey+1-cfg.first,cfg.count);
    auto total=strip("countDial","NOTES",1,count->maximum(),cfg.count,24,count);
    auto seed=number("seed","Seed",0,999999,cfg.seed);
    auto shuffle=button("shuffle","Shuffle","Vary vowels in balanced groups, not pitches");shuffle->setCheckable(true);
    shuffle->setChecked(cfg.randomize);
    auto random=strip("seedDial","SEED",0,999999,cfg.seed,17,seed,shuffle);
    auto stretch=number("ratio","Sustain length",100,300,cfg.stretch,"%");
    auto extend=button("extend","Stretch","Extend only the voiced part of each note");
    extend->setCheckable(true);extend->setChecked(cfg.extend);
    auto duration=strip("ratioDial","SUSTAIN",100,300,cfg.stretch,140,stretch,extend);
    auto output=new QHBoxLayout;layout->addLayout(output);
    auto previous=glyph("prev",Glyph::Back,"Previous note");output->addWidget(previous);
    auto listen=button("preview","Play note");listen->setIcon(icon(Glyph::Play));output->addWidget(listen);
    auto next=glyph("next",Glyph::Next,"Next note");output->addWidget(next);
    auto stop=glyph("stop",Glyph::Stop,"Stop preview");output->addWidget(stop);output->addStretch();
    auto build=button("build","Build Deck A","Render notes with one known cue per voice","primary");output->addWidget(build);
    auto integer=[this,set](QSpinBox* display,Encoder* dial,int& value){
        connect(display,qOverload<int>(&QSpinBox::valueChanged),dial,&QDial::setValue);
        connect(dial,&QDial::valueChanged,display,&QSpinBox::setValue);
        connect(dial,&QDial::valueChanged,this,[set,&value](int v){set(value,v);});
    };
    integer(count,total,cfg.count);integer(seed,random,cfg.seed);integer(stretch,duration,cfg.stretch);
    connect(first,qOverload<int>(&QComboBox::currentIndexChanged),start,[start](int i){start->setValue(i+LowKey);});
    connect(start,&QDial::valueChanged,this,[=,this](int v){
        first->setCurrentIndex(v-LowKey);
        // Keep every intermediate range valid, including moves back to C1.
        total->setMaximum(HighKey+1-v);count->setMaximum(HighKey+1-v);
        set(song.settings.first,v);
    });
    auto flags=[=,this]{
        seed->setEnabled(shuffle->isChecked());random->setEnabled(shuffle->isChecked());
        stretch->setEnabled(extend->isChecked());duration->setEnabled(extend->isChecked());
        if(song.settings.randomize!=shuffle->isChecked()||song.settings.extend!=extend->isChecked()){
            song.settings.randomize=shuffle->isChecked();song.settings.extend=extend->isChecked();changed();keys->update();
        }
    };
    connect(shuffle,&QPushButton::clicked,this,flags);connect(extend,&QPushButton::clicked,this,flags);flags();
    connect(previous,&QPushButton::clicked,this,[keys]{keys->select(keys->selected-1);});
    connect(next,&QPushButton::clicked,this,[keys]{keys->select(keys->selected+1);});
    connect(stop,&QPushButton::clicked,this,[this]{halt();});
    keys->hear=[this](int i){
        auto audio=std::make_shared<Wave>();
        transform("Rendering note…",[i,audio](Session s){
            *audio=freeze(audition(s,i));return s;
        },[this,i,audio]{
            auto note=plan(song.settings).at(i);
            notice("Preview   /   "+pitchName(note.key)+"   /   "+Vowels[note.vowel]);sound.play(**audio);
        },false);
    };
    connect(listen,&QPushButton::clicked,this,[keys]{keys->hear(keys->selected);});
    connect(build,&QPushButton::clicked,this,[this]{
        if(!confirmRebuild())return;
        transform("Rendering Deck A directly from the raw takes…",assemble,[this]{
            cuts[0].clear();deck(false);
            notice(QString("Deck A   /   %1 notes   /   one cue per voice").arg(song.a.markers.size()));
        });
    });
    notice("Click a note to hear it. Drag a dial, type a value or double-click to reset. Build to apply.");
}

void Studio::deck(bool natural,int selectedRegion){
    auto layout=console(natural?Mode::B:Mode::A);
    auto& d=natural?song.b:song.a;
    auto& history=cuts[natural];
    auto head=new QHBoxLayout;layout->addLayout(head);
    head->setSpacing(5);
    head->addWidget(label(natural?"Atonals":"Regions",18,white,800));
    auto duration=label("",13,dim);head->addWidget(duration);
    head->addStretch();
    if(natural){
        auto add=button("append","Add take","Record another natural voice cut","record");head->addWidget(add);
        connect(add,&QPushButton::clicked,this,[this]{recordB();});
    }
    auto all=button("all","Play all","Audition every region in this deck");head->addWidget(all);
    connect(all,&QPushButton::clicked,this,[this,&d]{
        sound.play(std::span<const float>(*d.audio).subspan(d.markers.front().start));
        notice("Playing all regions. Esc stops playback.");
    });
    auto undo=glyph("undo",Glyph::Undo,"Undo cue edit");head->addWidget(undo);
    auto redo=glyph("redo",Glyph::Redo,"Redo cue edit");head->addWidget(redo);
    auto plus=button("zoomIn","+","Zoom in");plus->setFixedWidth(44);head->addWidget(plus);
    auto minus=button("zoomOut","−","Zoom out");minus->setFixedWidth(44);head->addWidget(minus);
    auto share=button("export","Export","WAV, region map or Ayaori voice bank","primary");head->addWidget(share);
    connect(share,&QPushButton::clicked,this,[this,natural]{exportDialog(natural);});
    auto track=new QScrollBar(Qt::Horizontal);track->setObjectName("regions");
    auto view=new Slices(d,natural,track);layout->addWidget(view,1);
    layout->addWidget(track);
#ifdef NOREF_PLAYER
    auto keys=button("keys","Keys","Audition through the NoRef instrument");keys->setCheckable(true);head->insertWidget(head->indexOf(all),keys);
    auto piano=new Piano(d,natural);layout->addWidget(piano);piano->hide();
    piano->error=[this](QString s){notice(s,true);};
    piano->sound=[view,this,&d](int index,Audio mono){
        view->select(index);sound.play(mono);notice("NoRef instrument   /   "+d.markers[index].name);
    };
    connect(keys,&QPushButton::clicked,this,[this,keys,piano,natural,view](bool on){
        if(!on){piano->invalidate();halt();return;}
        auto prepared=std::make_shared<std::shared_ptr<Prepared>>();
        keys->setChecked(false);
        transform("Preparing the NoRef key map…",[prepared,natural](Session s){
            *prepared=std::make_shared<Prepared>(natural?s.b:s.a,natural);return s;
        },[this,keys,piano,view,prepared]{
            piano->bank=std::move(*prepared);piano->showFor(view->selected);
            piano->show();piano->setFocus();keys->setChecked(true);
            notice("Play the lit keys or use A W S E D F T G Y H U J K. Selecting a distant region moves the keyboard.");
        },false);
    });
#endif
    auto bar=new QHBoxLayout;layout->addLayout(bar);bar->setSpacing(6);
    auto previous=glyph("prev",Glyph::Back,"Previous region");bar->addWidget(previous);
    auto listen=glyph("listen",Glyph::Play,"Play region","primary");bar->addWidget(listen);
    auto next=glyph("next",Glyph::Next,"Next region");bar->addWidget(next);
    auto stop=glyph("stop",Glyph::Stop,"Stop preview");bar->addWidget(stop);
    auto name=button("rename","","Region name");name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);bar->addWidget(name,1);
    name->setMinimumWidth(96);
    auto remove=glyph("remove",Glyph::Trash,"Remove cue");bar->addWidget(remove);
    bar->addSpacing(5);
    auto frame=number("frame","Cue frame",0,length(d.audio)-1,0);frame->setFixedWidth(102);
    bar->addWidget(label("Frame",12));bar->addWidget(frame);
    QSpinBox* offset=nullptr;QLabel* nudge=nullptr;
    if(!natural){
        offset=number("offset","Generated cue offset in sample frames",-144,144,song.settings.offset);
        nudge=label("Nudge",12);bar->addWidget(nudge);bar->addWidget(offset);
        offset->setFixedWidth(68);offset->setToolTip("±144 samples at 48 kHz is ±3 ms. Manual flags stay put.");
    }
    view->changed=[=,&d,&history,this]{
#ifdef NOREF_PLAYER
        if(piano->bank)piano->showFor(view->selected);
#endif
        QSignalBlocker lock(frame);
        auto& m=d.markers.at(view->selected);
        frame->setValue(m.start);
        name->setText(name->fontMetrics().elidedText(m.name,Qt::ElideRight,130));
        name->setToolTip("Rename: "+m.name);
        name->setAccessibleName("Rename "+m.name);
        if(offset){
            const auto generated=std::any_of(d.markers.begin(),d.markers.end(),[](auto& mark){return !mark.manual;});
            nudge->setVisible(generated);offset->setVisible(generated);
            QSignalBlocker guard(offset);offset->setValue(song.settings.offset);
        }
        duration->setText(QString("%1 / %2     %3 s").arg(view->selected+1).arg(d.markers.size())
            .arg((d.end(view->selected)-m.start)/double(Rate),0,'f',3));
        remove->setEnabled(d.markers.size()>1);previous->setEnabled(view->selected>0);
        next->setEnabled(view->selected+1<int(d.markers.size()));
        undo->setEnabled(history.canUndo());redo->setEnabled(history.canRedo());
    };
    view->play=[this,&d](int i){
        const auto& m=d.markers.at(i);
        auto range=std::span<const float>(*d.audio).subspan(m.start,d.end(i)-m.start);
        notice(m.name+"   /   "+QString::number(range.size())+" frames");
        sound.play(range);
    };
    auto update=[=,this](bool ok,int index){
        if(ok){
#ifdef NOREF_PLAYER
            if(piano->bank){piano->invalidate();keys->setChecked(false);}
#endif
            halt();changed();
        }
        view->cancel();view->select(index);
    };
    view->moved=[this,update,&history](int i,int f){update(history.move(song,i,f),i);};
    view->split=[this,update,&history,&d](int f){
        int index=regionAt(d,f)+1;
        update(history.add(song,f),index);
    };
    view->erase=[this,update,&history,view]{update(history.erase(song,view->selected),view->selected);};
    connect(undo,&QPushButton::clicked,this,[this,&history,view,update]{update(history.undo(song),view->selected);});
    connect(redo,&QPushButton::clicked,this,[this,&history,view,update]{update(history.redo(song),view->selected);});
    connect(new QShortcut(QKeySequence::Undo,view),&QShortcut::activated,undo,&QPushButton::click);
    connect(new QShortcut(QKeySequence::Redo,view),&QShortcut::activated,redo,&QPushButton::click);
    connect(frame,&QSpinBox::editingFinished,view,[view,frame]{view->moved(view->selected,frame->value());});
    if(offset)connect(offset,qOverload<int>(&QSpinBox::valueChanged),view,[this,&history,view,update](int n){
        update(history.nudge(song,n),view->selected);
    });
    connect(previous,&QPushButton::clicked,view,[view]{view->select(view->selected-1);});
    connect(next,&QPushButton::clicked,view,[view]{view->select(view->selected+1);});
    connect(remove,&QPushButton::clicked,view,[view]{view->erase();});
    connect(listen,&QPushButton::clicked,view,[view]{view->play(view->selected);});
    connect(stop,&QPushButton::clicked,this,[this]{halt();});
    connect(plus,&QPushButton::clicked,view,[view]{view->zoom(.5);});
    connect(minus,&QPushButton::clicked,view,[view]{view->zoom(2.);});
    connect(name,&QPushButton::clicked,this,[this,&history,&d,view,update]{
        bool ok=false;
        auto text=QInputDialog::getText(this,"Rename region","Name",QLineEdit::Normal,
            d.markers[view->selected].name,&ok);
        if(ok)update(history.rename(song,view->selected,text),view->selected);
    });
    view->select(selectedRegion);
    notice("Right-click to audition. Double-click to split. Drag flags, wheel to zoom, Delete to remove.");
}

void Studio::recordB(){
    auto layout=console(Mode::B);
    auto top=new QHBoxLayout;layout->addLayout(top);
    top->addWidget(label("Atonals",22,white,800));top->addSpacing(10);
    top->addWidget(label("Natural pitch and timing",14,dim));top->addStretch();
    auto back=extra.back=button("backB",song.b.audio?"Back to regions":"Back to vowels");
    connect(back,&QPushButton::clicked,this,[this]{if(song.b.audio)deck(true);else edit();});
    top->addWidget(back);
    auto prompts=new QHBoxLayout;layout->addLayout(prompts);
    auto menu=[&](QString id,QString prompt,QStringList options){
        auto field=new Selector;field->setEditable(true);field->setInsertPolicy(QComboBox::NoInsert);
        field->setObjectName(id);field->setAccessibleName(prompt);
        field->lineEdit()->setMaxLength(32);field->addItems(options);field->setMinimumWidth(140);
        prompts->addWidget(label(prompt,14,dim));prompts->addWidget(field,1);return field;
    };
    extra.name=menu("syllable","Sound",{"Ba","Bi","Bop","Da","Ta","Ka","Ga","Sa","Zi","Yeah","Hey","Breath","Click","Laugh"});
    extra.delivery=menu("delivery","Delivery",{"Natural","Soft","Sharp","Whisper","Shout","Rising","Falling"});
    prompts->addStretch();
    extra.elapsed=label("0.00 s",22,butter,800);prompts->addWidget(extra.elapsed);
    extra.trace=new Monitor;extra.trace->freeTime=true;extra.trace->live=&sound.capture;layout->addWidget(extra.trace,1);
    auto bar=new QHBoxLayout;layout->addLayout(bar);
    extra.record=button("recB","Record","Record a free-length take","record");extra.record->setFixedSize(190,46);
    extra.cancel=button("discardB","Cancel","Discard this take only");bar->addWidget(extra.record);bar->addWidget(extra.cancel);
    bar->addStretch();bar->addWidget(label("Type any syllable or choose a suggestion.",13,dim));
    connect(extra.record,&QPushButton::clicked,this,[this]{
        if(sound.capture.active()){sound.finish();return;}
        if(song.b.markers.size()>=MaxRegions){notice("Deck B has reached its region limit.",true);return;}
        recording=5;notice("Recording Deck B    /    Stop to keep, Esc to cancel");
        sound.start(false,MaxB-length(song.b.audio));
    });
    connect(extra.cancel,&QPushButton::clicked,this,[this]{halt();});
    notice("Optional bank for syllables, shouts, breaths and other sounds. No tuning, stretching or cue offset.");
    updateB();
}
void Studio::updateB(){
    if(!extra.trace)return;
    const bool running=sound.capture.active();
    extra.trace->update();
    extra.elapsed->setText(QString::number(sound.capture.seconds(),'f',2)+" s");
    extra.record->setIcon(icon(running?Glyph::Stop:Glyph::Mic,ink));
    extra.record->setText(running?"Stop and keep":"Record");
    extra.record->setAccessibleName(extra.record->text());
    extra.cancel->setEnabled(running);
    extra.name->setEnabled(!running);extra.delivery->setEnabled(!running);extra.back->setEnabled(!running);
}
void Studio::keepB(Wave take){
    require(extra.name&&take&&length(take)>0,"No voice cut was captured");
    int n=int(song.b.markers.size()),begin=length(song.b.audio);
    require(begin+length(take)<=MaxB&&n<MaxRegions,"Deck B has reached its limit");
    auto name=extra.name->currentText().simplified(),delivery=extra.delivery->currentText().simplified();
    if(name.isEmpty())name=QString("Take %1").arg(n+1);
    if(!delivery.isEmpty()&&delivery!="Natural")name+="  /  "+delivery;
    while(name.toUtf8().size()>180)name.chop(1);
    auto key=std::min(127,36+n);
    auto cues=song.b.markers;
    cues.push_back({begin,begin,key,-1,false,name});
    Wave pcm=take;
    if(begin){
        Audio bytes;bytes.reserve(begin+take->size());
        bytes.insert(bytes.end(),song.b.audio->begin(),song.b.audio->end());
        bytes.insert(bytes.end(),take->begin(),take->end());
        pcm=freeze(std::move(bytes));
    }
    song.b={std::move(pcm),std::move(cues)};
    cuts[1].clear();changed();deck(true,n);
    notice(name+"   /   "+QString::number(take->size())+" frames   /   original pitch and duration");
}

void Studio::exportDialog(bool natural){
    if(rendering||sound.capture.active())return;
    halt();
    QFileDialog dialog(this,"Export "+QString(natural?"Deck B":"Deck A"),path.isEmpty()?QString():QFileInfo(path).absolutePath());
    dialog.setOption(QFileDialog::DontUseNativeDialog,true);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    const QStringList formats={"WAV 24-bit PCM with cues (*.wav)","WAV 32-bit float with cues (*.wav)","Region map (*.json)","Ayaori voice bank (*.nrb)"};
    auto suffix=[](int index){return index==3?"nrb":index==2?"json":"wav";};
    dialog.setNameFilters(formats);
    dialog.setDefaultSuffix("wav");
    dialog.selectFile((path.isEmpty()?song.name:QFileInfo(path).completeBaseName())+(natural?"-B":"-A"));
    connect(&dialog,&QFileDialog::filterSelected,&dialog,[&](const QString& name){
        dialog.setDefaultSuffix(suffix(formats.indexOf(name)));
    });
    if(dialog.exec()!=QDialog::Accepted)return;
    const auto dst=dialog.selectedFiles().first();
    int index=formats.indexOf(dialog.selectedNameFilter());
    if(index<0||QFileInfo(dst).suffix().compare(suffix(index),Qt::CaseInsensitive)){
        notice("The extension and selected export format must match.",true);return;
    }
    try{
        exportDeck(song,natural,FileFormat(index),dst);
        const auto& d=natural?song.b:song.a;
        notice(QString("Exported %1    /    %2 regions").arg(QFileInfo(dst).fileName()).arg(d.markers.size()));
    }catch(const std::exception& e){notice(e.what(),true);}
}
}
