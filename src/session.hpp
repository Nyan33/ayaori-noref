// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <QString>
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

namespace nr {
inline constexpr int Rate=48000, Seconds=5, Length=Rate*Seconds, Keys=128;
inline constexpr int MaxA=Rate*600, MaxB=Rate*1800, MaxRegions=8192;
inline constexpr std::array<const char*,5> Vowels{"Ahh","Ooo","Uuu","Eee","You"};
using Audio=std::vector<float>;
using Wave=std::shared_ptr<const Audio>;
inline Wave freeze(Audio a) { return std::make_shared<const Audio>(std::move(a)); }
inline int length(const Wave& w) { return w?int(w->size()):0; }
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}

struct Pitch {
    double hz=0, confidence=0, spread=0;
    int first=0,last=0;
    bool valid()const{return hz>0 && last>first;}
    bool operator==(const Pitch&)const=default;
};
struct Take {
    Wave raw, centered;
    Pitch pitch{};
};
struct Config {
    int first=48, count=24, seed=17, stretch=140;
    bool randomize=true, extend=false;
    int offset=24; // sample frames relative to the generated safety lead-in
    bool operator==(const Config&)const=default;
};
struct Marker {
    int base=0, start=0, key=0, vowel=-1;
    bool manual=false;
    QString name;
    bool operator==(const Marker&)const=default;
};
struct Deck {
    Wave audio;
    std::vector<Marker> markers;
    int end(int index)const {
        return index+1<int(markers.size())?markers[index+1].start:length(audio);
    }
};
struct Session {
    QString name;
    std::array<Take,5> takes{};
    int reference=-1;
    Config settings;
    Deck a,b;
    bool ready()const{for(const auto& t:takes)if(!t.centered)return false;return true;}
    void replace(int source,Wave raw) {
        require(source>=0&&source<5&&length(raw)==Length,"A take must be exactly five seconds");
        takes[source]={std::move(raw),{},{}};
        for(auto& t:takes)t.centered.reset();
        reference=-1;a={};
    }
};
QString pitchName(int midi);
void validate(const Session&);
void save(const Session&, const QString& file);
Session load(const QString& file);
} // namespace nr
