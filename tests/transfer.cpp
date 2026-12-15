// SPDX-License-Identifier: AGPL-3.0-only
#include "../plugin/transfer.hpp"
#include "host.hpp"
#include <cstring>
#include <iostream>

using namespace nr;
using namespace nr::ui;
namespace {
using nrt::Host;
template<typename F> void reject(F attempt) {
    try{attempt();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Negative case was accepted");
}
}
int main()try{
    Session s;
    s.name="Not in the host";
    s.a={freeze({0.f,.1f,.2f,.4f,.3f,.6f}),{{1,1,60,2,false,"Ahh"},{3,3,60,1,true,"Oo"}}};
    s.b={freeze({.2f,.1f,.6f,.2f,.7f}),{{0,0,36,-1,true,"Shout"},{2,2,37,-1,true,"Da"}}};
    s.takes[0].raw=freeze(Audio(Length,.73f)); // must not cross the bridge
    auto a=Playback::encode(s,false),b=Playback::encode(s,true);
    require(a.bytes.size()==72 && b.bytes.size()==68,"Unexpected data leaked to bank");
    require(a.decode().a.markers.at(1).key==60&&!a.decode().takes[0].raw,"Unbaked data invented");
    require(Playback::encode(a.decode(),false).bytes==a.bytes,"A edit changed bank");
    require(Playback::encode(b.decode(),true).bytes==b.bytes,"B edit changed bank");
    Host host,other;
    other.state.instance=72;
    Transfer transfer(&host.service),sibling(&other.service),legacy(nullptr);
    require(!legacy.available()&&!legacy.apply(a)&&legacy.choose()==-1,"Legacy host unsafe");
    require(transfer.apply(a)&&sibling.apply(b)&&host.image==a.bytes&&other.image==b.bytes,"Instance isolation");
    require(transfer.read().decode().a.audio&&sibling.read().decode().b.audio,"Host bank import");
    ++host.state.revision;
    require(!transfer.apply(b)&&host.writes==1 && transfer.choose()==-1 && !host.picks,"Stale apply/choose");
    reject([&]{transfer.read();});require(host.reads==1,"Stale read forwarded");
    require(transfer.refresh()&&transfer.apply(b)&&host.image==b.bytes,"Explicit refresh");
    host.reject=true;
    require(!transfer.apply(a)&&host.image==b.bytes,"Rejected write");
    host.state.status=AY_BANK_MISSING;host.state.bytes=0;++host.state.revision;
    require(transfer.refresh()&&transfer.missing()&&!transfer.apply(a),"Missing overwritten");
    require(transfer.choose()==0 && transfer.missing(),"Cancelled relink");
    host.reject=false;
    require(transfer.choose()==1 && transfer.ready()&&transfer.read().bytes==b.bytes,"Relink");
    host.changeOnRead=true;
    reject([&]{transfer.read();});
    host.changeOnRead=false;
    require(transfer.refresh(),"Header");++host.state.instance;
    require(!transfer.refresh()&&!transfer.apply(b),"Owner was replaced");
    Host bad;bad.state.reserved=1;
    reject([&]{Transfer t(&bad.service);});
    bad.state.reserved=0;bad.state.status=AY_BANK_READY;bad.state.sha256[0]=1;
    for(uint64_t n:{0ull,32ull,53ull,4294967296ull}){
        bad.state.bytes=n;reject([&]{Transfer t(&bad.service);});
    }
    bad.service.read=nullptr;
    reject([&]{Transfer t(&bad.service);});
    for(int i:{0,4,8,12,16,20,24,28,32,36,40,44,55}){
        auto broken=a;broken.bytes[i]=char(0xff);
        reject([&]{broken.decode();});
        if(i==55)continue; // a valid PCM edit if the authorised digest changes
        broken.digest=QCryptographicHash::hash(broken.bytes,QCryptographicHash::Sha256);
        reject([&]{broken.decode();});
    }
    std::cout<<"A/B exact; private takes withheld; stale/missing/corrupt, isolation, relink and fallback OK\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
