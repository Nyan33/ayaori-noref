// SPDX-License-Identifier: AGPL-3.0-only
#include "aystate_v2.h"
#ifdef NOREF_TEST_AYPRESET
#include "aypreset.hpp"
#endif
#include "../plugin/digest.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include <vector>

static bool guard=false;
static uint64_t heapOps=0;
#ifndef NR_SAN
void* operator new(size_t n){
    if(guard)++heapOps;
    if(auto p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
void* operator new(size_t n,const std::nothrow_t&)noexcept{
    if(guard)++heapOps;
    return std::malloc(n?n:1);
}
void operator delete(void* p)noexcept{if(guard)++heapOps;std::free(p);}
void operator delete(void* p,size_t)noexcept{::operator delete(p);}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete[](void* p,size_t)noexcept{::operator delete(p);}
#endif

namespace {
void require(bool test,const char* why){if(!test)throw std::runtime_error(why);}
const auto* api=ayaori_plugin_v2(2);
struct Instance {
    void* p;
    explicit Instance(unsigned rate):p(api->create(rate)){require(p!=nullptr,"create");}
    ~Instance(){api->destroy(p);}
    std::vector<uint8_t> save(){
        auto size=api->save(p,nullptr,0);
        std::vector<uint8_t> out(size);
        require(size<131072&&size&&api->save(p,out.data(),size)==size,"save");
        require(!api->save(p,out.data(),size-1),"undersize write");
        return out;
    }
    void reset(){guard=true;api->reset(p);guard=false;}
};
struct Bank {
    std::vector<uint8_t> bytes;
    AyMediaV2 desc{};
    void refresh(){
        desc={sizeof(desc),0,bytes.size(),bytes.data(),{}};
        auto key=nrb::digest(bytes.data(),bytes.size());
        std::copy(key.begin(),key.end(),desc.sha256);
    }
    explicit Bank(bool natural=false){
        unsigned n=natural?65:2,length=n*480;
        bytes.resize(24+n*12+length*4);
        std::memcpy(bytes.data(),"NRB1",4);
        auto put=[&](unsigned at,uint32_t v){ay_put32_v2(bytes.data()+at,v);};
        put(4,1);put(8,48000);put(12,natural?1:0);put(16,n);put(20,length);
        for(unsigned i=0;i<n;++i){
            put(24+12*i,480*i);put(28+12*i,480*(i+1));put(32+12*i,natural?255:i+60);
            for(unsigned j=0;j<480;++j){
                float x=(i==0?.25f:i==1?-.125f:.5f);
                put(24+n*12+4*(480*i+j),std::bit_cast<uint32_t>(x));
            }
        }
        refresh();
    }
};
using Events=std::initializer_list<AyEvent>;
std::array<float,512> render(Instance& s,unsigned frames,Events events={},int wanted=AY_OK){
    std::array<float,512> out;out.fill(42);
    AyBlockV2 b{sizeof(b),frames,0,nullptr,out.data(),events.begin(),uint32_t(events.size()),0};
    guard=true;int result=api->process(s.p,&b);guard=false;
    require(result==wanted,"Unexpected process code");
    for(unsigned i=0;i<frames;++i){
        require(out[2*i]==out[2*i+1]&&std::abs(out[2*i])<=1,"stereo");
        if(wanted!=0)require(out[2*i]==0,"Invalid block should be silent");
    }
    if(frames<256)require(out[2*frames]==42,"overrun");
    return out;
}
AyEvent on(unsigned frame=0,unsigned id=5,float key=60){return {frame,AY_ON,0,id,0,key,1,0};}
AyEvent parameter(unsigned id,float value,unsigned frame=0){return {frame,AY_PARAMETER,AY_GLOBAL,id,0,value,0,0};}
}
int main()try{
    require(api&&api->abi==2&&!ayaori_plugin_v2(1)&&!api->create(0),"ABI");
    Bank a,b(true);Instance s(48000);
    auto empty=render(s,32,{on()});require(empty[0]==0,"unbound not silent");
    require(api->bind(s.p,&a.desc)==AY_OK,"Bind A");
    require(api->set(s.p,7101,1)==AY_OK&&api->set(s.p,7103,.5f)==AY_OK,"Gain");
    auto ok=s.save();auto broken=ok;broken[9]^=1;
#ifdef NOREF_TEST_AYPRESET
    // SDK envelopes carry a digest, not a path, audio, or editable takes.
    namespace preset=ayaori::preset;
    const preset::Media media{"nrb",ay::digest(a.bytes)};
    const auto file=preset::encode(api->id,ok,media);
    require(file.size()<a.bytes.size()&&preset::required_media(file,api->id)==media,"Bank pin");
    auto patch=preset::decode(file,api->id,media);
    Instance reopened(48000);
    require(api->load(reopened.p,patch.state.data(),patch.state.size())==AY_INVALID,"Unbound recall");
    require(api->bind(reopened.p,&a.desc)==AY_OK&&
            api->load(reopened.p,patch.state.data(),patch.state.size())==AY_OK&&
            reopened.save()==ok&&render(reopened,8,{on()})[0]==.25f,"Preset round-trip");
    auto rejected=[](const auto& data,const char* id,const preset::Media& bound) {
        try{preset::decode(data,id,bound);}
        catch(const std::invalid_argument&){return true;}
        return false;
    };
    auto damaged=file;damaged.back()^=1;
    require(rejected(file,api->id,{})&&rejected(file,api->id,{"nrb",ay::digest(b.bytes)})&&
            rejected(file,"org.ayaori.kinu",media)&&rejected(damaged,api->id,media)&&
            s.save()==ok,"Wrong preset must not be staged or committed");
    std::cout<<"SDK .aypreset: matched NRB recall, missing/wrong bank, ID and digest guards.\n";
#endif
    require(api->load(s.p,broken.data(),broken.size())==AY_INVALID&&s.save()==ok,"Bank mismatch");
    broken=ok;ay_put32_v2(broken.data()+56,0x7fc00000);
    require(api->load(s.p,broken.data(),broken.size())==AY_INVALID&&s.save()==ok,"Nonfinite level");
    auto wrong=b.desc;wrong.sha256[16]^=1;
    require(api->bind(s.p,&wrong)==AY_INVALID&&s.save()==ok,"Wrong digest");
    wrong=b.desc;wrong.bytes-=4;require(api->bind(s.p,&wrong)==AY_INVALID&&s.save()==ok,"Wrong media length");
    Bank bad;ay_put32_v2(bad.bytes.data()+24,481);bad.refresh();
    require(api->bind(s.p,&bad.desc)==AY_INVALID&&s.save()==ok,"Reversed cue");
    auto x=render(s,64,{on(11),on(14,6,61),{18,AY_OFF,0,5,0,0,0,0},parameter(7101,.5f,55)});
    require(x[20]==0&&x[22]==.25f&&x[28]==.125f&&x[100]==-.125f&&x[110]==-.0625f,"timing / independent gate");
    auto after=s.save();
    render(s,23,{parameter(7101,.75f),on(23)},AY_INVALID);
    render(s,32,{on(8),on(7)},AY_INVALID);
    render(s,2,{{0,AY_GLIDE,0,5,6,63,0,0}},AY_INVALID);
    require(s.save()==after,"Invalid events partially committed");
    auto panic=render(s,16,{{4,AY_PANIC,AY_GLOBAL,0,0,0,0,0}});
    require(panic[0]==-.0625f&&panic[8]==0,"Panic");
    require(api->bind(s.p,&b.desc)==AY_OK,"Bind B");
    require(api->load(s.p,ok.data(),ok.size())==AY_INVALID,"Cross-bank restore");
    x=render(s,64,{parameter(7101,1),parameter(7102,1),on(0,3,36),{1,AY_OFF,0,3,0,0,0,0}});
    require(x[124]==.25f,"one-shot release");
    s.reset();x=render(s,32,{parameter(7104,2),on(0,3,36)});
    require(x[2]==.5f,"B page");
    require(api->bind(s.p,nullptr)==AY_OK&&render(s,3,{on()})[0]==0,"detach");
    for(unsigned rate:{8000,44100,48000,96000,192000}){
        Instance q(rate);
        require(api->bind(q.p,&a.desc)==AY_OK&&api->set(q.p,7101,1)==AY_OK,"different rate");
        int expected=rate/100,frames=0;
        for(int i=0;i<10;++i){
            auto audio=i?render(q,256):render(q,256,{on()});
            for(int j=0;j<256;j++){
                if(i*256+j<expected)require(audio[2*j]>.01f,"Gap or adjacent voice bleed");
                else require(audio[2*j]==0,"extended into next region");
                frames+=audio[2*j]!=0;
            }
        }
        require(frames==expected,"Duration");
        std::cout<<rate<<" Hz: 10-ms cut -> "<<frames<<" frames\n";
    }
    require(!heapOps,"heap operation on render/reset");
    std::cout<<"Two voices, exact sample offsets, release, one-shot, page, automation, bad state and media rejected. No RT heap churn observed.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
