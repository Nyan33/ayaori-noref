// SPDX-License-Identifier: AGPL-3.0-only
#include "voice.hpp"
#include <world/cheaptrick.h>
#include <world/d4c.h>
#include <world/synthesis.h>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace nr {
namespace {
constexpr int Step=Hop/2; // The spectral envelope is sampled every 5 ms.
constexpr double Period=1000.*Step/Rate;
constexpr int Pad=8; // warm up synthesis outside the audible region
double rms(const auto& x,int start,int count){
    double sum=0;
    for(int i=start;i<start+count;++i)sum+=double(x[i])*x[i];
    return std::sqrt(sum/count);
}
}
Voice::Voice(Wave raw):source(std::move(raw)){
    require(length(source)==Length,"Record a five-second vowel before tuning");
    for(float sample:*source)require(std::isfinite(sample)&&std::abs(sample)<=8,"Invalid voice input");
    const auto e=estimate(*source);
    detected=e.pitch;
    require(detected.valid(),qPrintable(e.reason));
    const auto& p=detected;

    CheapTrickOption tone;InitializeCheapTrickOption(Rate,&tone);
    tone.f0_floor=std::clamp(p.hz*.81,48.,85.);
    tone.fft_size=fft=GetFFTSizeForCheapTrick(Rate,&tone);
    D4COption noise;InitializeD4COption(&noise);
    // The nucleus has already passed independent periodicity and stability
    // tests. Don't use a second voicing decision to gate breathy frames.
    noise.threshold=0;
    bins=fft/2+1;
    rows=(p.last-p.first+Step-1)/Step+1;
    timbre.resize(size_t(rows)*bins);air.resize(timbre.size());
    std::vector<double> rawDouble(source->begin(),source->end()),time(rows),height(rows);
    std::vector<double*> envelope(rows),breath(rows);
    auto at=[&](int i){
        double hz=e.trace[std::clamp(i,0,int(e.trace.size())-1)].hz;
        return hz>0&&std::abs(cents(hz,p.hz))<135?hz:p.hz;
    };
    for(int i=0;i<rows;++i){
        int frame=std::min(p.first+i*Step,p.last-1);
        time[i]=frame/double(Rate);
        int a=frame/Hop;
        height[i]=std::lerp(at(a),at(a+1),(frame%Hop)/double(Hop));
        envelope[i]=timbre.data()+i*bins;breath[i]=air.data()+i*bins;
    }
    CheapTrick(rawDouble.data(),Length,Rate,time.data(),height.data(),rows,&tone,envelope.data());
    D4C(rawDouble.data(),Length,Rate,time.data(),height.data(),rows,fft,&noise,breath.data());
}

Audio Voice::render(int key,int percent)const{
    require(key>=24&&key<=96,"Use notes from C1 through C7");
    require(percent>=100&&percent<=300,"Use a sustain length from 100% to 300%");
    const int first=detected.first,last=detected.last,original=last-first;
    const int size=(original*percent+50)/100;
    // Stretch spectral time, never samples. WORLD interpolates the original
    // envelope and noise spectra at each pulse. Copying / repeating frame
    // indices instead would introduce staircase flutter at non-integer ratios.
    const int frames=rows+2*Pad;
    const double period=Period*percent/100.;
    const int pad=(Step*Pad*percent+50)/100;
    const double hz=midiHz(key);
    require(hz>Rate/fft+1.,"The requested pitch is too low to synthesize");
    std::vector<double> f0(frames,hz);
    std::vector<const double*> env(frames),breath(frames);
    for(int i=0;i<frames;++i){
        int row=std::clamp(i-Pad,0,rows-1);
        env[i]=timbre.data()+row*bins;breath[i]=air.data()+row*bins;
    }
    std::vector<double> result(size+2*pad);
    Synthesis(f0.data(),frames,env.data(),breath.data(),fft,period,Rate,int(result.size()),result.data());
    const double gain=std::clamp(rms(*source,first,original)/std::max(1e-8,rms(result,pad,size)),.1,4.);
    double peak=0;
    for(int i=0;i<size;++i){
        require(std::isfinite(result[pad+i]),"Voice synthesis failed");
        peak=std::max(peak,std::abs(result[pad+i]));
    }
    require(peak>1e-8,"Silent processed vowel");
    const double scale=std::min(gain,.966/peak);
    Audio audio(Length-original+size);
    std::copy_n(source->data(),first,audio.data());
    std::copy(source->begin()+last,source->end(),audio.begin()+first+size);
    // Preserve unvoiced attacks and releases at their original sample rate.
    // The crossfades run *inside* the detected vocal core, from/to raw audio.
    const int fade=std::min(original/5,Rate/64);
    for(int i=0;i<size;++i){
        const int edge=std::min(i,size-1-i);
        const double mix=edge>=fade?1.:.5-.5*std::cos(std::numbers::pi_v<double>*edge/fade);
        double dry=0;
        if(edge<fade)dry=(*source)[i<size/2?first+edge:last-1-edge];
        audio[first+i]=float(std::lerp(dry,result[pad+i]*scale,mix));
    }
    return audio;
}

Session centered(Session source){
    validate(source);
    // Recompute from the originals rather than trusting cached pitch metadata.
    for(auto& t:source.takes){
        require(bool(t.raw),"Record all five vowels");
        auto e=estimate(*t.raw);require(e.pitch.valid(),qPrintable(e.reason));t.pitch=e.pitch;
    }
    source.reference=commonKey(source.takes);
    for(auto& t:source.takes)t.centered=freeze(Voice(t.raw).render(source.reference));
    source.a={};
    validate(source);return source;
}
}
