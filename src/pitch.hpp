// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
#include <span>

namespace nr {
inline constexpr int Hop=480; // 10 ms
struct Frame {
    double hz=0,quality=0,rms=0;
};
struct Estimate {
    Pitch pitch;
    std::vector<Frame> trace;
    QString reason;
};
double midiHz(int midi);
double cents(double hz,double reference);
Estimate estimate(std::span<const float> mono);
int commonKey(const std::array<Take,5>&);
}
