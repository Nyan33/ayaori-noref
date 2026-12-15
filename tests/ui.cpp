// SPDX-License-Identifier: AGPL-3.0-only
#include "studio.hpp"
#include "fixture.hpp"
#include "fixture_port.hpp"
#include "slices.hpp"
#ifdef NOREF_PLAYER
#include "piano.hpp"
#endif
#include "scale.hpp"
#include "export.hpp"
#include <QSpinBox>
#include <QTest>
#include <QTemporaryDir>
#include <QInputDialog>
#include <QFileDialog>
#include <QTimer>
#include <QAbstractItemView>
#include <iostream>
#include <cmath>
#include <cstring>

namespace nr::ui {
static void flush(){qApp->sendPostedEvents(nullptr,QEvent::DeferredDelete);qApp->processEvents();}
int uiTest(QString dir)try{
    require(!dir.isEmpty()&&QDir().mkpath(dir),"proof folder");
    QTemporaryDir tmp;require(tmp.isValid(),"tmp");
    Studio w(tmp.path(),true);w.resize(1180,720);w.show();w.activateWindow();flush();
    auto snap=[&](QString file){flush();require(w.grab().save(dir+"/"+file+".png"),"screenshot");};
    auto click=[&](QString id){
        auto b=w.findChild<QPushButton*>(id);require(b&&b->isVisible()&&b->isEnabled(),qPrintable("No control: "+id));
        QTest::mouseClick(b,Qt::LeftButton);flush();
    };
    auto checkLayout=[&](QString tag){
        for(auto size:{QSize(870,580),QSize(1440,900)}){
            w.resize(size);flush();
            require(w.size()==size,"Layout grew past its advertised size");
            for(auto* item:w.findChildren<QWidget*>()){
                if(!item->isVisible()||item->window()!=&w)continue;
                if(!qobject_cast<QAbstractButton*>(item)&&!qobject_cast<QComboBox*>(item)&&
                   !qobject_cast<QSpinBox*>(item)&&!qobject_cast<QDial*>(item)&&
                   item->objectName()!="slices"&&item->objectName()!="piano")continue;
                QRect r(item->mapTo(&w,QPoint()),item->size());
                require(w.rect().contains(r)&&r.width()>=14&&r.height()>=14,
                        qPrintable(QString("Clipped control: %1 %2, %3 x %4").arg(tag,item->objectName()).arg(r.width()).arg(r.height())));
            }
            if(tag=="Keyboard")snap(size.width()==870?"Narrow":"Wide");
        }
        w.resize(1180,720);flush();
    };
    checkLayout("Home");snap("Welcome");
    auto dial=w.findChild<QDial*>("volume");require(dial&&dial->isVisible(),"Missing monitor volume");
    require(!QPixmap(":/org.ayaori.noref/resources/encoder.png").isNull(),"Missing hardware asset");
    QTest::keyClick(dial,Qt::Key_Up);flush();require(dial->value()==66,"Monitor keyboard step");
    QTest::mouseDClick(dial,Qt::LeftButton);flush();require(dial->value()==65,"Monitor reset");
    auto* picker=w.findChild<QComboBox*>("presets");
    require(picker&&picker->itemText(0)=="Create new"&&picker->currentIndex()==-1,"preset first");
    auto name=[](QString text){
        QTimer::singleShot(0,qApp,[=]{
            auto* dialog=qobject_cast<QInputDialog*>(qApp->activeModalWidget());
            if(!dialog)return;
            dialog->setTextValue(text);dialog->accept();
        });
    };
    name("Gum Pop");click("start");
    require(w.session().name=="Gum Pop"&&QFileInfo::exists(w.file()),"create");
    auto first=w.file();click("save");
    auto choose=[&](int i){picker->showPopup();flush();auto view=picker->view();
        QModelIndex index=picker->model()->index(i,0);view->scrollTo(index);flush();
        QTest::mouseClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,view->visualRect(index).center());flush();};
    name("Café");QTest::keyClick(picker,Qt::Key_Home);flush();
    require(w.session().name=="Café"&&picker->count()==3,"second preset from menu");
    choose(picker->findData(first));
    require(w.session().name=="Gum Pop"&&w.file()==first,"switch");
    checkLayout("Vowels");snap("Studio");
    FixturePort port(w);
    auto voice=[](int i){
        Audio x=testvoice::vowel(i==7?1:i,176+i*7,12.,1.62,false,false);
        x.resize(Length+731);
        return QByteArray(reinterpret_cast<char*>(x.data()),x.size()*sizeof(float));
    };
    for(int i=0;i<5;i++){
        click("take"+QString::number(i));click("record");require(port.capture.active(),"armed");
        QByteArray bytes=voice(i);
        port.feedFixture(bytes.first(518391));if(i==2)snap("Recording");
        port.feedFixture(bytes.mid(518391));flush();
        require(!port.capture.active()&&length(w.session().takes[i].raw)==Length,"5 s take");
        click("raw"+QString::number(i));
        require(port.monitor()==bytes.first(Length*4),"raw preview");click("stop");
    }
    click("take2");click("record");port.feedFixture(QByteArray(Length*4,0));flush();
    require(w.session().takes[2].raw&&!w.session().takes[2].pitch.valid(),"reject silence");
    snap("Retake");
    click("record");port.feedFixture(voice(2));flush();
    for(auto& t:w.session().takes)require(t.pitch.valid()&&t.pitch.confidence>.85,"Pitch UI");
    auto original=w.session();
    click("take1");click("record");port.feedFixture(voice(4).left(703));QTest::keyClick(&w,Qt::Key_Escape);flush();
    require(!port.capture.active()&&w.session().takes[1].raw==original.takes[1].raw,"cancel did not replace Ooo");
    click("record");port.feedFixture(voice(7));flush();
    for(int i=0;i<5;i++)require((w.session().takes[i].raw!=original.takes[i].raw)==(i==1),"only selected changed");
    click("save");snap("Five-takes");
    auto wait=[&]{
        require(QTest::qWaitFor([&]{return w.centralWidget()->isEnabled();},30000),"Timed out waiting for render");
        flush();
    };
    click("center");wait();require(w.session().ready(),"Not centered");
    for(int i=0;i<5;++i){
        click("raw"+QString::number(i));require(port.monitor()==voice(i==1?7:i).first(Length*4),"raw unchanged");
        click("centered");
        const auto& take=w.session().takes[i];
        require(port.monitor()==QByteArray(reinterpret_cast<const char*>(take.centered->data()),Length*4),"centered audition");
        if(i==2)snap("Center");click("stop");
    }
    click("save");
    auto disk=load(w.file());for(int i=0;i<5;i++)require(*disk.takes[i].raw==*w.session().takes[i].raw,"disk raw");
    std::cout<<"Audio: five clocked takes, all raw previews, Esc, Ooo replacement isolated and on disk\n";
    std::cout<<"Preset header: create from starter, create from row zero, UTF-8 name, save, reopen OK\n";
    auto spin=[&](QString id,int value){
        auto box=w.findChild<QSpinBox*>(id);require(box&&box->isEnabled(),"Missing spin box");
        box->setFocus();box->selectAll();QTest::keyClicks(box,QString::number(value));
        QTest::keyClick(box,Qt::Key_Return);flush();require(box->value()==value,"Number edit");
    };
    click("scale");spin("count",8);spin("seed",8603);click("extend");spin("ratio",137);
    click("next");click("preview");wait();
    auto direct=audition(w.session(),1);
    require(port.monitor()==QByteArray(reinterpret_cast<const char*>(direct.data()),direct.size()*4),"Audition PCM");
    click("stop");checkLayout("Chromatic");snap("Plan");
    click("build");wait();
    const auto& deck=w.session().a;
    require(deck.audio&&deck.markers.size()==8&&w.session().settings.stretch==137,"Generate");
    auto view=dynamic_cast<Slices*>(w.findChild<QWidget*>("slices"));require(view&&view->isVisible(),"Waveform");
    auto hit=[&](int i){return QPoint(view->toX((deck.markers[i].start+deck.end(i))/2),view->height()/2);};
    for(int i=0;i<8;i++){
        QTest::mouseClick(view,Qt::RightButton,Qt::NoModifier,hit(i));flush();
        int at=deck.markers[i].start;
        require(view->selected==i&&port.monitor()==QByteArray(reinterpret_cast<const char*>(deck.audio->data()+at),
            (deck.end(i)-at)*4),"Region does not match");
        if(i==2)snap("Chromatic");click("stop");
    }
    click("all");require(port.monitor()==QByteArray(reinterpret_cast<const char*>(deck.audio->data()+deck.markers.front().start),
        (length(deck.audio)-deck.markers.front().start)*4),"Play all");click("stop");
#ifdef NOREF_PLAYER
    auto verifyKeys=[&](bool natural){
        click("keys");wait();
        auto piano=dynamic_cast<Piano*>(w.findChild<QWidget*>("piano"));
        require(piano&&piano->isVisible(),"Missing keys");
        checkLayout(natural?"Atonals":"Keyboard");
        auto& d=natural?w.session().b:w.session().a;
        int n=natural?2:8;
        for(int i=0;i<n;++i){
            auto& m=d.markers[i];
            int midi=natural?36+i:m.key;
            auto where=piano->keyCenter(midi);require(!where.isNull(),"Key not visible");
            QTest::mouseClick(piano,Qt::LeftButton,Qt::NoModifier,where);flush();
            auto pcm=port.monitor();
            require(pcm.size()==4*(d.end(i)-m.start),"Piano duration");
            for(int j=m.start;j<d.end(i);++j){
                float actual=0;std::memcpy(&actual,pcm.data()+4*(j-m.start),4);
                require(actual==(*d.audio)[j]*.62f,"Instrument PCM mismatch");
            }
            if(i==1)snap(natural?"PianoB":"PianoA");
            click("stop");
        }
        QTest::keyClick(piano,Qt::Key_A);flush();
        require(port.playing(),"Computer key audition");click("stop");click("keys");
    };
    verifyKeys(false);
#endif
    spin("offset",-73);
    auto before=deck.markers;
    require(before[3].start==before[3].base-73,"Negative cue calibration");
    QPoint from(view->toX(before[3].start),18),to=from+QPoint(15,0);
    auto press=[&]{QTest::mousePress(view,Qt::LeftButton,Qt::NoModifier,from);QTest::mouseMove(view,to);};
    auto release=[&]{QTest::mouseRelease(view,Qt::LeftButton,Qt::NoModifier,to);flush();};
    press();QTest::keyClick(view,Qt::Key_Escape);release();
    require(before==deck.markers,"Esc did not cancel drag");
    press();release();require(deck.markers[3].manual&&before[3].start!=deck.markers[3].start,"Cue drag");
    click("remove");require(deck.markers.size()==7,"Delete cue");
    click("undo");click("undo");require(deck.markers==before,"Undo edits");
    click("redo");click("undo");QTest::mouseDClick(view,Qt::LeftButton,Qt::NoModifier,hit(3));flush();
    require(deck.markers.size()==9,"Insert flag");click("undo");
    click("zoomIn");click("zoomOut");click("save");
    require(load(w.file()).a.markers==before,"Edited map not saved");
    std::cout<<"Scale + note audition, eight exact region previews, negative offset, drag, cancel, delete, split, undo & save OK\n";
    auto aBefore=w.session().a;
    click("deckB");require(!w.session().b.audio,"B created without data");
    auto nameB=[&](QString text,QString delivery){
        auto menu=w.findChild<QComboBox*>("syllable");
        require(menu&&menu->findText("Bop")>=0&&menu->findText("Zi")>=0,"Syllable guide");
        menu->setEditText(text);
        w.findChild<QComboBox*>("delivery")->setEditText(delivery);
    };
    nameB("Bop","Soft");click("recB");
    auto bytes=voice(1).first(12711*4);
    port.feedFixture(bytes);flush();click("recB");
    auto& extras=w.session().b;
    require(length(extras.audio)==12711&&extras.markers[0].name=="Bop  /  Soft","Short cut");
    click("listen");require(port.monitor()==bytes,"B PCM changed");click("stop");
    click("append");nameB("Krr","Falling");click("recB");
    auto longTake=voice(2)+voice(3).first(18001*4);
    port.feedFixture(longTake);flush();require(port.capture.active(),"B stopped at five seconds");snap("LiveB");
    click("recB");click("listen");
    require(port.monitor()==longTake&&extras.markers[1].start==12711&&extras.markers[1].name=="Krr  /  Falling","Long raw cut");
    click("stop");require(!w.findChild<QSpinBox*>("offset"),"B showed A nudge");
    click("append");click("recB");port.feedFixture(bytes);click("discardB");click("backB");
    require(extras.markers.size()==2,"Cancel changed B");
    spin("frame",32);require(extras.markers[0].start==32,"Natural B snapped");
    click("undo");require(extras.markers[0].start==0,"B undo");
#ifdef NOREF_PLAYER
    verifyKeys(true);
#endif
    click("save");snap("Atonals");click("deckA");
    require(deck.audio==aBefore.audio&&deck.markers==aBefore.markers,"B changed A");
    std::cout<<"Free Deck B with 12711-frame and "<<longTake.size()/4<<"-frame takes, arbitrary label, cancel, exact PCM and isolated A\n";
    auto saved=w.session();
    QString copy=tmp.filePath("Room Take.noref");
    QTimer::singleShot(0,qApp,[copy]{
        auto dialog=qobject_cast<QFileDialog*>(qApp->activeModalWidget());
        if(!dialog)return;
        dialog->selectFile(copy);static_cast<QDialog*>(dialog)->accept();
    });
    click("saveAs");require(w.file()==copy&&w.session().name=="Room Take"&&QFileInfo::exists(first),"Save as");
    choose(picker->findData(first));require(w.session().name=="Gum Pop","Original replaced");
    choose(picker->findData(copy));require(w.session().name=="Room Take","Reopen saved copy");
    require(w.session().settings==saved.settings&&w.session().reference==saved.reference,"Settings round trip");
    for(int i=0;i<5;++i){
        const auto& src=saved.takes[i];const auto& dst=w.session().takes[i];
        require(*src.raw==*dst.raw&&*src.centered==*dst.centered&&src.pitch==dst.pitch,"Five takes round trip");
    }
    require(*saved.a.audio==*w.session().a.audio&&saved.a.markers==w.session().a.markers&&
            *saved.b.audio==*w.session().b.audio&&saved.b.markers==w.session().b.markers,"Deck round trip");
    click("deckB");click("next");click("listen");
    require(port.monitor()==longTake,"Stored B did not play");click("stop");
    click("deckA");click("listen");require(port.monitor().size()==(deck.end(0)-deck.markers.front().start)*4,"Stored A did not play");click("stop");
#ifdef NOREF_PLAYER
    // Re-check the exact preset exported below with the calibrated cue map.
    verifyKeys(false);
    std::cout<<"Editor ABI keyboard: all 8 A and 2 B regions match on-screen PCM, including -73 nudge after reopen\n";
#endif
    save(w.session(),dir+"/Studio.noref");
    std::cout<<"Preset Save As -> original -> reloaded copy, ten takes, pitch, settings, both decks exact and playable\n";
    auto exportFile=[&](QString output,int index){
        auto dst=dir+"/"+output;
        QTimer::singleShot(0,qApp,[=]{
            auto dialog=qobject_cast<QFileDialog*>(qApp->activeModalWidget());
            if(!dialog)return;
            dialog->selectNameFilter(dialog->nameFilters().at(index));
            dialog->selectFile(dst);static_cast<QDialog*>(dialog)->accept();
        });
        // Use a clean test destination so rerunning the proof never needs
        // to accept the overwrite prompt for a real user's file.
        require(!QFileInfo::exists(dst),"Expected an empty temporary export directory");
        click("export");require(QFileInfo(dst).size()>100,"Missing export");
    };
    QTemporaryDir exports;require(exports.isValid(),"Export directory");
    const auto proof=dir;dir=exports.path();
    for(auto suffix:QStringList{"A","B"}){
        if(suffix=="B")click("deckB");
        exportFile(suffix+".wav",0);exportFile(suffix+"-float.wav",1);exportFile(suffix+".json",2);exportFile(suffix+".nrb",3);
    }
    dir=proof;
    for(const auto& item:QDir(exports.path()).entryList(QDir::Files)){
        QFile raw(exports.filePath(item));require(raw.open(QIODevice::ReadOnly),"Read export");
        QFile copy(dir+"/"+item);require(copy.open(QIODevice::WriteOnly)&&copy.write(raw.readAll())==raw.size(),"Write proof");
    }
    std::cout<<"Both decks exported with WAV 24, float and JSON via the application dialog\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
