// SPDX-License-Identifier: AGPL-3.0-only
#include "scale.hpp"
#include "fixture.hpp"
#include <algorithm>
#include <iostream>

using namespace nr;
int main()try{
    Config c;c.first=24;c.count=73;
    for(c.seed=0;c.seed<10000;c.seed++){
        auto notes=plan(c);
        require(notes==plan(c)&&notes.size()==73,"Reproducibility");
        std::array<int,5> counts{};
        int previous=-1;
        for(int i=0;i<73;++i){
            auto n=notes[i];
            require(n.key==24+i&&n.vowel>=0&&n.vowel<5&&n.vowel!=previous,"Broken chromatic");
            ++counts[n.vowel];previous=n.vowel;
            require(*std::max_element(counts.begin(),counts.end())-*std::min_element(counts.begin(),counts.end())<=1,
                "Unbalanced prefix");
        }
    }
    c.randomize=false;auto fixed=plan(c);
    for(int i=0;i<c.count;++i)require(fixed[i].vowel==i%5,"Ordered vowels");
    c.count=74;bool threw=false;try{(void)plan(c);}catch(...){threw=true;}
    require(threw,"Outside available range");
    Session s;s.name="Seed";
    for(int i=0;i<5;++i)s.replace(i,freeze(testvoice::vowel(i,147.+i*8.,12,1.05)));
    s=centered(s);
    s.settings.first=48;s.settings.count=12;s.settings.seed=17;
    auto sequence=plan(s.settings);
    std::cout<<"10000 seeds, 730000 positions, all chromatic, balanced and repeat-free\n";
    for(const auto& n:sequence)std::cout<<pitchName(n.key).toStdString()<<':'<<Vowels[n.vowel]<<' ';
    std::cout<<'\n';
    for(int i:{0,5,11}){
        auto x=audition(s,i);
        auto p=estimate(x);
        require(p.pitch.valid()&&std::abs(cents(p.pitch.hz,midiHz(48+i)))<5,"Wrong rendered target");
        require(x==audition(s,i),"Render not reproducible");
        std::cout<<"Preview #"<<i+1<<" at "<<p.pitch.hz<<" Hz repeated exactly\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
