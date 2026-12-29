// audio.h - the chip band and every sound, played live at 44100 Hz (music.h, from the instrument). Shots and bangs are notes of the song.
// The game sends orders through a ring; render() allocates nothing and waits for nothing.
// SPDX-License-Identifier: MIT
#pragma once
#include "music.h"
#include "pack.h"
#include <atomic>
#include <memory>

namespace tz {

struct Song { int key = 9, scale = 0, groove = 0, bpm = 120, tune = 1; float busy = .5f; };

class Mixer
{
public:
    enum Sound : uint8_t { New, Band, Mood, Turn, AimTick, PowerTick, WeaponTick, Tread, Load, Launch, Flight, Boom, Earth, Bounce, Split, Good, Bad, Point, Ok, Back, Coin, Buy, No, Block, Alarm, Dig, Burn, Crate, Talk, Grow };
    std::atomic<float> music{.7f}, effects{.8f};
    std::atomic<uint32_t> beats{0};                          // beats of the song so far, times 256: the game leans on it
    Mixer() : m_(std::make_unique<tankz::Music>()) { m_->prepare(44100); }

    // ----- from the game
    void song(const Song& s) { Order o{ New }; o.song = s; put(o); }
    void band(bool on) { put({ Band, on ? 1.f : 0.f }); }
    void mood(int energy, bool air) { put({ Mood, (float)energy, air ? 1.f : 0.f }); }
    void play(Sound s, float a = 0, float b = 0, float pan = 0) { put({ s, a, b, pan }); }

    void render(float* out, int n)                           // left, right, left, right
    {
        for (int i = 0; i < n; ++i) { if (at_ >= tankz::kSlice) { slice(); at_ = 0; } out[2 * i] = l_[at_]; out[2 * i + 1] = r_[at_]; ++at_; }
    }

private:
    struct Order { Sound what = New; float a = 0, b = 0, pan = 0; Song song{}; };
    void slice()
    {
        for (Order o; get(o);) obey(o);
        m_->set.music = music.load(); m_->set.effects = effects.load(); m_->advance(); m_->render(l_, r_, tankz::kSlice, .9f); m_->step(tankz::kSlice); beats.store((uint32_t)(m_->beat * 256));
    }
    void note(float midi, float vol, float delay, float len, float duty = .5f, float slide = 0, float pan = 0, tankz::Wave w = tankz::kPulse) { tankz::Note n; n.wave = w; n.midi = midi; n.vol = vol; n.delay = delay; n.len = len; n.decay = len * 1.6f; n.release = .05f; n.duty = duty; n.slide = slide; n.slideTime = .05f; n.pan = pan; n.echo = .25f; m_->fx(n); }
    void obey(const Order& o)
    {
        auto& m = *m_; const int a = (int)o.a, b = (int)o.b; const float s = (float)(m.spb() * .25);
        switch (o.what)
        {
        case New: m.set.key = o.song.key; m.set.scale = o.song.scale; m.set.groove = o.song.groove; m.set.tune = o.song.tune; m.set.busy = o.song.busy; m.bpm = o.song.bpm; m.beat = 0; m.step16 = -1; m.playing = true; break;
        case Band: m.playing = a != 0; break;
        case Mood: m.energy = a; m.air = b != 0; break;
        case Turn: m.turnCall(a, o.pan); break; case AimTick: m.aimTick(a, o.pan); break; case PowerTick: m.powerTick(a, o.pan); break; case WeaponTick: m.weaponTick(a, o.pan); break; case Tread: m.tread(a, o.pan); break; case Load: m.load(o.pan); break;
        case Launch: m.launch(a, -1, o.pan); break; case Flight: m.flight(o.a, o.pan, b); break; case Boom: m.boom(a, o.b, o.pan, false); break; case Earth: m.boom(1, 0, o.pan, true); break; case Bounce: m.bounce(a, o.pan); break; case Split: m.split(o.pan); break;
        case Good: m.fanfare(true); break; case Bad: m.fanfare(false); break;
        case Point: note(m.chordTone(3, 1), .07f, 0, .02f, .25f); break; case Ok: m.press(); break; case Back: note(m.chordTone(5, 1), .09f, 0, .04f); note(m.chordTone(3, 1), .09f, .05f, .05f); break;
        case Coin: note(m.chordTone(4, 1) + 12, .10f, 0, .05f); note(m.chordTone(6, 1) + 12, .11f, .06f, .22f); break;
        case Buy: for (int i = 0; i < 5; ++i) note(m.chordTone(3 + i, 1), .11f, .045f * (float)i, i == 4 ? .3f : .05f); break;
        case No: note(m.chordTone(0), .12f, 0, .07f, .5f, 0, 0); note(m.chordTone(0) - 1, .12f, .09f, .12f, .5f); break;
        case Block: note(m.chordTone(4, 1) + 12, .11f, 0, .18f, .12f, 5, o.pan); note(m.chordTone(5, 1) + 12, .07f, .02f, .25f, .12f, 5, o.pan); break;
        case Alarm: for (int i = 0; i < 6; ++i) note(m.chordTone(i & 1 ? 5 : 3, 0), .12f, s * (float)i, s * .8f, .5f, i & 1 ? -3.f : 3.f); break;
        case Dig: for (int i = 0; i < 9; ++i) note(54 + (float)(i % 3) * 5, .13f, .07f * (float)i, .05f, .5f, 8, o.pan, tankz::kNoise); note(m.chordTone(0, -1), .3f, 0, .6f, .5f, 12, o.pan, tankz::kTri); break;
        case Burn: for (int i = 0; i < 7; ++i) note(96 - 3 * (float)i, .10f, .05f * (float)i, .06f, .5f, 0, o.pan, tankz::kNoise); break;
        case Crate: for (int i = 0; i < 4; ++i) note(m.chordTone(3 + i * 2, 0), .12f, .06f * (float)i, .1f, .25f, 0, o.pan); break;
        case Talk: note((a ? 45.f : 64.f) + (float)(b % 5) * 2, .06f, 0, .022f, a ? .12f : .5f); break;
        case Grow: for (int i = 0; i < 10; ++i) note(m.chordTone(i, 0), .13f, .07f * (float)i, i == 9 ? .6f : .07f, .25f); break;
        }
    }
    bool get(Order& o) { const unsigned k = out_.load(std::memory_order_relaxed); if (k == in_.load(std::memory_order_acquire)) return false; o = ring_[k % 128]; out_.store(k + 1, std::memory_order_release); return true; }
    void put(const Order& o) { const unsigned k = in_.load(std::memory_order_relaxed); if (k - out_.load(std::memory_order_acquire) >= 128) return; ring_[k % 128] = o; in_.store(k + 1, std::memory_order_release); }
    std::unique_ptr<tankz::Music> m_; std::array<Order, 128> ring_{}; std::atomic<unsigned> in_{0}, out_{0}; float l_[tankz::kSlice] = {}, r_[tankz::kSlice] = {}; int at_ = tankz::kSlice;
};

} // namespace tz
