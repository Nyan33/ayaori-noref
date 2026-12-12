// SPDX-License-Identifier: AGPL-3.0-only
#include "voice.hpp"
#include "fixture.hpp"
#include <iostream>

using namespace nr;
namespace {
// Independent harmonic-energy probe, not the pitch detector used by NoRef.
double energy(std::span<const float> x,double hz){
    const double w=testvoice::tau*hz/Rate,c=2*std::cos(w);
    double d=0,t=0;
    for(float sample:x){
        double u=sample+c*d-t;
        t=d;d=u;
    }
    return (t*t+d*d-c*d*t)/(x.size()*x.size());
}
void checkResonances(std::span<const float> segment,double hz){
    auto crest=[&](double center,double width){
        double best=0,at=0;
        for(int i=1;i*hz<3400;++i){
            if(std::abs(i*hz-center)>width)continue;
            double power=energy(segment,i*hz);
            if(power>best){best=power;at=i*hz;}
        }
        return at;
    };
    double f1=crest(740,310),f2=crest(1240,260),f3=crest(2490,460);
    std::cout<<" resonance maxima "<<f1<<" / "<<f2<<" / "<<f3<<" Hz\n";
    require(std::abs(f1-740)<160&&std::abs(f2-1240)<160&&std::abs(f3-2490)<180,
        "Resonant envelope followed pitch");
}
}
int main()try{
    auto input=freeze(testvoice::vowel(0,164.81,10.,1.45));
    Voice voice(input);const auto p=voice.pitch();
    for(auto key:{48,57})for(auto percent:{100,137,185,300}){
        auto x=voice.render(key,percent);
        const int expected=Length+int(std::lround((p.last-p.first)*(percent/100.-1.)));
        require(int(x.size())==expected,"Duration not independent of pitch");
        require(std::equal(input->begin(),input->begin()+p.first,x.begin()),"Changed raw consonant");
        require(std::equal(input->begin()+p.last,input->end(),x.end()-(Length-p.last)),"Changed release");
        for(float s:x)require(std::isfinite(s)&&std::abs(s)<1,"Invalid level");
        auto core=std::span<const float>(x).subspan(p.first+Rate/6,Rate*2/3);
        double hz=midiHz(key);
        const double fundamental=energy(core,hz);
        require(fundamental>1e-6&&fundamental>80*std::max(energy(core,hz-7.),energy(core,hz+7.)),
            "Lost target pitch");
        std::cout<<pitchName(key).toStdString()<<", "<<percent<<"%, "<<x.size()<<" frames;";
        checkResonances(core,hz);
    }
    for(auto key:{24,96}){
        auto x=voice.render(key,125);
        for(float s:x)require(std::isfinite(s)&&std::abs(s)<1,"Out-of-range level at note limits");
    }
    for(int key:{23,97}){
        bool failed=false;
        try{voice.render(key);}catch(const std::runtime_error&){failed=true;}
        require(failed,"Unusable pitch accepted");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
