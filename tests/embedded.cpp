// SPDX-License-Identifier: AGPL-3.0-only
// This fixture constructs the same hosted window as the plug-in, but uses
// the simulated Qt audio port. No actual audio input or output is opened.
#include "window_fixture.hpp"
#include "fixture.hpp"
#include "fixture_port.hpp"
#include "../plugin/bridge.hpp"
#include "export.hpp"
#include "slices.hpp"
#include <QFileDialog>
#include <QInputDialog>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QStandardPaths>
using namespace nrt;
using namespace nr;
using namespace nr::ui;

namespace {
QByteArray voice(int i){
    auto samples=testvoice::vowel(i,168+i*8,12.,1.4,false,false);
    return QByteArray(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(float));
}
void destination(QString name){
    QTimer::singleShot(0,qApp,[=]{
        auto dialog=qobject_cast<QFileDialog*>(qApp->activeModalWidget());
        if(!dialog)return;
        dialog->selectFile(name);static_cast<QDialog*>(dialog)->accept();
    });
}
struct WorkingDir {
    QString saved=QDir::currentPath();
    ~WorkingDir(){QDir::setCurrent(saved);}
};
}
int main(int argc,char** argv)try{
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    QStandardPaths::setTestModeEnabled(true);
    check(argc==2,"Expected output folder");
    const auto proof=QDir(app.arguments()[1]).absolutePath()+"/";
    check(QDir().mkpath(proof),"Proof path");
    QTemporaryDir tmp;WorkingDir previous;
    check(tmp.isValid() && QDir::setCurrent(tmp.path()),"Private test directory");
    Session stray;stray.name="Not opted in";save(stray,tmp.filePath("DoNotScan.noref"));
    Host host,other;other.state.instance=72;
    auto first=hostedWindow(host.panel,&host.service,true);
    auto second=hostedWindow(other.panel,&other.service,true);
    auto& w=*first;
    Surface ui{w};
    w.show();flush();ui.layout();
    FixturePort port(w);
    auto picker=ui.control<QComboBox>("presets");
    check(picker->count()==2&&picker->findText("DoNotScan")<0,"Scanned arbitrary folder");
    check(!port.busy()&&host.writes==0&&!host.picks,"Opened audio or media automatically");
    QTimer::singleShot(0,qApp,[]{
        auto dlg=qobject_cast<QInputDialog*>(qApp->activeModalWidget());
        if(dlg){dlg->setTextValue("Dry vocals");dlg->accept();}
    });
    ui.click("start");
    check(w.file().isEmpty()&&w.session().name=="Dry vocals"&&QDir().entryList(QDir::Files).size()==1,"Implicit draft write");
    ui.click("record");port.feedFixture(voice(0).first(551));
    w.close();flush();check(!port.busy()&&!w.session().takes[0].raw,"Capture survived closing");
    w.show();flush();
    for(int i=0;i<5;++i){
        ui.click("take"+QString::number(i));ui.click("record");
        check(port.capture.active()&&!ui.control("bankChoose")->isEnabled(),"Bank switch during capture");
        auto bytes=voice(i);
        int before=host.headers;
        port.feedFixture(bytes.first(8719));flush();
        check(host.headers==before,"Meter updates queried track during capture");
        port.feedFixture(bytes.sliced(8719));flush();
        check(!port.capture.active()&&length(w.session().takes[i].raw)==Length,"Bad recording length");
        ui.click("raw"+QString::number(i));check(port.monitor()==bytes,"Original audition changed");
        ui.click("stop");
    }
    ui.click("center");ui.wait();check(w.session().ready(),"Vowels not centered");
    ui.click("centered");check(port.playing(),"No centered preview");ui.click("stop");
    ui.layout();ui.snap(proof+"NoRef-vowels.png");
    ui.click("scale");ui.control<QSpinBox>("count")->setValue(5);
    ui.click("preview");ui.wait();check(port.playing(),"No note preview");ui.click("stop");
    ui.click("build");ui.wait();ui.layout();
    check(ui.control<QSpinBox>("offset")->isEnabled(),"Missing generated nudge");
    const auto& a=w.session().a;
    check(a.markers.size()==5 && !host.writes,"A generated or leaked before Apply");
    const auto aAudio=a.audio;
    auto view=dynamic_cast<Slices*>(ui.control<QWidget>("slices"));
    check(view!=nullptr,"Missing slices");
    auto hit=QPoint(view->toX((a.markers[1].start+a.end(1))/2),view->height()/2);
    QTest::mouseClick(view,Qt::RightButton,Qt::NoModifier,hit);flush();
    check(port.monitor().size()==4*(a.end(1)-a.markers[1].start),"Region audition length");
    ui.click("stop");
    QTest::mouseDClick(view,Qt::LeftButton,Qt::NoModifier,hit);flush();
    check(a.markers.size()==6,"Could not split");
    ui.click("undo");check(a.markers.size()==5,"Undo split");
    ui.click("keys");ui.wait();ui.layout();
    ui.snap(proof+"NoRef-deck-A.png");
    ui.click("bankApply");ui.wait();
    check(host.writes==1&&host.image==voiceBank(a,false)&&w.file().isEmpty(),"Wrong A bank");
    const auto firstImage=host.image;
    ui.click("deckB");ui.click("recB");
    const auto shortB=voice(1).first(4*9231);
    port.feedFixture(shortB);ui.click("recB");ui.click("listen");
    check(port.monitor()==shortB,"B changed");ui.click("stop");
    ui.click("append");ui.click("recB");
    const auto longB=voice(4)+voice(0).first(4*16661);
    port.feedFixture(longB);check(port.capture.active(),"B stopped at five seconds");ui.click("recB");
    const auto& b=w.session().b;
    check(b.markers.size()==2&&b.markers[1].start==9231&&a.audio==aAudio&&host.image==firstImage,"B changed A or host");
    ui.click("listen");check(port.monitor()==longB,"Atonal PCM changed");ui.click("stop");
    ui.snap(proof+"NoRef-deck-B.png");
    // A renderer that completes after a close and immediate reopen must
    // neither replace this track nor play back in the reopened window.
    ui.control("bankApply")->click();w.hide();w.show();ui.wait();
    check(host.writes==1&&host.image==firstImage&&!port.busy(),"Late operation escaped hidden editor");
    ui.click("bankApply");ui.wait();
    check(host.writes==2&&host.image==voiceBank(b,true),"Wrong B bank");
    check(!other.writes&&!other.reads&&!other.picks&&!FixturePort(*second).busy()&&second->session().name.isEmpty(),"Sibling changed");
    const auto original=tmp.filePath("Dry vocals.noref");
    destination(original);ui.click("save");
    auto copy=load(original);
    check(copy.a.markers==a.markers&&copy.b.markers==b.markers&&*copy.b.audio==*b.audio,"Lost source state");
    for(int i=0;i<5;++i)check(*copy.takes[i].raw==*w.session().takes[i].raw,"Lost raw recordings");
    ui.click("bankEdit");ui.wait();
    check(w.file().isEmpty()&&!w.session().takes[0].raw&&!w.session().a.audio&&
          voiceBank(w.session().b,true)==host.image,"Baked bank confused with source");
    destination(original);ui.click("open");
    check(w.file()==original&&w.session().ready()&&w.session().b.markers.size()==2,"Source did not reopen");
    check(host.writes==2&&QDir().entryList(QDir::Files).size()==2,"Unrequested state mutation");
    ui.click("bankEdit");ui.wait();
    auto baked=tmp.filePath("Baked B.noref");
    destination(baked);ui.click("save");
    destination(original);ui.click("open");
    destination(baked);ui.click("open");
    check(ui.control("bankApply")->text()=="Apply B"&&ui.control("deckB")->isChecked()&&
          !w.session().takes[0].raw,"Reopened a bank-only project into empty recording mode");
    std::cout<<"Explicit simulated recording, five takes, A/B generation, slices, private project, close and sibling isolation OK\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
