// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "voice.hpp"
namespace nr {
inline constexpr int LowKey=24,HighKey=96;
struct Note {
    int key=0,vowel=0;
    bool operator==(const Note&)const=default;
};
using Sequence=std::vector<Note>;
Sequence plan(const Config& settings);
// The generated cue origin sits in a silent margin before the complete
// attack.  ±144 samples can move without entering the previous voice.
inline constexpr int Lead=192, Trail=192, Microfade=96;
Session assemble(Session);
Audio audition(const Session&,int index);
}
