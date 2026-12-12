// SPDX-License-Identifier: AGPL-3.0-only
#include "pitch.hpp"
#include "fixture.hpp"
#include <iostream>
using namespace nr;
int main()try{
    double worst=0;
    for(int i=0;i<5;i++){
        double hz=std::array<double,5>{88.2,130.81,183.65,261.63,438.4}[i];
        auto e=estimate(testvoice::vowel(i,hz,12,4.7,i==2));
        auto p=e.pitch;
        std::cout<<Vowels[i]<<" "<<hz<<" -> "<<p.hz<<" Hz, confidence="<<p.confidence<<" stable frames="<<p.first<<".."<<p.last<<" "<<e.reason.toStdString()<<"\n";
        require(p.valid()&&p.confidence>.78&&p.first>.19*Rate&&p.last<4.8*Rate,"voicing");
        worst=std::max(worst,std::abs(cents(p.hz,hz)));
    }
    require(worst<6.,"pitch precision");
    auto empty=estimate(Audio(Length)),wind=estimate(testvoice::noise(.12)),dc=estimate(Audio(Length,.5f));
    auto unstable=estimate(testvoice::vowel(3,256,380));
    auto brief=estimate(testvoice::vowel(1,221,0,.33));
    for(auto* e:{&empty,&wind,&dc,&unstable,&brief}){
        std::cout<<"Rejected: "<<e->reason.toStdString()<<"\n";
        require(!e->pitch.valid()&&!e->reason.isEmpty(),"unsafe tuning decision");
    }
    std::cout<<"Max error: "<<worst<<" cents.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
