// SPDX-License-Identifier: AGPL-3.0-only
#include "scale.hpp"
#include "fixture.hpp"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cmath>

using namespace nr;
int main(int argc,char** argv)try{
    bool external=argc==3;
    auto raw=testvoice::vowel(0,164.81,10.,1.02,false,false);
    if(external){
        std::ifstream input(argv[2],std::ios::binary);
        require(input.read(reinterpret_cast<char*>(raw.data()),Length*4).good()&&input.peek()==EOF,
            "Expected 240000 float frames");
    }
    auto original=freeze(raw);
    Voice voice(original);auto p=voice.pitch();
    std::cout<<"Input: "<<p.hz<<" Hz, attack up to frame "<<p.first<<"\n";
    auto centeredVoice=voice.render(54),high=voice.render(60,150);
    require(std::equal(raw.begin(),raw.begin()+p.first,centeredVoice.begin())&&
        std::equal(raw.begin(),raw.begin()+p.first,high.begin()),"Changed raw attack");
    if(!external)require(std::all_of(high.begin(),high.begin()+11520,[](float s){return s==0;}),"Pre-echo");
    Session s;s.name="Clean boundaries";s.reference=54;
    auto mid=freeze(centeredVoice);
    for(auto& t:s.takes)t={original,mid,p};
    s.settings={54,5,0,137,false,true,24};
    auto mapped=assemble(s);auto& d=mapped.a;
    double peakStep=0;
    for(int i=0;i<5;++i){
        int at=d.markers[i].start;
        for(int frame=at-144;frame<=at+144;++frame){
            peakStep=std::max(peakStep,std::abs(double((*d.audio)[frame])));
            peakStep=std::max(peakStep,std::abs(double((*d.audio)[frame]-(*d.audio)[frame-1])));
        }
        // Verify the exact beginning of the note against the raw recording;
        // the first 2 ms of the retained safety lead are ramped on purpose.
        const int beg=d.markers[i].base+Lead;
        auto seq=std::span<const float>(*d.audio).subspan(beg,d.end(i)-beg);
        if(!external)require(std::all_of(seq.begin(),seq.begin()+Rate/100,
            [](float sample){return sample==0;}),"Pre-echo within generated silence");
    }
    require(peakStep==0,"Nonzero cue margin");
    std::cout<<"No changed onset samples before core, 5/5 generated boundaries, max |PCM| and jump near cues: "<<peakStep<<"\n";
    if(argc>1){
        std::ofstream out(argv[1],std::ios::binary);
        for(const auto* part:{&raw,&centeredVoice,&high}){
            int end=std::min(int(part->size()),int(1.22*Rate)+int(part->size())-Length);
            out.write(reinterpret_cast<const char*>(part->data()),end*4);
        }
        require(out.good(),"Cannot write listening sample");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
