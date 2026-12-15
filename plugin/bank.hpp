// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "aystate_v2.h"
#include "digest.hpp"
#include <cmath>

namespace nrb {
// Shared by the processor and the editor's one-way import of a baked bank.
// A Bank is a non-owning view. Do not retain it after releasing the bytes.
inline constexpr unsigned maxCuts=8192;
inline constexpr uint32_t projectRate=48000;
inline float decode(const uint8_t* p)noexcept{return std::bit_cast<float>(ay_get32_v2(p));}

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
} // namespace nrb
