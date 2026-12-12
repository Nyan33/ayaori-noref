// SPDX-License-Identifier: AGPL-3.0-only
#include "scale.hpp"
#include "fixture.hpp"
#include <iostream>

using namespace nr;
int main()try{
    Session s;s.name="Track";
    for(int i=0;i<5;++i)s.replace(i,freeze(testvoice::vowel(i,147.+i*8.,12,1.05)));
    s.b={freeze(Audio(3900,.5f)),{{0,0,36,-1,true,"Ba"}}};
    s=centered(s);auto original=s;
    s.settings={48,12,17,137,true,true,24};
    auto mapped=assemble(s);auto planned=plan(s.settings);
    require(mapped.b.audio==s.b.audio&&s.b.markers==mapped.b.markers&&
            mapped.a.markers.size()==12,"Deck maps");
    const auto& d=mapped.a;
    int offset=0;
    for(int i=0;i<12;++i){
        auto m=d.markers[i];auto& n=planned[i];
        require(m.base==offset+Lead&&m.start==m.base+24&&!m.manual,"Wrong known onset");
        require(m.key==n.key&&m.vowel==n.vowel,"Wrong note map");
        auto same=audition(s,i);
        require(std::equal(same.begin(),same.end(),d.audio->begin()+m.base+Lead),"Preview differs from deck");
        require(same[0]==0&&same.back()==0,"No fade");
        for(int shift=-144;shift<=144;++shift)require((*d.audio)[m.base+shift]==0,"Unsafe nudge");
        auto cut=std::span<const float>(*d.audio).subspan(m.start,d.end(i)-m.start);
        require(cut.front()==0&&cut.back()==0,"Edge click");
        auto info=estimate(cut);double diff=cents(info.pitch.hz,midiHz(n.key));
        std::cout<<m.name.toStdString()<<" frame "<<m.start<<": "<<diff<<" cents\n";
        require(info.pitch.valid()&&std::abs(diff)<5,"Missed cue target");
        offset+=Lead*2+int(same.size())+Trail;
    }
    require(offset==length(d.audio),"Map drift");
    for(int i=0;i<5;++i)require(original.takes[i].raw==mapped.takes[i].raw,"Source altered");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
