// TankzMusic.h - the chip band and every sound in the game. All of it is written here: no samples, no copied tunes.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
//   clock (the MPC's song position while it plays, our own beat otherwise)
//     -> sequencer: chords -> bass, drums, arpeggio, lead + its echo, all from one TUNE number
//     -> game sounds: they ask the same sequencer for the chord of the moment, so a shot, a flight and an explosion
//        are always notes of the song
//     -> two buses (MUSIC, EFFECTS) -> echo in dotted eighths -> soft limiter -> VOLUME
//
// Realtime: no allocation after the constructor, no locks. Everything slow happens once per 64-sample slice.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace tankz {

constexpr int kSlice = 64;

struct Rng
{
    uint32_t s = 0x1234567u;
    void seed(uint32_t v) { s = v * 2654435761u ^ 0x9E3779B9u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }          // 0..1
    float bi() { return f() * 2.0f - 1.0f; }
    int i(int n) { return n > 0 ? (int)(next() % (uint32_t)n) : 0; }
};

// ---------------------------------------------------------------------------------------------- harmony

struct Scale { const char* name; int8_t n[7]; uint8_t mask; };   // mask: which of the seven the melody may use

constexpr int kNumScales = 10;
static const Scale kScales[kNumScales] = {
    { "Minor",       { 0, 2, 3, 5, 7, 8, 10 }, 0x7F },
    { "Major",       { 0, 2, 4, 5, 7, 9, 11 }, 0x7F },
    { "Dorian",      { 0, 2, 3, 5, 7, 9, 10 }, 0x7F },
    { "Mixolydian",  { 0, 2, 4, 5, 7, 9, 10 }, 0x7F },
    { "Phrygian",    { 0, 1, 3, 5, 7, 8, 10 }, 0x7F },
    { "Lydian",      { 0, 2, 4, 6, 7, 9, 11 }, 0x7F },
    { "Harm Minor",  { 0, 2, 3, 5, 7, 8, 11 }, 0x7F },
    { "Minor Penta", { 0, 2, 3, 5, 7, 8, 10 }, 0x5D },           // 1 b3 4 5 b7
    { "Major Penta", { 0, 2, 4, 5, 7, 9, 11 }, 0x37 },           // 1 2 3 5 6
    { "Hirajoshi",   { 0, 2, 3, 5, 7, 8, 10 }, 0x37 },           // 1 2 b3 5 b6
};

constexpr int kNumChords = 9;                                    // 0 = Auto (the tune picks)
static const char* const kChordNames[kNumChords] = { "Auto", "1 6 3 7", "1 5 6 4", "1 4 5 1", "1 7 6 5",
                                                     "6 4 1 5", "1 3 4 6", "2 5 1 6", "Just 1" };
static const int8_t kChordDeg[kNumChords][4] = { { 0, 5, 2, 6 }, { 0, 5, 2, 6 }, { 0, 4, 5, 3 }, { 0, 3, 4, 0 },
                                                 { 0, 6, 5, 4 }, { 5, 3, 0, 4 }, { 0, 2, 3, 5 }, { 1, 4, 0, 5 },
                                                 { 0, 0, 0, 0 } };

constexpr int kNumGrooves = 5;                                   // 0 = Auto (each battlefield has its own)
static const char* const kGrooveNames[kNumGrooves] = { "Auto", "March", "Bounce", "Half Time", "Rush" };

constexpr int kNumLeads = 5;
static const char* const kLeadNames[kNumLeads] = { "Thin", "Quarter", "Square", "Sweep", "Triangle" };

struct Groove { const char *kick, *snare, *hat, *bass; float leadLen; };
// bass: r root, R root an octave up, 5 fifth, 3 third, . nothing, - hold
static const Groove kGrooveTab[4][2] = {
    { { "x...x...x...x...", "....x.......x...", "..x...x...x...x.", "r.R.r.R.r.R.r.R.", 0.8f },
      { "x...x...x...x.x.", "....x.......x..x", "..x.x.x...x.x.x.", "r.R.r.R.5.R.3.R.", 0.8f } },
    { { "x.....x...x.....", "....x.......x...", "x.x.x.xxx.x.x.xx", "r--r--R-r--r--5-", 0.7f },
      { "x..x..x...x..x..", "....x.......x..x", "x.xxx.x.x.xxx.x.", "r--r--R-5--5--R-", 0.7f } },
    { { "x.........x.....", "........x.......", "x.x.x.xxx.x.x.x.", "r-------r--R----", 1.0f },
      { "x.....x...x.....", "........x.....x.", "x.xxx.x.x.x.xxx.", "r-----5-r--R--3-", 1.0f } },
    { { "x.........x.....", "....x..x.x..x...", "x.x.x.x.x.x.x.x.", "r.r.R.r.r.r.R.5.", 0.6f },
      { "x..x......x..x..", "....x..x.x..x.xx", "x.x.x.x.x.x.x.x.", "r.r.R.r.5.5.R.3.", 0.6f } },
};

// where notes may start in a bar, sparse to busy
static const char* const kRhythm[3][5] = {
    { "x.......x.......", "x.....x.........", "x...x...........", "x.........x.....", "....x...x......." },
    { "x...x.x.x.......", "x..x..x...x.....", "x...x...x.x.x...", "x.x...x.....x...", "x..x..x..x..x..." },
    { "x.x.x.xxx.x.....", "x..xx.x.x..xx.x.", "x.xxx.x.x.xxx...", "x.x.xxx.x.x.x.x.", "xx.x..x.xx.x..x." },
};

// ---------------------------------------------------------------------------------------------- one chip voice

enum Wave : uint8_t { kPulse, kTri, kNoise };

struct Note                                                       // what to play; filled with designated defaults
{
    Wave  wave = kPulse;
    float midi = 60, vol = 0.2f, pan = 0;                         // pan -1..1
    float len = 0.1f, attack = 0.001f, decay = 0.2f, sustain = 0, release = 0.04f;   // seconds; decay/release = time constants
    float duty = 0.25f, dutyMove = 0;                             // dutyMove per second
    float slide = 0, slideTime = 0.1f;                            // starts `slide` semitones away and falls in, time constant
    float vibrato = 0;                                            // semitones, comes in after 0.18 s
    int8_t arp[4] = { 0, 0, 0, 0 };
    int   arps = 1;                                               // the classic trick: a chord on one voice
    float arpTime = 1.0f / 50.0f;
    float delay = 0;                                              // seconds until it starts
    float echo = 0.25f;                                           // send
};

struct Voice
{
    Note  n;
    bool  on = false, held = false;
    float t = 0, wait = 0, env = 0, amp = 0, ph = 0, inc = 0, lfsr = 0, noisePh = 0, lp = 0;
    int   key = -1;                                               // MIDI key while a pad holds it
    uint32_t age = 0;

    void start(const Note& note, uint32_t stamp, int midiKey = -1)
    {
        n = note; on = true; t = 0; wait = note.delay; env = 0; age = stamp; key = midiKey; held = midiKey >= 0;
        // phase and amp keep running: a stolen voice glides into the new note instead of clicking
    }
};

struct Ctx { float sr = 44100, dt = kSlice / 44100.0f; };

inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

inline void renderVoice(Voice& v, const Ctx& c, Rng& rng, float* L, float* R, float* S, int n)
{
    if (!v.on) return;
    if (v.wait > 0) { v.wait -= c.dt; if (v.amp <= 0.00001f) return; }
    const bool waiting = v.wait > 0;
    const Note& q = v.n;
    float target = 0;
    if (!waiting)
    {
        const bool gate = v.held || v.t < q.len;
        if (gate)
        {
            if (v.t < q.attack) v.env = std::min(1.0f, v.env + c.dt / std::max(q.attack, 0.0005f));
            else
            {
                if (v.t - c.dt < q.attack) v.env = 1.0f;
                v.env += (q.sustain - v.env) * (1.0f - std::exp(-c.dt / std::max(q.decay, 0.002f)));
            }
        }
        else v.env *= std::exp(-c.dt / std::max(q.release, 0.002f));
        target = v.env * q.vol;
        if (v.t > q.attack + 0.002f && target < 0.0002f && (!gate || q.sustain <= 0.0001f)) { target = 0; if (v.amp <= 0.0003f) { v.on = false; v.amp = 0; return; } }

        float m = q.midi;
        if (q.arps > 1) m += q.arp[(int)(v.t / q.arpTime) % q.arps];
        if (q.slide != 0) m += q.slide * std::exp(-v.t / q.slideTime);
        if (q.vibrato > 0 && v.t > 0.18f) m += q.vibrato * std::min(1.0f, (v.t - 0.18f) * 4.0f) * std::sin(v.t * 36.0f);
        const float hz = 440.0f * std::exp2((m - 69.0f) / 12.0f);
        v.inc = std::min(0.45f, hz / c.sr);
        v.t += c.dt;
    }
    const float a0 = v.amp, da = (target - a0) / (float)n;
    v.amp = target;
    const float gl = 0.7071f * std::min(1.0f, 1.0f - q.pan), gr = 0.7071f * std::min(1.0f, 1.0f + q.pan), gs = q.echo;
    float a = a0, ph = v.ph;
    const float inc = v.inc;
    if (q.wave == kPulse)
    {
        float duty = q.duty + q.dutyMove * v.t;
        duty -= std::floor(duty);
        duty = std::max(0.08f, std::min(0.92f, duty));
        const float dc = 2.0f * duty - 1.0f, bi = std::max(inc, 0.0001f);
        for (int i = 0; i < n; ++i)
        {
            float ph2 = ph + 1.0f - duty; if (ph2 >= 1.0f) ph2 -= 1.0f;
            float x = (ph < duty ? 1.0f : -1.0f) - dc + blep(ph, bi) - blep(ph2, bi);
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
            x *= a; a += da;
            L[i] += x * gl; R[i] += x * gr; S[i] += x * gs;
        }
    }
    else if (q.wave == kTri)
    {
        float lp = v.lp;
        for (int i = 0; i < n; ++i)
        {
            const float tri = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
            const float step = (float)(int)(tri * 7.5f + 8.0f) * (1.0f / 7.5f) - 1.0f;    // the 16-step staircase of the old chips
            lp += (0.35f * step + 0.65f * tri - lp) * 0.6f;
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
            const float x = lp * a; a += da;
            L[i] += x * gl; R[i] += x * gr; S[i] += x * gs;
        }
        v.lp = lp;
    }
    else
    {
        float np = v.noisePh, h = v.lfsr;                           // sample-and-hold noise: `midi` sets how often it jumps
        const float ninc = std::min(1.0f, inc * 8.0f);
        for (int i = 0; i < n; ++i)
        {
            np += ninc; if (np >= 1.0f) { np -= 1.0f; h = rng.bi(); }
            const float x = h * a; a += da;
            L[i] += x * gl; R[i] += x * gr; S[i] += x * gs;
        }
        v.noisePh = np; v.lfsr = h;
    }
    v.ph = ph;
}

// ---------------------------------------------------------------------------------------------- the band

struct MusicSettings
{
    int   key = 9, scale = 0, chords = 0, groove = 0, lead = 1, tune = 1;
    float music = 0.7f, effects = 0.8f, echo = 0.3f, drums = 0.8f, bass = 0.8f, busy = 0.5f;
};

class Music
{
public:
    MusicSettings set;
    Ctx    ctx;
    double beat = 0, bpm = 120;                                   // quarter notes
    bool   playing = false;                                       // the band plays
    int    energy = 1;                                            // 0..3, set by the game
    bool   air = false;                                           // a shell is up: roll the snare
    int    autoGroove = 0;                                        // 0..3, from the battlefield
    long   step16 = -1;                                           // absolute sixteenth
    bool   newStep = false;                                       // true during the slice a sixteenth starts in

    Music() : dl_(kEcho, 0.0f), dr_(kEcho, 0.0f) { rng_.seed(77); noise_.seed(99); compose(); }

    void prepare(double sr)
    {
        ctx.sr = (float)sr; ctx.dt = (float)(kSlice / sr);
        silence();
    }
    void silence()
    {
        for (Voice& v : band_) v = Voice();
        for (Voice& v : fx_) v = Voice();
        std::fill(dl_.begin(), dl_.end(), 0.0f); std::fill(dr_.begin(), dr_.end(), 0.0f);
        step16 = -1; duck_ = 0; gate_ = 0; w_ = 0; echoLp_[0] = echoLp_[1] = 0; dcx_[0] = dcx_[1] = dcy_[0] = dcy_[1] = 0;
    }

    double spb() const { return 60.0 / std::max(20.0, bpm); }     // seconds per beat

    // ----- the harmony of the moment, for the game's own sounds
    int   chord() const { return chordAt(step16 < 0 ? 0 : step16 / 16); }
    float degree(int d, int octave = 0) const                     // scale degree -> MIDI, degree 0 = the key near C3
    {
        const int o = d >= 0 ? d / 7 : -((6 - d) / 7);
        return 48.0f + set.key + 12.0f * (o + octave) + kScales[set.scale].n[d - 7 * o];
    }
    int   melodic(int d) const                                    // nearest degree below that the scale lets a tune use
    {
        for (int k = 0; k < 7; ++k) { const int m = ((d - k) % 7 + 7) % 7; if (kScales[set.scale].mask >> m & 1) return d - k; }
        return d;
    }
    float chordTone(int k, int octave = 0) const                  // k = 0 1 2 3...: root, third, fifth, root...
    {
        const int o = k >= 0 ? k / 3 : -((2 - k) / 3);
        static const int8_t t[3] = { 0, 2, 4 };
        return degree(chord() % 7 + t[k - 3 * o] + 7 * o, octave);
    }
    float snapToScale(float midi) const                           // a pad's note, moved to the nearest note of the scale
    {
        float best = midi, d = 99;
        for (int o = -4; o <= 5; ++o) for (int k = 0; k < 7; ++k)
        {
            if (!(kScales[set.scale].mask >> k & 1)) continue;
            const float m = 48.0f + set.key + 12.0f * o + kScales[set.scale].n[k];
            if (std::fabs(m - midi) < d) { d = std::fabs(m - midi); best = m; }
        }
        return best;
    }
    // the chord's name, for the SOUND page
    void chordName(int bar, char* out, size_t size) const
    {
        static const char* const names[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        const int d = chordAt(bar);
        const int r = (int)degree(d), third = (int)degree(d + 2) - r, fifth = (int)degree(d + 4) - r;
        std::snprintf(out, size, "%s%s%s", names[((r % 12) + 12) % 12], third <= 3 ? "m" : "", fifth == 6 ? "b5" : fifth == 8 ? "+" : "");
    }

    // ----- game sounds (all in key)
    void fx(const Note& n) { steal().start(n, ++stamp_); }

    void blip(float midi, float vol, float pan = 0, float duty = 0.25f, float len = 0.03f)
    {
        Note n; n.midi = midi; n.vol = vol; n.pan = pan; n.duty = duty; n.len = len; n.decay = len; n.release = 0.02f; n.echo = 0.2f; fx(n);
    }
    void press() { blip(chordTone(3, 1), 0.10f, 0, 0.5f); blip2(chordTone(5, 1), 0.10f, 0.05f); }
    void aimTick(int angle, float pan) { blip(degree(melodic(angle / 9), 1), 0.055f, pan, 0.125f, 0.018f); }
    void powerTick(int power, float pan)
    {
        Note n; n.wave = kTri; n.midi = degree(melodic(power / 6), 1); n.vol = 0.11f; n.pan = pan; n.len = 0.02f; n.decay = 0.05f; fx(n);
    }
    void weaponTick(int w, float pan) { blip(chordTone(w % 6, 1), 0.09f, pan, 0.5f); blip2(chordTone(w % 6 + 1, 1), 0.08f, 0.045f); }
    void tread(int k, float pan)
    {
        Note n; n.midi = chordTone(k & 1 ? 2 : 0, -1); n.vol = 0.09f; n.pan = pan; n.duty = 0.125f; n.len = 0.05f; n.decay = 0.06f; n.echo = 0.05f; fx(n);
        Note z; z.wave = kNoise; z.midi = 60; z.vol = 0.03f; z.pan = pan; z.len = 0.02f; z.decay = 0.03f; z.echo = 0; fx(z);
    }
    void load(float pan) { Note n; n.wave = kNoise; n.midi = 92; n.vol = 0.05f; n.pan = pan; n.len = 0.01f; n.decay = 0.012f; n.echo = 0; fx(n); blip(chordTone(0), 0.07f, pan, 0.5f, 0.02f); }
    void turnCall(int player, float pan)
    {
        const int a = player == 0 ? 0 : 2, b = player == 0 ? 2 : 0;
        blip(chordTone(3 + a), 0.10f, pan, 0.25f, 0.07f); blip2(chordTone(3 + b), 0.10f, (float)(spb() * 0.25), pan, 0.12f);
    }
    // the gun: a drop into the note the shell will sing. note < 0: the chord's own root
    void launch(int shells, float note, float pan)
    {
        const float m = note >= 0 ? snapToScale(note) : chordTone(3);
        Note n; n.midi = m; n.vol = 0.17f; n.pan = pan; n.duty = 0.25f; n.dutyMove = 0.8f; n.slide = 14; n.slideTime = 0.03f; n.len = 0.10f; n.decay = 0.12f; fx(n);
        Note k; k.wave = kTri; k.midi = chordTone(0, -1); k.slide = 26; k.slideTime = 0.022f; k.vol = 0.34f; k.pan = pan * 0.5f; k.len = 0.09f; k.decay = 0.09f; k.echo = 0.05f; fx(k);
        Note z; z.wave = kNoise; z.midi = 78; z.slide = 20; z.slideTime = 0.03f; z.vol = 0.13f; z.pan = pan; z.len = 0.04f; z.decay = 0.05f; z.echo = 0.1f; fx(z);
        for (int i = 1; i < shells; ++i) blip2(chordTone(3 + i), 0.11f, 0.03f * i, pan, 0.08f);
    }
    // once a sixteenth while a shell flies: height 0..1 becomes a chord tone
    void flight(float height, float pan, int voice)
    {
        const int k = std::max(0, std::min(9, (int)(height * 9.0f + 0.5f)));
        Note n; n.midi = chordTone(k + (voice & 1), 0) + 12.0f; n.vol = 0.085f; n.pan = pan; n.duty = 0.125f; n.len = 0.05f; n.decay = 0.07f; n.echo = 0.45f; fx(n);
    }
    // size 0 small .. 3 huge; damage 0 = it only moved dirt
    void boom(int size, float damage, float pan, bool dirt)
    {
        const float s = (float)size;
        Note z; z.wave = kNoise; z.midi = dirt ? 58.0f : 66.0f - 3 * s; z.slide = dirt ? 6.0f : 30.0f; z.slideTime = 0.05f + 0.05f * s; z.vol = dirt ? 0.16f : 0.24f + 0.03f * s;
        z.pan = pan; z.len = 0.05f + 0.05f * s; z.decay = 0.10f + 0.11f * s; z.release = 0.08f + 0.10f * s; z.echo = 0.12f; fx(z);
        Note k; k.wave = kTri; k.midi = chordTone(0, -1) - (size >= 2 ? 12.0f : 0.0f); if (k.midi < 28) k.midi += 12; k.slide = 24; k.slideTime = 0.03f + 0.01f * s; k.vol = 0.42f; k.pan = pan * 0.3f;
        k.len = 0.12f + 0.12f * s; k.decay = 0.14f + 0.14f * s; k.release = 0.1f; k.echo = 0.06f; fx(k);
        if (damage > 0.5f)                                        // a hit: the chord, then a run up it, longer the more it hurt
        {
            for (int i = 0; i < 3; ++i) blip2(chordTone(3 + i), 0.12f, 0.012f * i, pan * 0.6f, 0.16f);
            const int run = std::min(9, 2 + (int)(damage / 11.0f));
            const float st = (float)(spb() * 0.25);
            for (int i = 0; i < run; ++i) blip2(chordTone(4 + i), 0.10f, st * (i + 1), pan * 0.5f, 0.06f);
        }
        else if (!dirt) { blip2(chordTone(0), 0.10f, 0, pan, 0.12f); blip2(chordTone(2), 0.09f, 0.012f, pan, 0.12f); }   // a miss: an open fifth
        duck_ = std::max(duck_, 0.25f + 0.12f * s);
    }
    void bounce(int k, float pan) { Note n; n.wave = kTri; n.midi = chordTone(3 + 2 * k, 0); n.slide = -7; n.slideTime = 0.02f; n.vol = 0.24f; n.pan = pan; n.len = 0.05f; n.decay = 0.12f; n.echo = 0.4f; fx(n); }
    void split(float pan) { for (int i = 0; i < 5; ++i) blip2(chordTone(5 + (i * 3) % 5, 1), 0.08f, 0.025f * i, pan + 0.15f * (i - 2), 0.05f); }
    void fanfare(bool good)
    {
        const float st = (float)(spb() * 0.25);
        static const int8_t up[8] = { 0, 1, 2, 3, 2, 3, 4, 6 }, at[8] = { 0, 1, 2, 3, 5, 6, 7, 8 };
        for (int i = 0; i < 8; ++i)
        {
            Note n; n.midi = good ? degree(0, 1) + (kTonic(up[i])) : degree(0, 1) + kTonic(5 - i); n.vol = 0.15f; n.delay = st * at[i]; n.duty = good ? 0.5f : 0.25f;
            n.len = i == 7 ? st * 6 : st * 0.8f; n.decay = i == 7 ? 0.7f : 0.2f; n.sustain = 0.15f; n.vibrato = i == 7 ? 0.25f : 0; n.echo = 0.4f; fx(n);
            Note b = n; b.wave = kTri; b.midi = n.midi - (good ? 12.0f : 24.0f); b.vol = 0.2f; b.vibrato = 0; b.echo = 0.1f; fx(b);
        }
    }

    // ----- the pads, when they play instead of shoot
    void padOn(int key, int vel)
    {
        Note n; n.midi = (float)key; n.vol = 0.06f + 0.16f * vel / 127.0f; n.sustain = 0.55f; n.decay = 0.25f; n.release = 0.06f; n.vibrato = 0.15f; n.echo = 0.35f; leadTone(n);
        steal().start(n, ++stamp_, key);
    }
    void padOff(int key) { for (Voice& v : fx_) if (v.on && v.held && v.key == key) { v.held = false; v.n.len = 0; } }
    void padsOff() { for (Voice& v : fx_) if (v.held) { v.held = false; v.n.len = 0; } }

    // ----- time
    void setBeat(double b) { beat = b; }
    void advance()                                    // one slice; call before the game looks at newStep
    {
        const long s = std::max(0L, (long)std::floor(beat * 4.0 + 1e-6));   // a count-in has negative beats
        newStep = s > step16 || s < step16 - 1;                     // one step back is only the clock leaning
        if (newStep)
        {
            step16 = s;
            if (composedFor_ != signature()) compose();
            if (playing) playStep();
        }
        gate_ += ((playing ? 1.0f : 0.0f) - gate_) * 0.02f;
    }
    void step(int frames) { beat += frames / (double)ctx.sr / spb(); }

    int  bar() const { return step16 < 0 ? 0 : (int)(step16 / 16); }

    // adds nothing outside its own buffers: writes L and R
    void render(float* L, float* R, int n, float volume)
    {
        float ml[kSlice] = { 0 }, mr[kSlice] = { 0 }, ms[kSlice] = { 0 }, fl[kSlice] = { 0 }, fr[kSlice] = { 0 }, fs[kSlice] = { 0 };
        for (Voice& v : band_) renderVoice(v, ctx, noise_, ml, mr, ms, n);
        for (Voice& v : fx_) renderVoice(v, ctx, noise_, fl, fr, fs, n);
        const float mg = set.music * gate_ * (1.0f - std::min(0.6f, duck_)) * 1.25f, fg = set.effects * 1.35f;
        duck_ *= std::exp(-ctx.dt / 0.18f);
        const int del = std::max(400, std::min(kEcho - 2, (int)(spb() * 0.75 * ctx.sr)));
        const float fb = 0.42f, wet = set.echo * 1.1f;
        volSm_ += (volume - volSm_) * 0.2f; mgSm_ += (mg - mgSm_) * 0.3f; fgSm_ += (fg - fgSm_) * 0.3f; wetSm_ += (wet - wetSm_) * 0.2f;
        const float pole = std::exp(-120.0f / ctx.sr);
        for (int i = 0; i < n; ++i)
        {
            int r = w_ - del; if (r < 0) r += kEcho;
            const float el = dl_[(size_t)r], er = dr_[(size_t)r];
            echoLp_[0] += (el - echoLp_[0]) * 0.35f; echoLp_[1] += (er - echoLp_[1]) * 0.35f;
            const float in = ms[i] * mgSm_ + fs[i] * fgSm_;
            dl_[(size_t)w_] = in + echoLp_[1] * fb + 1e-20f; dr_[(size_t)w_] = echoLp_[0] * 0.95f + 1e-20f;    // ping, then pong
            if (++w_ >= kEcho) w_ = 0;
            float x[2] = { ml[i] * mgSm_ + fl[i] * fgSm_ + echoLp_[0] * wetSm_, mr[i] * mgSm_ + fr[i] * fgSm_ + echoLp_[1] * wetSm_ };
            for (int c = 0; c < 2; ++c)
            {
                const float y = x[c] - dcx_[c] + (1.0f - (1.0f - pole) * 0.12f) * dcy_[c];      // about 2.5 Hz high pass
                dcx_[c] = x[c]; dcy_[c] = y;
                const float a = std::fabs(y);
                x[c] = a < 0.5f ? y : (y > 0 ? 1.0f : -1.0f) * (0.5f + 0.45f * (1.0f - 1.0f / (1.0f + (a - 0.5f) / 0.45f)));
            }
            L[i] = x[0] * volSm_; R[i] = x[1] * volSm_;
        }
    }

private:
    static constexpr int kEcho = 1 << 17;
    enum { vLead, vLead2, vArp, vBass, vKick, vSnare, vHat, kBand };
    Voice band_[kBand], fx_[20];
    std::vector<float> dl_, dr_;
    Rng rng_, noise_;
    uint32_t stamp_ = 0;
    int   w_ = 0;
    float duck_ = 0, gate_ = 0, volSm_ = 0.7f, mgSm_ = 0, fgSm_ = 0, wetSm_ = 0, echoLp_[2] = { 0, 0 }, dcx_[2] = { 0, 0 }, dcy_[2] = { 0, 0 };

    // one composed block of 32 bars
    int8_t  tuneDeg_[2][8][16];                                   // section type, bar, step: degree relative to the chord, -99 = none
    uint8_t tuneLen_[2][8][16];
    int8_t  prog_[2][4];
    uint8_t groove2_ = 0;
    int     arpStyle_ = 0;
    uint64_t composedFor_ = ~0ull;

    static float kTonic(int k) { static const int8_t t[7] = { 0, 4, 7, 12, 16, 19, 24 }; return (float)(k < 0 ? t[-k % 3] - 12 : t[k % 7]); }

    void blip2(float midi, float vol, float delay, float pan = 0, float len = 0.05f)
    {
        Note n; n.midi = midi; n.vol = vol; n.pan = std::max(-1.0f, std::min(1.0f, pan)); n.delay = delay; n.duty = 0.25f; n.dutyMove = 0.6f; n.len = len; n.decay = len * 1.4f; n.release = 0.05f; n.echo = 0.35f; fx(n);
    }
    Voice& steal()
    {
        Voice* best = &fx_[0]; float score = 1e9f;
        for (Voice& v : fx_)
        {
            if (!v.on) return v;
            const float s = (v.held ? 5.0f : 0.0f) + (v.wait > 0 ? 0.5f : v.amp) - 1e-6f * (float)(stamp_ - v.age);
            if (s < score) { score = s; best = &v; }
        }
        return *best;
    }
    uint64_t signature() const
    {
        const uint64_t block = (uint64_t)(step16 < 0 ? 0 : step16 / (16 * 32));
        return block << 24 | (uint64_t)(set.tune & 1023) << 12 | (uint64_t)set.chords << 8 | (uint64_t)std::min(2, (int)(set.busy * 2.99f)) << 4 | (uint64_t)(kScales[set.scale].mask == 0x7F);
    }
    static int section(int bar) { static const int8_t f[4] = { 0, 0, 1, 0 }; return f[bar / 8 % 4]; }
    int chordAt(long bar) const { return prog_[section((int)(bar % 32))][bar % 4]; }

    // Write 32 bars: two eight-bar tunes, each from a two-bar idea that is repeated, moved with the chords and answered.
    void compose()
    {
        composedFor_ = signature();
        const uint64_t block = step16 < 0 ? 0 : (uint64_t)(step16 / (16 * 32));
        for (int s = 0; s < 2; ++s)
        {
            rng_.seed((uint32_t)(set.tune * 131 + 17 * s + 7));
            const int p = set.chords > 0 ? set.chords : 1 + rng_.i(kNumChords - 2);
            for (int b = 0; b < 4; ++b) prog_[s][b] = kChordDeg[p][b];
            if (s == 1 && set.chords != kNumChords - 1)            // the middle section starts somewhere else
                { const int8_t x = prog_[1][0]; prog_[1][0] = prog_[1][2]; prog_[1][2] = x; }
        }
        rng_.seed((uint32_t)(set.tune * 977 + block * 31 + 3));    // the same chords, but the tune itself moves on
        groove2_ = (uint8_t)rng_.i(2); arpStyle_ = rng_.i(3);
        const int tier = std::min(2, (int)(set.busy * 2.99f));
        std::memset(tuneDeg_, -99, sizeof tuneDeg_); std::memset(tuneLen_, 0, sizeof tuneLen_);
        static const int8_t tones[6] = { 0, 2, 4, 7, 9, 11 };
        for (int s = 0; s < 2; ++s)
        {
            int8_t idea[2][16]; std::memset(idea, -99, sizeof idea);
            int at = s ? 7 : 4;                                     // the middle section sits higher
            for (int m = 0; m < 2; ++m)
            {
                const char* r = kRhythm[tier][rng_.i(5)];
                int dir = rng_.f() < 0.5f ? 1 : -1;
                for (int i = 0; i < 16; ++i)
                {
                    if (r[i] != 'x') continue;
                    if (i % 4 == 0)                                 // on the beat: a chord tone, not far from where we are
                    {
                        int best = tones[0], d = 99;
                        for (int8_t t : tones) { const int e = std::abs(t - at - dir) * 4 + rng_.i(5); if (e < d) { d = e; best = t; } }
                        at = best;
                    }
                    else at += dir * (rng_.f() < 0.8f ? 1 : 2);
                    if (at > 11) { at = 10; dir = -1; }
                    if (at < 0) { at = 1; dir = 1; }
                    if (rng_.f() < 0.3f) dir = -dir;
                    idea[m][i] = (int8_t)at;
                }
            }
            for (int b = 0; b < 8; ++b)
            {
                static const int8_t form[8] = { 0, 0, 1, 2, 0, 0, 1, 3 };
                int8_t* out = tuneDeg_[s][b];
                if (form[b] < 2) std::memcpy(out, idea[form[b]], 16);
                if (form[b] == 0 && (b & 1)) for (int i = 10; i < 16; ++i) if (out[i] > -90) out[i] = (int8_t)(out[i] + (rng_.i(3) - 1) * 2);
                if (form[b] == 2) { out[0] = 4; out[6] = 5; out[8] = 4; }                             // half close
                if (form[b] == 3) { out[0] = idea[0][0] > -90 ? idea[0][0] : (int8_t)2; out[4] = 2; out[8] = 0; }     // home
            }
            for (int b = 0; b < 8; ++b) for (int i = 0; i < 16; ++i) if (tuneDeg_[s][b][i] > -90)
            {
                int len = 1;
                while (i + len < 16 && tuneDeg_[s][b][i + len] <= -90) ++len;
                tuneLen_[s][b][i] = (uint8_t)std::min(8, len);
            }
        }
    }

    void leadTone(Note& n) const
    {
        switch (set.lead)
        {
            case 0: n.duty = 0.125f; break;
            case 1: n.duty = 0.25f; break;
            case 2: n.duty = 0.5f; break;
            case 3: n.duty = 0.12f; n.dutyMove = 0.55f; break;
            default: n.wave = kTri; n.vol *= 1.7f; break;
        }
    }

    void playStep()
    {
        const int st = (int)(((step16 % 16) + 16) % 16);
        const int bar = (int)(step16 / 16), b8 = bar % 8, sec = section(bar % 32);
        const Groove& g = kGrooveTab[set.groove > 0 ? set.groove - 1 : autoGroove & 3][(b8 & 1) ? 1 : (bar / 8 & 1 ? groove2_ : 0)];
        const float s16 = (float)(spb() * 0.25);
        const bool fill = b8 == 7 && st >= 12;
        const int ch = chordAt(bar);
        const float accent = st % 4 == 0 ? 1.0f : 0.82f;

        // drums: a triangle that drops, and the noise channel
        if (energy >= 1)
        {
            if (g.kick[st] == 'x' || (fill && st == 14))
            {
                Note n; n.wave = kTri; n.midi = 33; n.slide = 34; n.slideTime = 0.017f; n.vol = 0.42f * set.drums; n.len = 0.07f; n.decay = 0.08f; n.echo = 0; band_[vKick].start(n, 0);
            }
            if ((energy >= 2 && g.snare[st] == 'x') || fill || (energy == 1 && g.snare[st] == 'x' && st % 4 == 0))
            {
                Note n; n.wave = kNoise; n.midi = 80; n.slide = 10; n.slideTime = 0.02f; n.vol = (st % 4 == 0 || fill ? 0.17f : 0.08f) * set.drums; n.len = 0.04f; n.decay = 0.06f; n.echo = 0.08f; band_[vSnare].start(n, 0);
            }
            else if (air)                                          // a shell is in the air: a soft roll under it
            {
                Note n; n.wave = kNoise; n.midi = 86; n.vol = (st & 1 ? 0.03f : 0.05f) * set.drums; n.len = 0.015f; n.decay = 0.02f; n.echo = 0.05f; band_[vSnare].start(n, 0);
            }
            if (g.hat[st] == 'x' || (energy >= 3 && st % 2 == 0))
            {
                Note n; n.wave = kNoise; n.midi = 108; n.vol = 0.05f * accent * set.drums; n.pan = 0.2f; n.len = 0.008f; n.decay = st % 4 == 2 ? 0.03f : 0.012f; n.echo = 0.02f; band_[vHat].start(n, 0);
            }
        }
        // bass
        const char bc = g.bass[st];
        if (bc != '.' && bc != '-')
        {
            int hold = 1; while (st + hold < 16 && g.bass[st + hold] == '-') ++hold;
            int d = ch + (bc == '5' ? 4 : bc == '3' ? 2 : 0);
            Note n; n.wave = kTri; n.midi = degree(d, -1) + (bc == 'R' ? 12.0f : 0.0f); while (n.midi > 57) n.midi -= 12; while (n.midi < 31) n.midi += 12;
            n.vol = 0.34f * set.bass; n.len = s16 * hold * 0.86f; n.decay = 0.5f; n.sustain = 0.6f; n.release = 0.02f; n.echo = 0.02f; band_[vBass].start(n, 0);
        }
        // arpeggio: the whole chord on one voice
        const bool arpNow = arpStyle_ == 0 ? st % 4 == 2 : arpStyle_ == 1 ? st % 8 == 0 : (st % 8 == 3 || st % 8 == 6);
        if (arpNow || (energy >= 3 && st % 2 == 0))
        {
            Note n; n.midi = degree(ch); while (n.midi > 64) n.midi -= 12; while (n.midi < 53) n.midi += 12;
            const float r = degree(ch);
            n.arps = 3; n.arp[0] = 0; n.arp[1] = (int8_t)(degree(ch + 2) - r); n.arp[2] = (int8_t)(degree(ch + 4) - r);
            n.vol = energy == 0 ? 0.075f : 0.062f; n.pan = -0.35f; n.duty = 0.125f; n.len = arpStyle_ == 1 ? s16 * 5 : s16 * 1.2f; n.decay = arpStyle_ == 1 ? 0.35f : 0.12f; n.echo = 0.3f;
            band_[vArp].start(n, 0);
        }
        // the tune, and the same tune three sixteenths later and quieter: how the old chips made an echo
        if (energy >= 1 || (b8 & 2))
        {
            const int d = tuneDeg_[sec][b8][st];
            if (d > -90)
            {
                Note n; n.midi = degree(melodic(fold(ch + d)), 1); n.vol = 0.105f * accent; n.pan = 0.12f; n.len = s16 * tuneLen_[sec][b8][st] * g.leadLen; n.decay = 0.3f; n.sustain = 0.5f; n.release = 0.05f;
                n.vibrato = tuneLen_[sec][b8][st] >= 4 ? 0.22f : 0; n.echo = 0.22f; leadTone(n);
                band_[vLead].start(n, 0);
            }
            const long ps = step16 - 3;
            if (ps >= 0)
            {
                const int pb = (int)(ps / 16), pt = (int)(ps % 16), p8 = pb % 8, psec = section(pb % 32);
                const int e = tuneDeg_[psec][p8][pt];
                if (e > -90)
                {
                    Note n; n.midi = degree(melodic(fold(chordAt(pb) + e)), 1); n.vol = 0.038f; n.pan = -0.5f; n.len = s16 * tuneLen_[psec][p8][pt] * g.leadLen; n.decay = 0.3f; n.sustain = 0.5f; n.release = 0.05f;
                    n.echo = 0.1f; n.duty = 0.125f; band_[vLead2].start(n, 0);
                }
            }
        }
    }
    static int fold(int d) { while (d > 12) d -= 7; while (d < -1) d += 7; return d; }
};

}  // namespace tankz
