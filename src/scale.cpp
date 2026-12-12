// SPDX-License-Identifier: AGPL-3.0-only
#include "scale.hpp"
#include <algorithm>
#include <random>
#include <cmath>
#include <numbers>

namespace nr {
Sequence plan(const Config& c){
    require(c.first>=LowKey&&c.first<=HighKey&&c.count>=1&&c.count<=HighKey+1-c.first,
        "Choose a range from C1 through C7");
    require(c.seed>=0&&c.seed<=999999,"Seed must be between 0 and 999999");
    // Specify the integer mapping too: standard shuffle/distributions can
    // vary between C++ libraries, but a preset should travel with its owner.
    std::mt19937 rng(c.seed);
    auto pick=[&](uint32_t count){
        const auto skip=uint32_t(0-count)%count;
        uint32_t v=0;
        do{v=rng();}while(v<skip);
        return v%count;
    };
    Sequence out;
    while(int(out.size())<c.count){
        std::array<int,5> bag{0,1,2,3,4};
        if(c.randomize){
            for(int i=4;i>0;--i)std::swap(bag[i],bag[pick(i+1)]);
            if(!out.empty()&&out.back().vowel==bag[0])std::swap(bag[0],bag[1+pick(4)]);
        }
        for(int v:bag){
            out.push_back({c.first+int(out.size()),v});
            if(int(out.size())==c.count)break;
        }
    }
    return out;
}
namespace {
struct Bounds {int start=0,stop=Length;};
Bounds activeSpan(const Voice& voice,const Audio& raw){
    // Trim only inactive edges. A sustained nucleus is not the attack:
    // search the original on both sides, including air and fricatives.
    constexpr int Window=Rate/200; // 5 ms
    std::array<double,Length/Window> energy{};
    double peak=0;
    for(int i=0;i<int(energy.size());++i){
        double power=0;
        for(int j=0;j<Window;++j){double x=raw[i*Window+j];power+=x*x;}
        energy[i]=std::sqrt(power/Window);peak=std::max(peak,energy[i]);
    }
    const double threshold=std::max(.0003,peak*.003);
    auto pitch=voice.pitch();
    int first=pitch.first,last=pitch.last;
    for(int i=0;i<int(energy.size());++i)if(energy[i]>=threshold){
        first=std::min(first,i*Window);last=std::max(last,(i+1)*Window);
    }
    return {std::max(0,first-Rate/100),std::min(Length,last+Rate/100)};
}
Audio slice(const Voice& voice,Bounds active,int key,const Config& cfg){
    auto note=voice.render(key,cfg.extend?cfg.stretch:100);
    int end=active.stop+(int(note.size())-Length);
    Audio clip(note.begin()+active.start,note.begin()+end);
    require(int(clip.size())>=Microfade*2,"Insufficient voice material");
    for(int i=0;i<Microfade;++i){
        auto fade=float(.5-.5*std::cos(std::numbers::pi_v<double>*i/(Microfade-1)));
        clip[i]*=fade;clip[clip.size()-1-i]*=fade;
    }
    return clip;
}
}

Audio audition(const Session& s,int index){
    require(s.ready(),"Center all five vowels before auditioning");
    auto notes=plan(s.settings);
    require(index>=0&&index<int(notes.size()),"Unknown note");
    const auto& n=notes[index];
    auto raw=s.takes[n.vowel].raw;
    Voice source(raw);
    return slice(source,activeSpan(source,*raw),n.key,s.settings);
}

Session assemble(Session s){
    validate(s);
    require(s.ready(),"Center all voices first");
    const auto& cfg=s.settings;
    auto notes=plan(cfg);
    // Reuse a single vowel's spectral model across all its keys. Compute
    // every destination frame independently of subsequent marker edits.
    std::vector<Audio> clips(notes.size());
    size_t total=0;
    for(int i=0;i<5;++i){
        if(std::none_of(notes.begin(),notes.end(),[i](Note note){return note.vowel==i;}))continue;
        auto raw=s.takes[i].raw;
        Voice source(raw);
        const auto bounds=activeSpan(source,*raw);
        for(size_t j=0;j<notes.size();++j)if(notes[j].vowel==i){
            clips[j]=slice(source,bounds,notes[j].key,cfg);
            total+=Lead*2+clips[j].size()+Trail;
            require(total<=MaxA,"Deck A exceeds 10 minutes. Reduce the sustain length or note count.");
        }
    }
    Deck result;
    result.markers.reserve(notes.size());
    Audio data(total,0);
    int offset=0;
    for(size_t i=0;i<notes.size();++i){
        const auto note=notes[i];
        const int base=offset+Lead;
        auto label=pitchName(note.key)+"  "+Vowels[note.vowel];
        result.markers.push_back({base,base+cfg.offset,note.key,note.vowel,false,label});
        std::copy(clips[i].begin(),clips[i].end(),data.begin()+base+Lead);
        offset+=Lead*2+int(clips[i].size())+Trail;
    }
    result.audio=freeze(std::move(data));s.a=std::move(result);
    validate(s);return s;
}
}
