// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
#include <cmath>
#include <numbers>
#include <algorithm>
namespace testvoice {
inline constexpr double tau=2*std::numbers::pi_v<double>;
struct Noise {
    unsigned state=293041;
    float operator()(){state=1664525u*state+1013904223;return float(state>>8)/8388608-1;}
};
inline nr::Audio noise(double amount){
    nr::Audio v(nr::Length);Noise n;for(auto& x:v)x=n()*amount;return v;
}
// Synthetic glottal source with three resonant vocal-tract peaks. No voice
// clips or game samples. A breath attack, drift and a quiet tail test gating.
inline nr::Audio vowel(int vowel,double hz,double vibrato=12,double end=4.72,bool weak=false,bool breath=true){
    constexpr int formants[5][3]={{740,1240,2490},{510,865,2410},{310,770,2170},{385,2210,2890},{298,1030,2450}};
    nr::Audio data(nr::Length);Noise n;
    constexpr int size=8192;
    std::array<float,size> cycle{};
    int count=std::min(90,int(10500/hz));
    for(int i=1;i<=count;++i){
        double f=i*hz;
        auto peak=[&](int k,double w){double x=(f-formants[vowel][k])/w;return std::exp(-.5*x*x);};
        double a=i==1?(weak?.003:.32):.24/std::pow(i,.85);
        a+=.69*peak(0,95)+.43*peak(1,105)+.18*peak(2,155);
        if(i==1&&weak)a=.002;
        for(int j=0;j<size;++j)cycle[j]+=float(a*std::sin(tau*i*j/size+i*i*.49));
    }
    double max=0;for(auto x:cycle)max=std::max(max,std::abs(double(x)));
    double phase=0;
    for(int i=0;i<int(data.size());++i){
        double t=i/double(nr::Rate);
        double swell=.78+.125*std::sin(tau*2.7*t)+.07*std::sin(tau*.72*t);
        double env=std::clamp(std::min((t-.24)*16,(end-t)*9),0.,1.);
        const auto shift=vibrato*(std::sin(tau*5.2*t)+.14*std::sin(tau*2.2*t));
        phase+=hz*std::exp2(shift/1200.)*size/nr::Rate;if(phase>=size)phase-=size;
        const auto j=int(phase);double sample=std::lerp(cycle[j],cycle[(j+1)%size],float(phase-j));
        data[i]=float(env*swell*.68*sample/max+(breath?n()*(t>.085&&t<.22?.052:.00012):0));
    }
    return data;
}
}
