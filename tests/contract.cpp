// SPDX-License-Identifier: AGPL-3.0-only
// Optional external test with the real ABI 2 reference host. Run only on
// an independently verified local build. Unlike test_player, this loads
// the packaged module selected explicitly on the command line.
#include "media.hpp"
#include "aystate_v2.h"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <stdexcept>
using namespace ayaori::sdk;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
int main(int argc,char** argv)try{
    check(argc==6,"usage: check NoRef.ayplug expected_sha256 project A.nrb B.nrb");
    Module module({argv[1],argv[2]});
    check(std::string(module.api().id)=="org.ayaori.noref","Unexpected module");
    MediaStore store(argv[3]);
    for(unsigned which=0;which<2;++which){
        Instance player(module,48000);
        auto bank=store.import_file(argv[4+which]).get();
        check(player.bind(bank)&&player.set(7102,1),"Binding or configuration failed");
        const auto& view=bank->view();
        auto p=view.data;
        unsigned n=ay_get32_v2(p+16);
        check(ay_get32_v2(p+12)==which&&n==(which?2:8),"Unexpected test bank");
        auto pcm=p+24+12*n;
        std::array<float,512> signal{};
        uint64_t cursor=0;
        for(unsigned i=0;i<n;++i){
            auto desc=p+24+12*i;
            unsigned begin=ay_get32_v2(desc),end=ay_get32_v2(desc+4);
            unsigned key=which?36+i:ay_get32_v2(desc+8);
            AyEvent hit{0,AY_ON,0,i+1,0,float(key),1.f,0};
            for(unsigned pos=begin;pos<end;){
                unsigned count=std::min(193u,end-pos);
                AyBlockV2 b{sizeof(b),count,cursor,nullptr,signal.data(),pos==begin?&hit:nullptr,pos==begin?1u:0u,0};
                check(player.process(b)==AY_OK,"Process error");
                for(unsigned j=0;j<count;j++){
                    float expected=std::bit_cast<float>(ay_get32_v2(pcm+4*(pos+j)))*.62f;
                    check(signal[2*j]==expected&&signal[2*j+1]==expected,"Stereo PCM does not match editor");
                }
                pos+=count;cursor+=count;
            }
        }
        check(cursor==ay_get32_v2(p+20)-ay_get32_v2(p+24),"Coverage");
        std::cout<<"Packaged "<<(which?"B":"A")<<": "<<n<<" notes, "<<cursor<<" stereo frames, no mismatches\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
