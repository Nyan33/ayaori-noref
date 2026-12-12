// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "capture.hpp"
#include <QAudioSource>
#include <QAudioSink>
#include <QBuffer>
#include <QTimer>
#include <QElapsedTimer>
#include <functional>
namespace nr {
class Port final {
    bool simulated;
    float volume=.65f;
    QTimer tick;QElapsedTimer activity;
    std::unique_ptr<QAudioSource> input;
    std::unique_ptr<QAudioSink> output;
    QIODevice* source=nullptr;
    QBuffer preview;
    void read(QIODevice&);
    void poll();
    void failed(QString why);
public:
    Capture capture;
    std::function<void()> changed;
    std::function<void(Wave)> recorded;
    std::function<void(QString)> error;
    explicit Port(bool simulate=false);
    ~Port(){stop();}
    void start(bool fiveSeconds,int room=MaxB);
    void finish();
    void stop();
    void setVolume(int percent){volume=.01f*std::clamp(percent,0,100);if(output)output->setVolume(volume);}
    void play(std::span<const float> mono);
    bool playing()const{return output||preview.isOpen();}
    bool busy()const{return capture.active()||playing();}
#ifdef NOREF_TEST
    void feedFixture(QByteArray data);
    QByteArray monitor()const{return preview.data();}
#endif
};
}
