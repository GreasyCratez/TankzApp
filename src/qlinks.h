// qlinks.h - what a turned Q-Link sends, made into steps that are as good to the left as to the right.
// Usual: 1, 2, ... to the right and 127, 126, ... to the left. Settings > Q-Link setup finds out when a panel does it another way, or loses steps to the left.
// SPDX-License-Identifier: MIT
#pragma once
#include "rules.h"
#include <cstdlib>
#include <vector>

namespace tz {

struct QLinks
{
    enum { Usual, Middle, Swapped, Ways };                   // Middle: 65 is right and 63 is left. Swapped: 1 is left
    int way = Usual, left = 100;                             // left: strength of a step to the left, percent
    struct Turn { int value; double t; };

    static int plain(int v, int way)
    {
        if (way == Middle) return v - 64;
        const int d = v < 64 ? v : v >= 96 ? v - 128 : 64 - v;                     // 65, 66, ... is left too, on some panels
        return way == Swapped ? -d : d;
    }
    int feed(int knob, int value, double t)
    {
        const int d = std::max(-12, std::min(12, plain(value, way))); if (!d) return 0;
        Knob& k = knobs_[(size_t)(knob & 15)]; const int dir = d > 0 ? 1 : -1; int sum = d;
        if (k.dir && dir != k.dir) { if (!k.held && t - k.at < .09) { k.held = d; return 0; } sum += k.held; k.rest = 0; }      // one step back in the middle of a turn is the knob's contacts; two are a hand
        k.held = 0; k.dir = dir; k.at = t;
        if (sum > 0) return sum;
        k.rest += sum * left; const int out = k.rest / 100; k.rest -= out * 100; return out;
    }
    // One whole turn to the left, one to the right. False: they cannot be told apart, nothing is changed
    bool learn(const std::vector<Turn>& toLeft, const std::vector<Turn>& toRight)
    {
        for (int w = 0; w < Ways; ++w)
        {
            size_t wild = 0; for (auto* all : { &toLeft, &toRight }) for (auto& e : *all) wild += std::abs(plain(e.value, w)) > 31;
            if (wild * 4 > toLeft.size() + toRight.size()) continue;                 // no hand is that fast: read the wrong way
            const auto sum = [w](const std::vector<Turn>& all) { QLinks q; q.way = w; int s = 0; for (auto& e : all) s += q.feed(0, e.value, e.t); return s; };
            const int l = -sum(toLeft), r = sum(toRight); if (l < 4 || r < 4) continue;
            const int p = std::max(60, std::min(250, r * 100 / l)); *this = QLinks(); way = w; left = p > 85 && p < 118 ? 100 : p; return true;
        }
        return false;
    }

private:
    struct Knob { int dir = 0, held = 0, rest = 0; double at = -9; };
    std::array<Knob, 16> knobs_{};
};

} // namespace tz
