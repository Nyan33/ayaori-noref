// SPDX-License-Identifier: AGPL-3.0-only
// Load the actual staged editor. Do not link the editor or synthesis engine.
// This test never clicks Record or opens system audio.
#include "window_fixture.hpp"
#include "aystate_v2.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <QPointer>
#include <QTemporaryDir>
#include <bit>
#include <cmath>
#include <future>
using namespace nrt;
namespace {
QByteArray fixture(){
    QByteArray bytes(24+3*12+48000*4,0);
    uint8_t* p=reinterpret_cast<uint8_t*>(bytes.data());
    std::memcpy(p,"NRB1",4);
    ay_put32_v2(p+4,1);ay_put32_v2(p+8,48000);ay_put32_v2(p+16,3);ay_put32_v2(p+20,48000);
    for(unsigned i=0;i<3;i++){
        ay_put32_v2(p+24+i*12,i*16000);ay_put32_v2(p+28+i*12,(i+1)*16000);ay_put32_v2(p+32+i*12,60+i);
    }
    for(unsigned i=0;i<48000;i++){
        float sample=float(.4*std::sin(.03*i)*std::sin(.002*i));
        ay_put32_v2(p+60+i*4,std::bit_cast<uint32_t>(sample));
    }
    return bytes;
}
QMainWindow& visibleNoRef(){
    for(auto window:QApplication::topLevelWidgets())if(window->isVisible()&&window->objectName()=="noRefStudio")
        return *qobject_cast<QMainWindow*>(window);
    throw std::runtime_error("Companion did not create its own window");
}
QByteArray bytes(const QString& path){QFile f(path);check(f.open(QIODevice::ReadOnly),"Missing package data");return f.readAll();}
}
int main(int argc,char** argv)try{
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    check(argc==3,"Expected package path and proof directory");
    const auto args=app.arguments();
    QDir package(args[1]);check(QDir().mkpath(args[2]),"Proof path");
    const QString proof=args[2]+"/";
    const auto manifest=QJsonDocument::fromJson(bytes(package.filePath("manifest.json"))).object();
    const auto descriptor=QJsonDocument::fromJson(bytes(package.filePath("editor.json"))).object();
    check(descriptor.size()==7&&descriptor["abi"].toInt()==1&&descriptor["id"]=="org.ayaori.noref"&&
          descriptor["format"]=="ayeditor"&&descriptor["backend"]=="qt6-widgets","Editor metadata");
    auto verify=[&](auto object){
        const auto file=package.filePath(object["module"].toString());
        check(object["sha256"].toString()==QString::fromLatin1(QCryptographicHash::hash(bytes(file),QCryptographicHash::Sha256).toHex()),"Package digest");
        return file;
    };
    verify(manifest);
    check(descriptor["processorSha256"]==manifest["sha256"],"Processor binding");
    app.setStyleSheet("QLabel { padding: 0px; }");
    const auto css=app.styleSheet();const auto palette=app.palette();const auto font=app.font();
    const auto locale=QLocale();auto* style=app.style();
    for(int pass=0;pass<2;pass++){
        QLibrary library(verify(descriptor));library.setLoadHints(QLibrary::ResolveAllSymbolsHint);
        check(library.load(),qPrintable(library.errorString()));
        auto entry=reinterpret_cast<AyEditorEntryV1>(library.resolve("ayaori_editor_v1"));
        auto bank=reinterpret_cast<AyCreateBankEditorV1>(library.resolve(AY_EDITOR_BANK_SYMBOL_V1));
        check(entry&&bank&&!entry(0)&&!entry(2),"Unsupported ABI");
        auto api=entry(AY_EDITOR_ABI_V1);
        check(api&&api->size==sizeof(*api)&&!api->meterBytes&&!api->reserved&&
              !std::strcmp(api->id,"org.ayaori.noref"),"Editor handshake");
        Host a,b;b.state.instance=89;
        check(!api->create(nullptr)&&!bank(nullptr,&a.service)&&!bank(&a.panel,nullptr),"Invalid factory arguments");
        auto invalid=a.panel;invalid.read=nullptr;check(!api->create(&invalid),"Missing callback accepted");
        auto bad=a.service;bad.size--;check(!bank(&a.panel,&bad),"Short service accepted");
        check(std::async(std::launch::async,[&]{return !api->create(&a.panel);}).get(),"Created off UI thread");
        auto legacy=api->create(&b.panel);
        check(legacy&&!api->visible(legacy)&&api->show(legacy),"Fallback open");
        flush();Surface old{visibleNoRef()};
        check(!old.w.findChild<QPushButton*>("bankApply")&&old.control("start"),"False Apply in old host");
        old.layout();api->close(legacy);api->close(legacy);
        check(!api->visible(legacy),"Fallback close");
        a.image=fixture();
        auto handle=bank(&a.panel,&a.service);
        check(handle&&!api->visible(handle)&&api->show(handle),"New host open");flush();
        Surface ui{visibleNoRef()};QPointer<QMainWindow> window=&ui.w;
        check(!a.picks&&!a.reads&&!a.writes&&!ui.control("bankApply")->isEnabled(),"Implicit bank action");
        check(!QPixmap(":/org.ayaori.noref/resources/encoder.png").isNull(),"Missing hardware asset");
        ui.layout();ui.snap(proof+"NoRef-start.png");
        a.reject=true;ui.click("bankChoose");
        check(a.picks==1&&!a.state.status&&!a.reads,"Cancel changed bank");
        a.reject=false;ui.click("bankChoose");ui.click("bankEdit");ui.wait();
        check(a.reads==1&&ui.control("bankApply")->text()=="Apply A","Bank copy missing");
        auto nudge=ui.w.findChild<QWidget*>("offset");
        check(!nudge||!nudge->isVisible(),"Nudge cannot move baked cues");
        ui.click("playback");ui.layout();
        auto level=ui.control<QDoubleSpinBox>("host7101");
        level->setValue(.45);flush();check(a.edits==1&&a.values[0]==.45f&&!a.gesture,"Player routing");
        a.reject=true;level->setValue(.99);flush();
        check(a.edits==1&&a.values[0]==.45f&&!a.gesture&&level->value()==.45,"Gesture rollback");
        a.reject=false;ui.click("next");ui.click("remove");
        ui.snap(proof+"NoRef-slice.png");ui.click("bankApply");ui.wait();
        check(a.writes==1&&a.image.size()==fixture().size()-12&&a.values[0]==.45f,"Edited bank mismatch");
        ui.click("undo");ui.click("bankApply");ui.wait();
        check(a.writes==2&&a.image==fixture(),"Cue undo");
        ++a.state.revision;
        check(QTest::qWaitFor([&]{return !ui.control("bankApply")->isEnabled();},1500),"Host Undo not detected");
        auto release=ui.control<QDoubleSpinBox>("host7103");
        release->setValue(12.5);flush();
        check(a.values[2]==12.5f&&!ui.control("bankApply")->isEnabled(),"Parameter edit silently cleared stale guard");
        ui.click("bankRefresh");
        check(ui.control("bankApply")->isEnabled(),"Refresh failed");
        ui.control<QDoubleSpinBox>("host7104")->setValue(2);flush();
        auto trigger=ui.control<QComboBox>("host7102");
        QTest::keyClick(trigger,Qt::Key_Down);flush();
        check(a.values[3]==2&&a.values[1]==1&&a.edits==4&&!a.gesture,"Playback controls did not reach host");
        a.state.status=AY_BANK_MISSING;a.state.bytes=0;++a.state.revision;
        ui.click("bankRefresh");check(!ui.control("bankApply")->isEnabled()&&!level->isEnabled()&&
              ui.control("bankChoose")->text()=="Relink .nrb","Missing file not protected");
        ui.click("bankChoose");check(a.state.status==AY_BANK_READY&&level->isEnabled(),"Relink");
        ui.w.close();flush();check(!api->visible(handle)&&window,"Native close destroyed draft");
        check(api->show(handle)&&ui.control("bankApply")->isEnabled(),"Reopen lost draft");
        check(!b.edits&&!b.picks&&!b.reads&&!b.writes,"Sibling instance touched");
        // Start a real asynchronous transaction, close and destroy before
        // returning control to Qt. A stale completion must never publish.
        ui.control("bankApply")->click();
        api->close(handle);api->destroy(handle);api->destroy(legacy);flush();
        check(!window&&a.writes==2,"Late apply after destroy");
        check(app.style()==style&&app.palette()==palette&&app.font()==font&&
              app.styleSheet()==css&&QLocale()==locale,"Mutated host UI defaults");
        check(library.unload(),"Unload failed");flush();
    }
    std::cout<<"Verified editor fingerprint, two load/unload cycles, fallback, loaded slices, parameters, Apply/Undo, relink, close and late work\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
