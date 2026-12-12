// SPDX-License-Identifier: AGPL-3.0-only
// Produce mono float files for an independent spectral audit. No hardware.
#include "voice.hpp"
#include "fixture.hpp"
#include <iostream>
#include <fstream>
#include <filesystem>

using namespace nr;
namespace fs=std::filesystem;
int main(int argc,char** argv)try{
    require(argc==2||argc==3,"nr_reference <output directory> [5 s mono float input]");
    fs::path dir=argv[1];
    fs::create_directories(dir);
    auto raw=testvoice::vowel(0,164.81,10.,1.02);
    if(argc==3){
        std::ifstream input(argv[2],std::ios::binary);
        require(input.read(reinterpret_cast<char*>(raw.data()),Length*4).good()&&input.peek()==EOF,
            "Expected 240000 float frames");
    }
    auto voice=Voice(freeze(raw));
    auto p=voice.pitch();
    std::cout<<p.hz<<" Hz, "<<p.confidence<<" confidence, frames "<<p.first<<".."<<p.last<<"\n";
    auto write=[&](auto& x,const std::string& name){
        std::ofstream out(dir/(name+".f32"),std::ios::binary);
        require(out.write(reinterpret_cast<const char*>(x.data()),x.size()*sizeof(float)).good(),"Write failed");
    };
    write(raw,"raw");
    for(auto key:{48,54,60})for(auto ratio:{100,150}){
        auto y=voice.render(key,ratio);
        write(y,std::to_string(key)+"_"+std::to_string(ratio));
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
