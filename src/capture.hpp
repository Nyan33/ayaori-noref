// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
#include <QAudioFormat>
#include <QByteArray>
#include <span>

namespace nr {
Audio resample(std::span<const float> input,int from,int to);
QByteArray outputPCM(std::span<const float> mono,const QAudioFormat& dst);
class Capture {
    QAudioFormat format;
    int limit=0, bytes=0;
    bool fixed=false;
    Audio data;
    QByteArray partial;
    float peak=0;
public:
    void arm(const QAudioFormat& f,bool vowel,int room=MaxB);
    bool active()const{return limit>0;}
    bool full()const{return active()&&int(data.size())==limit;}
    int frequency()const{return format.sampleRate();}
    int frames()const{return int(data.size());}
    double seconds()const{return active()?frames()/double(format.sampleRate()):0;}
    double remaining()const{return active()?(limit-frames())/double(format.sampleRate()):0;}
    float level()const{return peak;}
    std::span<const float> live()const{return data;}
    void feed(QByteArrayView);
    Wave finish();
    void cancel();
};
}
