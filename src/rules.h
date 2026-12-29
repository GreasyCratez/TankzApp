// rules.h - chance, what the player can do, and how often the rules run.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tz {

struct Rng                                                   // xorshift: the same number gives the same game, which the tests use
{
    uint32_t s = 1;
    explicit Rng(uint32_t seed = 1) { set(seed); }
    void set(uint32_t seed) { s = seed * 2654435761u ^ 0x9e3779b9u; if (!s) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    int below(int n) { return (int)((uint64_t)next() * (uint32_t)n >> 32); }
    float unit() { return (float)(next() >> 8) / 16777216.f; }
    float both() { return unit() * 2 - 1; }
};

enum Action { Left, Right, Up, Down, Fire, Swap, Back2, Ahead, Pause, Actions };
constexpr int Hz = 240;                                      // steps of the rules in a second
constexpr float Pi = 3.14159265f;

} // namespace tz
