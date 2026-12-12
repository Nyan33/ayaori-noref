// SPDX-License-Identifier: AGPL-3.0-only
// Generate a short original test bank for the Ayaori SDK's set of MIDI notes.
#include "scale.hpp"
#include "fixture.hpp"
#include "export.hpp"
#include <iostream>
using namespace nr;
int main(int argc,char** argv)try{
    require(argc==2,"Usage: nr_demo <output.nrb>");
    Session s;s.name="Original oscillators";
    for(int i=0;i<5;++i)s.replace(i,freeze(testvoice::vowel(i,145.+i*8.,8,.77,false,false)));
    s.settings={43,35,8017,125,true,false,24};s=assemble(centered(s));
    exportDeck(s,false,FileFormat::Bank,QString::fromLocal8Bit(argv[1]));
    std::cout<<s.a.markers.size()<<" notes, "<<length(s.a.audio)<<" frames\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
