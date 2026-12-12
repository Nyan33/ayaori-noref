// SPDX-License-Identifier: AGPL-3.0-only
#include "capture.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <cstring>

namespace nr {
namespace {
constexpr double pi=std::numbers::pi_v<double>;
void checkFormat(const QAudioFormat& f){
    require(f.isValid()&&f.sampleRate()>=8000&&f.sampleRate()<=192000&&f.channelCount()>=1&&
            f.channelCount()<=8&&f.bytesPerSample()>0&&f.bytesPerFrame()>0,"Unsupported audio format");
}
template<typename T> T readSample(const char* x){
    T v{};std::memcpy(&v,x,sizeof(T));return v;
}
float decode(const char* data,QAudioFormat::SampleFormat fmt){
    switch(fmt){
    case QAudioFormat::UInt8:return (int(readSample<uint8_t>(data))-128)/128.f;
    case QAudioFormat::Int16:return readSample<int16_t>(data)/32768.f;
    case QAudioFormat::Int32:return float(readSample<int32_t>(data)/2147483648.);
    case QAudioFormat::Float:{
        float x=readSample<float>(data);
        require(std::isfinite(x),"Input is not finite");return std::clamp(x,-1.f,1.f);}
    default:throw std::runtime_error("Unsupported input");
    }
}
}

// Offline band-limited clock conversion. A 1 kHz stream keeps its frequency;
// this is never used to generate a shifted note.
Audio resample(std::span<const float> input,int from,int to){
    require(from>=8000&&from<=192000&&to>=8000&&to<=192000,"Invalid clock");
    if(from==to||input.empty())return Audio(input.begin(),input.end());
    const int64_t n=(int64_t(input.size())*to+from/2)/from;
    require(n>=0&&n<=int64_t(MaxB)*4,"Clock conversion exceeds limit");
    constexpr int half=32, phases=1024;
    using Kernel=std::array<double,half*2>;
    std::vector<Kernel> taps(phases);
    double fc=std::min(1.,double(to)/from)*.95;
    for(int q=0;q<phases;q++){
        double norm=0;
        for(int t=-half+1;t<=half;t++){
            const double x=t-q/double(phases);
            const double window=.42+.5*std::cos(pi*x/half)+.08*std::cos(2*pi*x/half);
            const double v=(x==0?fc:std::sin(pi*x*fc)/(pi*x))*window;
            taps[q][t+half-1]=v;norm+=v;
        }
        for(auto& t:taps[q])t/=norm;
    }
    Audio out(n,0.f);
    for(int64_t i=0;i<n;++i){
        const int64_t pos=(i*from*phases+to/2)/to;
        const int center=int(pos/phases);
        const auto& kernel=taps[pos%phases];
        double sum=0;
        for(int t=-half+1;t<=half;++t)
            sum+=kernel[t+half-1]*input[std::clamp(center+t,0,int(input.size())-1)];
        out[i]=float(sum);
    }
    return out;
}
void Capture::arm(const QAudioFormat& f,bool vowel,int room){
    checkFormat(f);
    cancel();format=f;bytes=f.bytesPerFrame();fixed=vowel;
    require(room>0&&room<=MaxB,"Deck B is full");
    // Reserve room in the project's 48-kHz clock before accepting input.
    // Also cap unconverted microphone memory at 86.4 million float frames.
    limit=vowel?Seconds*f.sampleRate():int(std::min<int64_t>(MaxB,int64_t(room)*f.sampleRate()/Rate));
    require(limit>0,"Deck B is full");
    data.reserve(size_t(f.sampleRate())*5);
}
void Capture::cancel(){limit=0;data.clear();partial.clear();peak=0;}
void Capture::feed(QByteArrayView in){
    require(active(),"Capture is not armed");
    if(full())return;
    if(in.empty())return;
    partial.append(in.data(),in.size());
    const int n=int(std::min<qsizetype>(limit-frames(),partial.size()/bytes));
    peak=0;
    const char* p=partial.constData();
    for(int i=0;i<n;i++,p+=bytes){
        // Front stereo pair only; don't fold surround/LFE into the microphone.
        float sample=decode(p,format.sampleFormat());
        if(format.channelCount()>1)sample=.5f*(sample+decode(p+format.bytesPerSample(),format.sampleFormat()));
        data.push_back(sample);peak=std::max(peak,std::abs(sample));
    }
    if(full())partial.clear();else partial.remove(0,n*bytes);
}
Wave Capture::finish(){
    require(active(),"Capture is not armed");
    require(!fixed||full(),"Vowel capture was interrupted");
    require(frames()>=1,"Empty recording");
    auto samples=format.sampleRate()==Rate?std::move(data):resample(data,format.sampleRate(),Rate);
    require(!fixed||int(samples.size())==Length,"Incorrect five-second length");
    require(!samples.empty()&&samples.size()<=MaxB,"No complete output frame");
    cancel();
    return freeze(std::move(samples));
}
QByteArray outputPCM(std::span<const float> mono,const QAudioFormat& dst){
    checkFormat(dst);
    const auto frames=(int64_t(mono.size())*dst.sampleRate()+Rate/2)/Rate;
    require(frames>0&&frames*dst.bytesPerFrame()<=int64_t(512)*1024*1024,
            "Preview a shorter region");
    Audio converted;
    if(dst.sampleRate()!=Rate){converted=resample(mono,Rate,dst.sampleRate());mono=converted;}
    const auto length=qsizetype(mono.size())*dst.bytesPerFrame();
    require(length<=qsizetype(512)*1024*1024,"Preview a shorter region");
    // Unsigned 8-bit PCM centers silence at 128, including unused outputs.
    QByteArray bytes(length,dst.sampleFormat()==QAudioFormat::UInt8?char(128):char(0));
    char* out=bytes.data();
    for(float sample:mono){
        require(std::isfinite(sample),"Invalid output");
        double s=std::clamp(double(sample),-1.,1.);
        for(int ch=0;ch<std::min(dst.channelCount(),2);ch++){
            auto put=[&](auto v){std::memcpy(out+ch*dst.bytesPerSample(),&v,sizeof(v));};
            switch(dst.sampleFormat()){
            case QAudioFormat::UInt8:put(uint8_t(std::clamp(std::lround(s*128)+128,0L,255L)));break;
            case QAudioFormat::Int16:put(int16_t(std::clamp(std::lround(s*32768),-32768L,32767L)));break;
            case QAudioFormat::Int32:put(int32_t(std::clamp(std::llround(s*2147483648.),-2147483648LL,2147483647LL)));break;
            case QAudioFormat::Float:put(float(s));break;
            default:throw std::runtime_error("Unsupported output");
            }
        }
        out+=dst.bytesPerFrame();
    }
    return bytes;
}
}
