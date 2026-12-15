// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "ay_editor_bank_v1.h"
#include <QCryptographicHash>
#include <cstring>

namespace nrt {
struct Host {
    AyBankHeaderV1 state{71,1,AY_BANK_EMPTY,0,0,{}};
    QByteArray image;
    float values[4]={.62f,0,8,1};
    uint32_t gesture=0;
    int edits=0;
    AyEditorHostV1 panel{AY_EDITOR_ABI_V1,sizeof(AyEditorHostV1),this,
        [](void* ctx,uint32_t id,float* value)->int32_t{
            auto& host=*static_cast<Host*>(ctx);
            if(id<7101||id>7104)return 0;
            *value=host.values[id-7101];return 1;
        },
        [](void* ctx,uint32_t stage,uint32_t id,float value)->int32_t{
            auto& host=*static_cast<Host*>(ctx);
            if(id<7101||id>7104)return 0;
            if(stage==AY_EDIT_BEGIN){if(host.gesture)return 0;host.gesture=id;return 1;}
            if(id!=host.gesture)return 0;
            if(stage==AY_EDIT_CANCEL){host.gesture=0;return 1;}
            if(stage==AY_EDIT_SET)return host.reject?0:1;
            if(stage!=AY_EDIT_END)return 0;
            host.values[id-7101]=value;host.gesture=0;++host.edits;++host.state.revision;return 1;
        },
        [](void*,uint32_t,uint32_t,float)->int32_t{return 0;},
        [](void*,uint8_t*,uint32_t)->uint32_t{return 0;},nullptr,0,0};
    int writes=0,reads=0,picks=0,headers=0;
    bool reject=false,changeOnRead=false;
    void bind(QByteArray bytes){
        ++state.revision;
        image=std::move(bytes);
        state.status=AY_BANK_READY;state.bytes=image.size();
        auto hash=QCryptographicHash::hash(image,QCryptographicHash::Sha256);
        std::memcpy(state.sha256,hash.constData(),32);
    }
    bool match(const AyBankHeaderV1* expected) const {
        return !std::memcmp(expected,&state,sizeof(state));
    }
    AyEditorBankV1 service{AY_EDITOR_BANK_ABI_V1,sizeof(AyEditorBankV1),this,
        [](void* ctx,AyBankHeaderV1* dst)->int32_t{
            auto& host=*static_cast<Host*>(ctx);++host.headers;*dst=host.state;return 1;
        },
        [](void* ctx,const AyBankHeaderV1* h,uint8_t* out,uint64_t n)->int32_t{
            auto& host=*static_cast<Host*>(ctx);++host.reads;
            if(!host.match(h)||n!=uint64_t(host.image.size()))return 0;
            std::memcpy(out,host.image.constData(),n);
            if(host.changeOnRead)++host.state.revision;
            return 1;
        },
        [](void* ctx,const AyBankHeaderV1* h,uint32_t relink)->int32_t{
            auto& host=*static_cast<Host*>(ctx);++host.picks;
            if(!host.match(h)||bool(relink)!=(h->status==AY_BANK_MISSING))return -1;
            if(host.reject)return 0;
            host.bind(host.image);return 1;
        },
        [](void* ctx,const AyBankHeaderV1* h,const uint8_t* bytes,uint64_t n)->int32_t{
            auto& host=*static_cast<Host*>(ctx);++host.writes;
            if(!host.match(h)||host.reject)return 0;
            host.bind(QByteArray(reinterpret_cast<const char*>(bytes),qsizetype(n)));return 1;
        }};
};
} // namespace nrt
