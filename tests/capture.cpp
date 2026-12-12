// SPDX-License-Identifier: AGPL-3.0-only
#include "capture.hpp"
#include <cmath>
#include <iostream>
using namespace nr;
static QAudioFormat format(int hz,QAudioFormat::SampleFormat bits,int channels) {
    QAudioFormat f;f.setSampleFormat(bits);f.setSampleRate(hz);f.setChannelCount(channels);return f;
}
int main()try{
    Session s;s.name="Record";
    int runs=0;
    Audio x(Length+4800);
    for(int i=0;i<int(x.size());++i)x[i]=.6*std::sin(i*2*3.141592653589793*227/Rate);
    for(const auto& f:{format(48000,QAudioFormat::Float,1),format(44100,QAudioFormat::Int16,2),
                       format(96000,QAudioFormat::Int32,2),format(22050,QAudioFormat::UInt8,1),
                       format(48000,QAudioFormat::Int16,1)}){
        auto src=outputPCM(x,f);
        Capture cap;cap.arm(f,true);int off=0;
        while(off<src.size()){
            int n=std::min(int(src.size())-off,(off%701)+127);
            cap.feed(QByteArrayView(src.constData()+off,n));off+=n;
        }
        require(cap.full()&&cap.frames()==5*f.sampleRate()&&cap.seconds()==5.0&&cap.remaining()==0,"Clock limit");
        auto wave=cap.finish();
        require(length(wave)==Length&&!cap.active(),"canonical 48 kHz");
        double err=0;
        for(int i=100;i<Length-100;i++){double d=(*wave)[i]-x[i];err+=d*d;}
        err=std::sqrt(err/(Length-200));
        require(err<(f.sampleFormat()==QAudioFormat::UInt8?.004:.00009),"Resampler");
        s.replace(runs,wave);
        std::cout<<Vowels[runs++]<<" "<<f.sampleRate()<<" Hz "<<f.channelCount()<<" ch -> "<<length(wave)<<" frames, RMS error "<<err<<'\n';
    }
    auto surround=outputPCM(Audio{.5f,-.5f},format(48000,QAudioFormat::UInt8,6));
    for(int i=0;i<12;i++)
        require(uint8_t(surround[i])==(i%6<2?(i<6?192:64):128),"Unused channels must be silent");
    bool refused=false;
    try{(void)outputPCM(Audio(4194305,0),format(192000,QAudioFormat::Float,8));}
    catch(const std::runtime_error&){refused=true;}
    require(refused,"Oversized format conversion allocated a full preview");
    auto before=s;
    Capture c;c.arm(format(48000,QAudioFormat::Float,1),true);
    c.feed(QByteArrayView(reinterpret_cast<const char*>(x.data()),1021));
    bool interrupted=false;try{s.replace(3,c.finish());}catch(...){interrupted=true;}c.cancel();
    require(interrupted&&before.takes[3].raw==s.takes[3].raw,"interruption preserved");
    s.replace(3,freeze(Audio(Length,.02f)));
    for(int i=0;i<5;i++)require((s.takes[i].raw==before.takes[i].raw)==(i!=3),"retake isolation");
    c.arm(format(Rate,QAudioFormat::Float,1),false);
    c.feed(QByteArrayView(reinterpret_cast<const char*>(x.data()),x.size()*sizeof(float)));
    require(!c.full()&&*c.finish()==x,"B retains natural timing even past 5 s");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
