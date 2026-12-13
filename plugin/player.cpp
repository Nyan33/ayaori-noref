// SPDX-License-Identifier: AGPL-3.0-only
#include "aystate_v2.h"
#include "digest.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <new>
#include <numbers>

namespace {
constexpr unsigned nParams=4, maxCuts=8192, phases=256, taps=32;
constexpr uint32_t projectRate=48000;
constexpr uint32_t stateVersion=1,stateSize=8+32+12+8*nParams;
constexpr uint32_t stateTag=0x3153524e;
constexpr AyParam params[nParams]{
    {7101,0,AY_AUTOMATE,0,1,.62f,"Output","NoRef",nullptr},
    {7102,0,AY_AUTOMATE|AY_DISCRETE,0,1,0,"Trigger","NoRef","Gate|One-shot"},
    {7103,0,AY_AUTOMATE,.5f,150,8,"Release (ms)","NoRef",nullptr},
    {7104,0,AY_AUTOMATE|AY_DISCRETE,1,128,1,"Deck B page","NoRef",nullptr}
};
float decode(const uint8_t* p)noexcept{return std::bit_cast<float>(ay_get32_v2(p));}

struct Bank {
    nrb::Digest key{};
    const uint8_t *table=nullptr,*pcm=nullptr;
    unsigned count=0;
    bool natural=false;
    std::array<short,128> head{};
    std::array<short,maxCuts> next{};
    bool open(const AyMediaV2* media)noexcept{
        if(media->size!=sizeof(AyMediaV2)||media->reserved||!media->data||
           media->bytes<24||media->bytes>AY_MAX_MEDIA_V2)return false;
        auto p=media->data;
        if(std::memcmp(p,"NRB1",4)||ay_get32_v2(p+4)!=1||ay_get32_v2(p+8)!=projectRate)return false;
        unsigned which=ay_get32_v2(p+12),rows=ay_get32_v2(p+16),frames=ay_get32_v2(p+20);
        if(which>1||!rows||rows>maxCuts||!frames||frames>uint32_t(1800*projectRate)||
           media->bytes!=24ull+12ull*rows+4ull*frames)return false;
        key=nrb::digest(p,media->bytes);
        if(!std::equal(key.begin(),key.end(),media->sha256))return false;
        count=rows;natural=which==1;table=p+24;pcm=table+rows*12;
        head.fill(-1);next.fill(-1);
        uint32_t end=frames;
        for(int i=int(rows)-1;i>=0;--i){
            auto row=table+12*i;
            uint32_t start=ay_get32_v2(row),stop=ay_get32_v2(row+4),key=ay_get32_v2(row+8);
            if(stop!=end||start>=stop||(natural?key!=255:key>=128))return false;
            end=start;
            if(!natural){
                next[i]=head[key];head[key]=short(i);
            }
        }
        for(unsigned i=0;i<frames;i++){
            float s=decode(pcm+4*i);
            if(!std::isfinite(s)||std::abs(s)>8)return false;
        }
        return true;
    }
};
struct Active {
    uint32_t id=0,lane=0,begin=0,end=0,release=0;
    uint64_t position=0,order=0;
    float velocity=0,fade=1,fadeStep=0;
    bool latch=false;
};
struct Player {
    Bank bank;
    std::array<short,128> index{};
    std::array<Active,32> voices{};
    uint64_t nextOrder=0;
    float values[nParams]={.62f,0,8,1};
    const uint32_t rate;
    std::array<std::array<float,taps>,phases> table{};
    explicit Player(uint32_t r)noexcept:rate(r){
        // Offline phase bank for sample-rate conversion only. For matching
        // clocks the player reads the exact float at the current frame.
        if(r==projectRate)return;
        constexpr double pi=std::numbers::pi_v<double>;
        const double cutoff=.94*std::min(1.,double(rate)/projectRate);
        for(unsigned k=0;k<phases;k++){
            double sum=0;
            for(unsigned j=0;j<taps;j++){
                double x=int(j)-int(taps/2)+1-k/double(phases);
                double window=.42+.5*std::cos(2*pi*x/taps)+.08*std::cos(4*pi*x/taps);
                double value=window*(x==0?cutoff:std::sin(pi*x*cutoff)/(pi*x));
                table[k][j]=float(value);sum+=value;
            }
            for(auto& weight:table[k])weight=float(weight/sum);
        }
    }
    void reset()noexcept{voices.fill({});index=bank.head;nextOrder=0;}
    void trigger(const AyEvent& e)noexcept{
        if(!bank.pcm)return;
        int pitch=int(e.value+.5f),chosen=-1;
        if(bank.natural){
            if(pitch<36||pitch>=100)return;
            chosen=(int(values[3])-1)*64+pitch-36;
            if(chosen>=int(bank.count))return;
        }else{
            chosen=index[pitch];
            if(chosen<0)return;
            index[pitch]=bank.next[chosen]<0?bank.head[pitch]:bank.next[chosen];
        }
        auto cue=bank.table+12*chosen;
        Active *slot=nullptr,*oldest=&voices[0];
        for(auto& v:voices){
            if(v.id==e.id&&v.lane==e.lane){slot=&v;break;}
            if(!v.id&&!slot)slot=&v;
            if(v.order<oldest->order)oldest=&v;
        }
        if(!slot)slot=oldest;
        *slot={};slot->id=e.id;slot->lane=e.lane;slot->velocity=e.velocity;slot->order=++nextOrder;
        slot->begin=ay_get32_v2(cue);slot->end=ay_get32_v2(cue+4);slot->latch=values[1]!=0;
    }
    void event(const AyEvent& e)noexcept{
        switch(e.kind){
        case AY_ON:trigger(e);break;
        case AY_OFF:
            for(auto& voice:voices)if(voice.id==e.id&&voice.lane==e.lane&&!voice.latch&&!voice.release){
                voice.release=std::max(1u,uint32_t(values[2]*rate*.001f+.5f));
                voice.fadeStep=1.f/voice.release;
            }
            break;
        case AY_PARAMETER:values[ay_index_v2(params,nParams,e.id)]=e.value;break;
        case AY_PANIC:reset();break;
        default:break;
        }
    }
    float render()noexcept{
        float sum=0;
        for(auto& v:voices){
            if(!v.id)continue;
            uint32_t pos=v.begin+uint32_t(v.position/rate);
            if(pos>=v.end){v.id=0;continue;}
            float sample=0;
            if(rate==projectRate)sample=decode(bank.pcm+4*pos);
            else{
                auto row=unsigned(v.position%rate*phases/rate);
                for(unsigned j=0;j<taps;++j){
                    int tap=int(pos)+int(j)-int(taps/2)+1;
                    // Zero-extension prevents any bleed across adjacent cuts.
                    if(tap>=int(v.begin)&&tap<int(v.end))
                        sample+=table[row][j]*decode(bank.pcm+4*tap);
                }
            }
            sum+=sample*v.velocity*v.fade;
            v.position+=projectRate;
            if(v.release){v.fade=std::max(0.f,v.fade-v.fadeStep);if(!--v.release)v.id=0;}
        }
        return std::clamp(sum*values[0],-1.f,1.f);
    }
};
void* create(uint32_t rate)noexcept{
    return rate>=8000&&rate<=192000?new(std::nothrow) Player(rate):nullptr;
}
void destroy(void* p)noexcept{delete static_cast<Player*>(p);}
void reset(void* p)noexcept{if(p)static_cast<Player*>(p)->reset();}
int32_t bindMedia(void* p,const AyMediaV2* media)noexcept{
    if(!p)return AY_INVALID;
    Bank newBank;
    if(media&&!newBank.open(media))return AY_INVALID;
    auto& player=*static_cast<Player*>(p);
    player.bank=newBank;player.reset();return AY_OK;
}
int32_t get(const void* p,uint32_t id,float* out)noexcept{
    unsigned i=ay_index_v2(params,nParams,id);
    if(!p||!out||i>=nParams)return AY_INVALID;
    *out=static_cast<const Player*>(p)->values[i];return AY_OK;
}
int32_t set(void* p,uint32_t id,float value)noexcept{
    unsigned i=ay_index_v2(params,nParams,id);
    if(!p||i>=nParams||!ay_value_v2(params+i,value))return AY_INVALID;
    static_cast<Player*>(p)->values[i]=value;return AY_OK;
}
uint32_t save(const void* p,uint8_t* data,uint32_t capacity)noexcept{
    if(!p)return 0;
    if(!data)return !capacity?stateSize:0;
    if(capacity<stateSize)return 0;
    const auto& player=*static_cast<const Player*>(p);
    ay_put32_v2(data,stateVersion);ay_put32_v2(data+4,player.bank.pcm?1:0);
    std::copy(player.bank.key.begin(),player.bank.key.end(),data+8);
    if(!ay_save_params_v2(stateTag,params,nParams,player.values,data+40,capacity-40))return 0;
    return stateSize;
}
int32_t load(void* p,const uint8_t* data,uint32_t n)noexcept{
    if(!p||!data||n!=stateSize||ay_get32_v2(data)!=stateVersion)return AY_INVALID;
    auto& player=*static_cast<Player*>(p);
    if(ay_get32_v2(data+4)!=unsigned(player.bank.pcm!=nullptr)||
       !std::equal(player.bank.key.begin(),player.bank.key.end(),data+8))return AY_INVALID;
    if(ay_load_params_v2(stateTag,params,nParams,player.values,data+40,n-40)!=AY_OK)return AY_INVALID;
    player.reset();return AY_OK;
}
int32_t process(void* p,const AyBlockV2* block)noexcept{
    if(!p||!ay_validate_block_v2(ayaori_plugin_v2(AY_ABI_V2),block))return ay_silence_v2(block,AY_INVALID);
    auto& player=*static_cast<Player*>(p);
    unsigned e=0;
    for(unsigned i=0;i<block->frames;++i){
        while(e<block->count&&block->events[e].frame==i)player.event(block->events[e++]);
        auto v=player.render();block->output[2*i]=v;block->output[2*i+1]=v;
    }
    return AY_OK;
}
}
extern "C" AY_V2_EXPORT const AyPluginV2* ayaori_plugin_v2(uint32_t abi) {
    static constexpr AyPluginV2 api{
        AY_ABI_V2,sizeof(AyPluginV2),AY_INSTRUMENT_V2,AY_MIDI_V2|AY_MEDIA_V2,0,2,nParams,0,
        "org.ayaori.noref","NoRef","Ayaori",NOREF_VERSION,params,
        create,destroy,reset,process,get,set,save,load,bindMedia
    };
    return abi==AY_ABI_V2?&api:nullptr;
}
