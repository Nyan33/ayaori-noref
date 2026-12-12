// SPDX-License-Identifier: AGPL-3.0-only
#include "pitch.hpp"
#include "capture.hpp"
#include <algorithm>
#include <cmath>

namespace nr {
double midiHz(int midi){return 440.*std::exp2((midi-69)/12.);}
double cents(double hz,double reference){return 1200.*std::log2(hz/reference);}
namespace {
constexpr int PitchRate=12000,Last=207,First=12,N=360;
double quantile(std::vector<double> x,double proportion){
    if(x.empty())return 0;
    auto i=size_t(std::lround((x.size()-1)*proportion));
    std::nth_element(x.begin(),x.begin()+i,x.end());return x[i];
}
// A fixed comparison window for every lag avoids rewarding longer lags.
// Reject quiet/noisy windows before selecting the first credible trough.
Frame periodicity(const float* p,double floor){
    std::array<double,Last+2> df{},norm{};
    double sum=0,square=0;
    for(int i=0;i<N;i++){sum+=p[i];square+=p[i]*p[i];}
    Frame f;f.rms=std::sqrt(std::max(0.,square/N-(sum/N)*(sum/N)));
    if(f.rms<floor)return f;
    double acc=0;
    for(int lag=1;lag<=Last+1;++lag){
        double d=0;
        for(int i=0;i<N;++i){
            const auto v=p[i]-p[i+lag];d+=v*v;
        }
        df[lag]=d;acc+=d;norm[lag]=acc>1e-14?d*lag/acc:1;
    }
    // Integer lag quantisation on a bright vowel can make the *second*
    // period look more accurate. Compare fractional-lag troughs before
    // accepting a subharmonic rescue.
    struct Period {double lag=0,error=1;};
    auto candidate=[&](int i){
        const double a=df[i-1],b=df[i],c=df[i+1],den=a+c-2*b;
        const double shift=den>1e-12?std::clamp(.5*(a-c)/den,-.5,.5):0.;
        double lag=i+shift;
        int k=int(lag);
        double t=lag-k,err=0,normEnergy=0;
        for(int j=0;j<N;++j){
            auto q=p+j+k;
            double v=q[0]+.5*t*(q[1]-q[-1]+t*(2*q[-1]-5*q[0]+4*q[1]-q[2]+t*(3*(q[0]-q[1])+q[2]-q[-1])));
            double r=p[j]-v;
            err+=r*r;normEnergy+=p[j]*p[j]+v*v;
        }
        return Period{lag,std::clamp(err/(normEnergy+1e-15),0.,1.)};
    };
    Period winner;
    for(int lag=First;lag<=Last;++lag){
        if(norm[lag]<.38&&norm[lag]<norm[lag-1]&&norm[lag]<=norm[lag+1]){
            auto trial=candidate(lag);
            if(trial.error<.205){winner=trial;break;}
        }
    }
    if(!winner.lag)return f;
    const auto primary=winner;
    for(int k:{2,3}){
        int at=int(std::lround(primary.lag*k));
        if(at>Last)break;
        for(int i=at-2;i<=std::min(Last,at+2);++i){
            if(norm[i]>norm[i-1]||norm[i]>norm[i+1])continue;
            auto longer=candidate(i);
            if(longer.error<winner.error*.42&&winner.error-longer.error>.013)winner=longer;
        }
    }
    const double hz=PitchRate/winner.lag;
    if(hz<58||hz>980)return f;
    f.quality=1.-winner.error;f.hz=hz;
    return f;
}
}
Estimate estimate(std::span<const float> mono){
    Estimate e;
    if(mono.size()<Rate/5){e.reason="Too short: hold a vowel for at least 0.25 s.";return e;}
    auto data=resample(mono,Rate,PitchRate);
    auto size=int(data.size());
    const int n=int((mono.size()+Hop-1)/Hop);
    e.trace.resize(n);
    std::vector<double> energies;
    for(int i=0;i+120<size;i+=120){
        double sum=0,sq=0;
        for(int j=0;j<120;j++){sum+=data[i+j];sq+=data[i+j]*data[i+j];}
        energies.push_back(std::sqrt(std::max(0.,sq/120-(sum/120)*(sum/120))));
    }
    double rmsRef=quantile(energies,.95);
    if(quantile(energies,.995)<.00125){e.reason="Silence: check the microphone or move closer.";return e;}
    std::vector<double> tones;
    int active=0;
    const double gate=std::max(.00085,.045*rmsRef);
    for(int i=0;i<n;++i){
        const int center=i*120;
        const int first=std::clamp(center-N/2-25,0,size-N-Last-2);
        auto& f=e.trace[i];f=periodicity(data.data()+first,gate);
        if(f.rms>=gate)active++;
        if(f.hz>0)tones.push_back(f.hz);
    }
    if(tones.size()<15||tones.size()*3<size_t(active)){
        e.reason="No steady pitch: record a voiced vowel, not air or noise.";return e;
    }
    double coarse=quantile(tones,.5);
    int begin=0,best=0,end=0,gap=0;
    for(int i=0;i<n;++i){
        auto f=e.trace[i];
        if(f.hz<=0||std::abs(cents(f.hz,coarse))>135){
            if(++gap>3)begin=i+1;
            continue;
        }
        gap=0;if(i+1-begin>end-best){best=begin;end=i+1;}
    }
    std::vector<double> local,qualities;
    for(int i=best;i<end;++i){
        const auto f=e.trace[i];
        if(f.hz>0&&std::abs(cents(f.hz,coarse))<=135){
            local.push_back(f.hz);qualities.push_back(f.quality);
        }
    }
    if(local.size()<18||local.size()*2<tones.size()){
        e.reason="Unstable pitch: sing just one sustained note.";return e;
    }
    const auto center=quantile(local,.5);
    std::vector<double> dev;
    for(double hz:local)dev.push_back(std::abs(cents(hz,center)));
    const double spread=quantile(dev,.85);
    const double q=quantile(qualities,.5);
    const double confidence=q*std::clamp(1.-spread/260.,0.,1.)*std::min(1.,local.size()/25.);
    if(confidence<.63||spread>86){
        e.reason="Low pitch confidence: sustain one note in a quiet spot and retake.";
        e.pitch.confidence=confidence;
        return e;
    }
    e.pitch={center,confidence,spread,best*Hop,std::min(int(mono.size()),end*Hop)};
    return e;
}
int commonKey(const std::array<Take,5>& t){
    std::array<double,5> hz{};
    for(int i=0;i<5;++i){
        if(!t[i].pitch.valid())return -1;
        hz[i]=t[i].pitch.hz;
    }
    std::sort(hz.begin(),hz.end());
    return std::clamp(int(std::lround(69+12*std::log2(hz[2]/440))),0,127);
}
}
