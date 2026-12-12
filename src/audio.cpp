// SPDX-License-Identifier: AGPL-3.0-only
#include "audio.hpp"
#include <QMediaDevices>

namespace nr {
namespace {
QAudioFormat working(){
    QAudioFormat f;f.setChannelCount(1);f.setSampleFormat(QAudioFormat::Float);f.setSampleRate(Rate);return f;
}
QAudioFormat clockFor(const QAudioDevice& dev){
    auto f=working();if(dev.isFormatSupported(f))return f;
    f.setSampleFormat(QAudioFormat::Int16);if(dev.isFormatSupported(f))return f;
    return dev.preferredFormat();
}
}
Port::Port(bool fake):simulated(fake){
    tick.setInterval(12);tick.setTimerType(Qt::PreciseTimer);
    QObject::connect(&tick,&QTimer::timeout,&tick,[this]{poll();});
}
void Port::stop(){
    tick.stop();
    source=nullptr;
    if(input){input->reset();input.reset();}
    if(output){output->reset();output.reset();}
    preview.close();preview.setData(QByteArray{});
    capture.cancel();
}
void Port::failed(QString why){
    stop();if(error)error(why);
}
void Port::start(bool fiveSeconds,int room)try{
    stop();
    if(simulated){capture.arm(working(),fiveSeconds,room);if(changed)changed();return;}
    auto dev=QMediaDevices::defaultAudioInput();
    require(!dev.isNull(),"No microphone available. Check system input and permission.");
    auto fmt=clockFor(dev);
    capture.arm(fmt,fiveSeconds,room);
    input=std::make_unique<QAudioSource>(dev,fmt);
    input->setBufferSize(fmt.bytesForDuration(200000));
    source=input->start();
    require(source&&input->error()==QAudio::NoError,"Could not start microphone. Check app permission.");
    activity.start();tick.start();if(changed)changed();
}catch(const std::exception& e){failed(e.what());}
void Port::read(QIODevice& device){
    // Qt's QIODevice interface runs on the application thread. Finish
    // releases the source; never read the same object afterwards.
    while(device.bytesAvailable()>0&&capture.active()){
        auto bytes=device.read(32768);
        if(bytes.isEmpty())break;
        capture.feed(bytes);activity.restart();
        if(capture.full()){finish();return;}
    }
    if(changed)changed();
}
void Port::poll()try{
    if(input){
        require(source&&input->error()==QAudio::NoError&&input->state()!=QAudio::StoppedState,
                "Input interrupted. The previous take is unchanged.");
        require(activity.elapsed()<2500,"No microphone frames. Check system input.");
        read(*source);
    }else if(output){
        if(output->error()!=QAudio::NoError && output->error()!=QAudio::UnderrunError){
            failed("Playback interrupted. Check system output.");return;
        }
        if(output->state()==QAudio::IdleState||output->state()==QAudio::StoppedState){
            stop();if(changed)changed();
        }
    }
}catch(const std::exception& e){failed(e.what());}
void Port::finish()try{
    if(input&&source&&capture.active()&&!capture.full()){
        // Drain the audio that was already queued at Stop. Taking a snapshot
        // prevents recording additional frames arriving after the button.
        qint64 pending=source->bytesAvailable();
        while(pending>0&&!capture.full()){
            auto chunk=source->read(std::min<qint64>(32768,pending));
            if(chunk.isEmpty())break;
            capture.feed(chunk);pending-=chunk.size();
        }
    }
    auto take=capture.finish();stop();
    if(recorded)recorded(std::move(take));
    if(changed)changed();
}catch(const std::exception& e){failed(e.what());}
void Port::play(std::span<const float> mono)try{
    stop();require(!mono.empty(),"Record a take first.");
    QAudioFormat fmt=working();
    if(!simulated){
        auto dev=QMediaDevices::defaultAudioOutput();require(!dev.isNull(),"No audio output is available.");
        fmt=clockFor(dev);output=std::make_unique<QAudioSink>(dev,fmt);
    }
    preview.setData(outputPCM(mono,fmt));
    require(preview.open(QIODevice::ReadOnly),"Could not prepare preview");
    if(output){output->setVolume(volume);output->start(&preview);
        require(output->error()==QAudio::NoError,"Could not open the system output.");tick.start();}
    if(changed)changed();
}catch(const std::exception& e){failed(e.what());}
#ifdef NOREF_TEST
void Port::feedFixture(QByteArray bytes){
    require(simulated&&capture.active(),"Inactive fixture port");
    QBuffer device(&bytes);require(device.open(QIODevice::ReadOnly),"fixture stream");read(device);
}
#endif
}
