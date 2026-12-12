// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "pitch.hpp"

namespace nr {
// One offline analysis per vowel, reused across a set of independently
// rendered targets. Neither analysis nor rendering belongs on an audio thread.
class Voice {
    Wave source;
    Pitch detected;
    int fft=0,bins=0,rows=0;
    std::vector<double> timbre,air;
public:
    explicit Voice(Wave raw);
    Pitch pitch()const{return detected;}
    Audio render(int key,int percent=100)const;
};
Session centered(Session source);
}
