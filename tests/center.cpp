// SPDX-License-Identifier: AGPL-3.0-only
#include "voice.hpp"
#include "fixture.hpp"
#include <iostream>

using namespace nr;
int main()try{
    Session s;s.name="Center";
    const double f[5]={149.3,168.,181.,195.7,218.5};
    for(int i=0;i<5;++i)s.replace(i,freeze(testvoice::vowel(i,f[i],12,1.64)));
    auto z=centered(s);
    require(z.reference==54&&z.ready(),"Median target F#3");
    for(int i=0;i<5;++i){
        const auto& t=z.takes[i];
        require(t.raw==s.takes[i].raw&&!s.takes[i].centered,"Raw changed");
        require(length(t.centered)==Length,"Changed duration");
        require(std::equal(t.raw->begin(),t.raw->begin()+t.pitch.first,t.centered->begin()),"Changed attack");
        require(std::equal(t.raw->begin()+t.pitch.last,t.raw->end(),t.centered->begin()+t.pitch.last),"Changed release");
        auto measured=estimate(*t.centered);
        const double err=cents(measured.pitch.hz,midiHz(z.reference));
        std::cout<<Vowels[i]<<": "<<t.pitch.hz<<" -> "<<measured.pitch.hz<<" Hz, "<<err<<" cents\n";
        require(measured.pitch.valid()&&std::abs(err)<5,"Missed central pitch");
    }
    z.replace(2,freeze(Audio(Length)));
    bool rejected=false;
    try{(void)centered(z);}catch(const std::runtime_error&){rejected=true;}
    require(rejected&&!z.ready(),"Silent replacement not rejected");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
