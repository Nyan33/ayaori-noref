// SPDX-License-Identifier: AGPL-3.0-only
#include "transfer.hpp"
#include "bank.hpp"
#include "aycheck_editor_bank_v1.h"
#include "export.hpp"
#include <QCryptographicHash>
#include <cstring>

namespace nr::ui {
namespace {
constexpr uint64_t smallest = 24 + 12 + 4; // One region and one PCM frame.
constexpr uint64_t largest = 24 + 12ull*MaxRegions + 4ull*MaxB;
static_assert(largest <= AY_MAX_MEDIA_V2);
bool validSize(uint64_t bytes) { return bytes >= smallest && bytes <= largest && bytes%4==0; }
QByteArray sha(const AyBankHeaderV1& h) {
    return QByteArray(reinterpret_cast<const char*>(h.sha256),32);
}
bool validHeader(const AyBankHeaderV1& h) {
    if(!ay_valid_bank_header_v1(&h))return false;
    if(h.status==AY_BANK_EMPTY)return true;
    if(h.status==AY_BANK_READY && !validSize(h.bytes))return false;
    return std::any_of(std::begin(h.sha256),std::end(h.sha256),[](auto byte){return byte!=0;});
}
}
Playback Playback::encode(const Session& s,bool natural) {
    validate(s);
    auto bytes=voiceBank(natural?s.b:s.a,natural);
    require(validSize(bytes.size()),"Cannot apply this bank size");
    return {bytes,QCryptographicHash::hash(bytes,QCryptographicHash::Sha256)};
}
Session Playback::decode() const {
    require(validSize(bytes.size()) && digest.size()==32,"Invalid NoRef bank size");
    AyMediaV2 media{sizeof(media),0,uint64_t(bytes.size()),reinterpret_cast<const uint8_t*>(bytes.constData()),{}};
    std::memcpy(media.sha256,digest.constData(),32);
    nrb::Bank bank;
    require(bank.open(&media),"Invalid or altered NoRef bank");
    const auto frames=ay_get32_v2(media.data+20);
    require(frames<=unsigned(bank.natural?MaxB:MaxA),"This bank exceeds the editing limit");
    Session s;
    s.name=bank.natural?"Deck B bank":"Deck A bank";
    s.settings.offset=0;
    auto& deck=bank.natural?s.b:s.a;
    Audio pcm(frames);
    for(unsigned i=0;i<frames;++i)pcm[i]=nrb::decode(bank.pcm+i*4);
    deck.audio=freeze(std::move(pcm));
    for(unsigned i=0;i<bank.count;++i){
        auto row=bank.table+i*12;
        int start=int(ay_get32_v2(row));
        int note=bank.natural?int(36+i%64):int(ay_get32_v2(row+8));
        // NRB1 has no take IDs, labels, generation seed or pre-nudge offsets.
        // Lock each imported cue as a manual edit instead of inventing metadata.
        QString name=bank.natural?QString("Cut %1").arg(i+1):pitchName(note)+QString("   /   %1").arg(i+1);
        deck.markers.push_back({start,start,note,-1,true,std::move(name)});
    }
    validate(s);
    return s;
}

Transfer::Transfer(const AyEditorBankV1* service) {
    if(!service)return;
    require(ay_valid_bank_service_v1(service),"Unsupported bank service");
    host=*service;
    require(refresh(),"The NoRef bank service is not ready");
}
bool Transfer::fetch(AyBankHeaderV1& h) const {
    return available() && host.header(host.context,&h)==1 && validHeader(h) &&
        (!expected.instance || h.instance==expected.instance);
}
bool Transfer::current() const {
    AyBankHeaderV1 h{};
    return valid && fetch(h) && ay_bank_matches_v1(&h,&expected);
}
bool Transfer::refresh() {
    AyBankHeaderV1 h{};
    valid=fetch(h);
    if(valid)expected=h;
    return valid;
}
QString Transfer::label() const {
    if(!available())return "Export .nrb   /   Apply needs Studio with SDK 2.2";
    if(!valid)return "Bank unavailable";
    if(missing())return "Missing " + QString::fromLatin1(sha(expected).toHex().left(8));
    if(!ready())return "No bank";
    return "NRB   /   " + QString::fromLatin1(sha(expected).toHex().left(8));
}
int Transfer::choose() {
    if(!current())return -1;
    const auto before=expected;
    int result=host.choose(host.context,&before,missing()?1:0);
    if(result!=1)return result==0?0:-1;
    if(!refresh() || !ready() || (before.status==AY_BANK_MISSING && sha(before)!=sha(expected))){
        valid=false;return -1;
    }
    return 1;
}
Playback Transfer::read() const {
    require(ready() && current(),"Bank changed. Refresh before editing.");
    auto before=expected;
    QByteArray bytes(qsizetype(before.bytes),Qt::Uninitialized);
    require(host.read(host.context,&before,reinterpret_cast<uint8_t*>(bytes.data()),before.bytes)==1 &&
        current(),"Bank unavailable or changed. Refresh and retry.");
    return {std::move(bytes),sha(before)};
}
bool Transfer::apply(const Playback& bank) {
    if(!editable() || !current() || !validSize(bank.bytes.size()) || bank.digest.size()!=32)return false;
    const auto before=expected;
    if(host.apply(host.context,&before,reinterpret_cast<const uint8_t*>(bank.bytes.constData()),
                  uint64_t(bank.bytes.size()))!=1)return false;
    if(!refresh() || !ready() || expected.bytes!=uint64_t(bank.bytes.size()) || sha(expected)!=bank.digest){
        valid=false;return false;
    }
    return true;
}
} // namespace nr::ui
