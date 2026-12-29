// app.h - Tankz itself: the pages, the battlefield on the screen, the campaign, the garage, settings. Knows nothing about the MPC's hardware:
// main.cpp (MPC) and web.cpp (browser) feed it presses and touches and show what it drew.
// base_ holds what stands still (sky, ground, panels). frame = base_ + what moves. Only squares that changed are put back and sent.
// SPDX-License-Identifier: MIT
#pragma once
#include "audio.h"
#include "canvas.h"
#include "controls.h"
#include "qlinks.h"
#include "game.h"
#include <cstdio>
#include <memory>
#include <sstream>

namespace tz {

class App
{
public:
    Canvas frame; std::array<std::array<bool, TilesY>, TilesX> changed{};     // the picture, and which squares of it are new
    std::array<uint32_t, 16> lights{}; bool quit = false, saveNow = false, flip = false; int padLight = 3;
    Controls controls; std::string report;                    // a line for the log

    App(const Pack& p, Mixer& m, uint32_t seed) : pack_(p), mix_(m), seed_(seed), chance_(seed ^ 0x5bd1e995u)
    {
        small_ = &p.fonts.at("small"); text_ = &p.fonts.at("text"); big_ = &p.fonts.at("big"); head_ = &p.fonts.at("head"); huge_ = &p.fonts.at("huge");
        sparks_.reserve(700); signs_.reserve(40); controls.preset(false); volumes(); go(Title);
    }

    // --- in ---------------------------------------------------------------------------------------------------------
    void key(int code, bool down)
    {
        const int pad = controls.padOf(code); if (pad >= 0) padDown_[(size_t)pad] = down;
        if (down && learn_ >= 0) { if (controls.canUse(code)) learned(code); return; }
        const int a = controls.find(code); if (a < 0) return;
        if (page_ == Play) { held_[(size_t)a] = down; heldFor_ = 0; if (down) act(a); return; }
        if (!down) { if (menuHeld_ == a) menuHeld_ = -1; return; }
        menuHeld_ = a; menuWait_ = .38f; menu(a);
    }
    void knob(int channel, int number, int value)            // the Q-Links (16-31) and the wheel (100) send steps: 1, 2, ... to the right, 127, 126, ... to the left
    {
        if (channel || (number != 100 && (number < 16 || number > 31)) || !value) return;
        if (page_ == Tune && number != 100 && calStep_ < 2) { calTurn(number, value); return; }
        const int d = number == 100 ? std::max(-12, std::min(12, value < 64 ? value : value - 128)) : qlinks_.feed(number, value, now_); if (!d) return;
        if ((knobSum_ > 0) != (d > 0)) knobSum_ = 0;         // what is left of a turn the other way must not eat the first steps
        if (page_ == Tune && number != 100) { calTry_ = std::max(0, std::min(100, calTry_ + d)); repaint_ = true; return; }
        if (page_ == Play)                                   // the four knobs of a column: angle, power, weapon, move
        {
            Unit& u = g_.me(); const int what = number == 100 ? 0 : (number - 16) % 4;
            if (what == 0) g_.aim(u.angle - d * knobWay_, u.power); else if (what == 1) g_.aim(u.angle, u.power + d); else if (what == 2) { if ((knobSum_ += d) >= 3 || knobSum_ <= -3) { g_.swap(knobSum_ > 0 ? 1 : -1); knobSum_ = 0; } } else if (g_.aiming()) { if (push_ * (float)d < 0) push_ = 0; push_ = std::max(-.5f, std::min(.5f, push_ + .05f * (float)d)); }
            hud_ = true; return;
        }
        if (learn_ >= 0 || page_ == Talk) return;
        if ((knobSum_ += d) >= 3 || knobSum_ <= -3 || number == 100) { const bool on = knobSum_ > 0; knobSum_ = 0; if (!buttons_.empty()) { const Button& b = buttons_[(size_t)focus_]; if (b.value && number != 100) change(b.id, on ? 1 : -1); else { focus_ = std::max(0, std::min((int)buttons_.size() - 1, focus_ + (on ? 1 : -1))); mix_.play(Mixer::Point); focused(); } } }
    }
    enum { TouchDown, TouchMove, TouchUp };
    void touch(int what, int x, int y)
    {
        if (page_ != Play)
        {
            if (what != TouchDown) return;
            if (page_ == Talk) { talkOn(); return; }
            for (size_t i = 0; i < buttons_.size(); ++i)
            {
                const Button& b = buttons_[i]; if (x < b.x - 4 || y < b.y - 4 || x >= b.x + b.w + 4 || y >= b.y + b.h + 4) continue;
                if (b.id >= 200 && b.id < 300 && !open(b.id - 200)) { mix_.play(Mixer::No); return; }
                const bool same = focus_ == (int)i; focus_ = (int)i; focused(); if (b.value) change(b.id, x < b.x + b.w * 3 / 4 ? -1 : 1, x < b.x + b.w / 2); else if (b.id >= 200 && b.id < 300 && !same) mix_.play(Mixer::Point); else press(b.id);
                return;
            }
            return;
        }
        if (what == TouchUp) { if (finger_ == OnPanel) held_.fill(false); finger_ = None; hud_ = true; return; }
        if (what == TouchDown)
        {
            finger_ = None; heldFor_ = 0;
            if (x >= 1196 && y < 74) { act(Pause); return; }
            if (x < FieldX)
            {
                finger_ = OnPanel; int a = -1; if (y > 604) a = Fire; else for (int i = 0; i < 4; ++i) if (y >= CellY + i * CellH - 34 && y < CellY + i * CellH + 78) { static const int l[] = { Left, Down, -2, Back2 }, r[] = { Right, Up, Swap, Ahead }; a = x < 100 ? l[i] : r[i]; }
                if (a == -2) { g_.swap(-1); hud_ = true; } else if (a >= 0) { held_[(size_t)a] = true; act(a); } return;
            }
            if (y >= FieldY) finger_ = OnField;
        }
        if (finger_ == OnField && g_.aiming()) { g_.aimAt((float)(x - FieldX), (float)(y - FieldY)); hud_ = true; }
    }

    // --- once a picture ---------------------------------------------------------------------------------------------
    void advance(float dt)
    {
        dt = std::max(0.f, std::min(.1f, dt)); now_ += dt; pageT_ += dt;
        if (menuHeld_ >= 0 && menuHeld_ <= Down && page_ != Play && (menuWait_ -= dt) <= 0) { menuWait_ = .12f; menu(menuHeld_); }
        if (learn_ >= 0 && now_ > learnEnd_) { learn_ = -1; go(Keys, true); }
        if (page_ == Tune) calWait();
        if (page_ == Play) play(dt); else if (page_ == Talk) talking(dt); else if (page_ == Map) mapMove(dt); else if (page_ == Ended && counted_ < earned_) { const int was = counted_; counted_ = std::min(earned_, counted_ + std::max(1, (int)((float)earned_ * dt * .9f))); if (counted_ / 12 != was / 12 || counted_ == earned_) mix_.play(Mixer::Coin); repaint_ = true; }
        for (auto& s : sparks_) { s.life -= dt; s.vy += 620 * dt * s.heavy; s.x += s.vx * dt; s.y += s.vy * dt; if (s.kind == Clod && page_ == Play && s.y - FieldY > g_.groundY(s.x - FieldX) + 4) s.life = 0; }
        sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(), [](const Spark& s) { return s.life <= 0; }), sparks_.end());
        for (auto& p : signs_) p.t += dt;
        signs_.erase(std::remove_if(signs_.begin(), signs_.end(), [](const Sign& s) { return s.t > s.last; }), signs_.end());
        for (auto& b : bangs_) b.t += dt;
        bangs_.erase(std::remove_if(bangs_.begin(), bangs_.end(), [](const Bang& b) { return b.t >= b.last; }), bangs_.end());
        wave_ += dt; if (tierUp_ > 0) tierUp_ -= dt; if (glare_ > 0) glare_ -= dt * 5;
        draw(); shineOnPads();
    }

    std::string save() const
    {
        std::ostringstream o; o << "tankz 1\nquiet 1\nmusic " << music_ << "\neffects " << effects_ << "\nlights " << padLight << "\nturned " << flip << "\nknob " << knobWay_ << "\nqlinks " << qlinks_.way << " " << qlinks_.left << "\nfast " << fast_ << "\nreached " << reached_ << "\ncoins " << coins_ << "\npaint " << load_.paint << "\nwave " << bestWave_ << "\nintro " << intro_ << "\nbinds\n";
        for (auto& e : controls.to) o << "bind " << e.first << " " << e.second << "\n";
        for (int t = 0; t < Tracks; ++t) o << "level " << t << " " << load_.level[(size_t)t] << "\n";
        for (int w = 2; w < Weapons; ++w) if (load_.owns[(size_t)w]) o << "own " << w << "\n";
        for (int l = 0; l < Levels; ++l) if (stars_[(size_t)l]) o << "stars " << l << " " << stars_[(size_t)l] << "\n";
        return o.str();
    }
    void load(const std::string& s)
    {
        std::istringstream lines(s); std::string l; const auto in = [](long v, int lo, int hi) { return (int)std::max((long)lo, std::min((long)hi, v)); };
        if (!std::getline(lines, l) || l.compare(0, 7, "tankz 1")) return;
        bool quiet = false;                                   // saves from before the quieter start have no "quiet" line
        while (std::getline(lines, l))
        {
            std::istringstream w(l); std::string k; long a = 0, b = 0; w >> k; const bool any = (bool)(w >> a); w >> b;
            if (k == "quiet") quiet = true;
            if (k == "binds") controls.to.clear();
            if (!any) continue;
            if (k == "music") music_ = in(a, 0, 10); else if (k == "effects") effects_ = in(a, 0, 10); else if (k == "lights") padLight = in(a, 0, 4); else if (k == "turned") flip = a != 0; else if (k == "knob") knobWay_ = a < 0 ? -1 : 1; else if (k == "qlinks") { qlinks_ = QLinks(); qlinks_.way = in(a, 0, QLinks::Ways - 1); qlinks_.left = b ? in(b, 60, 250) : 100; } else if (k == "fast") fast_ = a != 0;
            else if (k == "reached") reached_ = in(a, 0, Levels); else if (k == "coins") coins_ = in(a, 0, 999999); else if (k == "paint") load_.paint = in(a, 0, Paints - 1); else if (k == "wave") bestWave_ = in(a, 0, 999); else if (k == "intro") intro_ = a != 0;
            else if (k == "bind" && a >= 0 && a < 2048 && b >= 0 && b < Actions) controls.to[(int)a] = (int)b;
            else if (k == "level" && a >= 0 && a < Tracks) load_.level[(size_t)a] = in(b, 0, track((int)a).most); else if (k == "own" && a >= 0 && a < Weapons) load_.owns[(size_t)a] = true; else if (k == "stars" && a >= 0 && a < Levels) stars_[(size_t)a] = in(b, 0, 3);
        }
        level_ = std::min(Levels - 1, reached_); place(level_); if (!quiet) { music_ = std::min(music_, 3); effects_ = std::min(effects_, 3); }
        volumes(); go(Title);
    }
    // for the tests and the pictures
    void show(const std::string& p) { if (p == "title") go(Title); else if (p == "map") go(Map); else if (p == "garage") go(Garage); else if (p == "settings") go(Settings); else if (p == "keys") go(Keys); else if (p == "leave") go(Leave); else if (p == "erase") go(Erase); else if (p == "end") go(End); else if (p == "tune") go(Tune); else if (p == "pause") act(Pause); else if (p == "learn") press(100 + Fire); }
    void begin(Game::Mode m, int level) { mode_ = m; level_ = level; begin(); }
    void talk(int level, bool after) { startTalk(story(level, after), Map, level); }
    void give(int coins, int reached) { coins_ = coins; reached_ = reached; level_ = std::min(Levels - 1, reached); place(level_); }
    Loadout& loadout() { return load_; }
    int coins() const { return coins_; }
    int reached() const { return reached_; }
    Game& game() { return g_; }
    bool playing() const { return page_ == Play; }
    std::string pageName() const { static const char* n[] = { "title", "map", "talk", "play", "paused", "ended", "garage", "settings", "keys", "leave", "erase", "end", "tune" }; return n[page_]; }

private:
    enum Page { Title, Map, Talk, Play, Paused, Ended, Garage, Settings, Keys, Leave, Erase, End, Tune };
    enum Id { ToCampaign = 1, ToEndless, ToDuel, ToSettings, ToLeave, Back, Resume, Again, ToMap, ToGarage, ToKeys, ToTitle, Next, Start, Music, Effects, Lamps, Flip, KnobWay, Quick, LeaveNow, HandLeft, HandRight, ClearIt, Cancel, ToErase, EraseNow, ToTune, TuneAgain };      // 100.. an action, 200.. a mission, 300.. an upgrade, 320.. a weapon, 340.. a paint
    enum Finger { None, OnField, OnPanel };
    enum SparkKind { Glow, Clod, Smoke };
    struct Button { int x, y, w, h, id; std::string label, state; bool value = false; char look = 'g'; };
    struct Spark { float x, y, vx, vy, life, all, heavy; int size; uint32_t colour; int kind; };
    struct Sign { std::string s; int x, y; uint32_t colour; int size; float t = 0, last = 1.3f; };       // size 0 small, 1 big, 2 head, 3 huge
    struct Bang { float x, y, t, last; int size; };
    static constexpr uint32_t Ink = 0xfff6e2, Soft = 0xc4c4b0, Dark = 0x14161a, Gold = 0xffd04a, Orange = 0xffa838;
    static constexpr int Paints = 5, FieldX = 200, FieldY = 64, CellY = 85, CellH = 134;

    const Picture& pic(const std::string& n) const { return pack_.pictures.at(n); }
    void volumes() { mix_.music.store((float)(music_ * music_) / 100 * 1.4f); mix_.effects.store((float)(effects_ * effects_) / 100 * 1.25f); }
    bool open(int l) const { return l <= reached_ && l < Levels; }
    static bool bossLevel(int l) { return l % PerWorld == PerWorld - 1; }
    static std::string number(long v) { std::string s = std::to_string(v); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ","); return s; }

    // --- pages ------------------------------------------------------------------------------------------------------
    void go(Page p, bool stay = false)
    {
        const int keep = focus_; const Page was = page_; page_ = p; buttons_.clear(); repaint_ = true; learn_ = stay ? learn_ : -1; menuHeld_ = -1; held_.fill(false); finger_ = None; focus_ = 0; push_ = 0; if (!stay) pageT_ = 0;
        const auto add = [&](int x, int y, int w, int h, int id, const std::string& l, char look = 'g') { buttons_.push_back({ x, y, w, h, id, l, "", false, look }); };
        const auto val = [&](int x, int y, int w, int h, int id, const std::string& l) { buttons_.push_back({ x, y, w, h, id, l, valueOf(id), true, 's' }); };
        switch (p)
        {
        case Title: add(430, 400, 420, 100, ToCampaign, reached_ || intro_ ? "CONTINUE" : "CAMPAIGN", 'o'); add(430, 512, 204, 84, ToEndless, "Endless"); add(646, 512, 204, 84, ToDuel, "2 players"); add(430, 608, 204, 84, ToSettings, "Settings", 's'); add(646, 608, 204, 84, ToLeave, "Quit", 's'); tune(-1); break;
        case Map:
            for (int l = 0; l < Levels; ++l) { const Place n = node(l); add(n.x - 26, n.y - 24, 52, 48, 200 + l, ""); }
            add(20, 708, 170, 80, ToTitle, "Back", 's'); add(810, 708, 214, 80, ToGarage, "Garage"); add(1036, 708, 224, 80, Start, "START", 'o'); focus_ = level_; tune(-1); break;
        case Talk: case Play: break;
        case Paused: add(420, 230, 440, 88, Resume, "Continue", 'o'); add(420, 330, 440, 88, Again, "Start again"); add(420, 430, 440, 88, ToSettings, "Settings", 's'); add(420, 530, 440, 88, mode_ == Game::Mission ? ToMap : ToTitle, mode_ == Game::Mission ? "Map" : "Main menu", 's'); break;
        case Ended:
            if (mode_ == Game::Mission) { add(400, 640, 236, 90, Again, "Again", 's'); if (g_.won) add(648, 640, 236, 90, Next, "Next", 'o'); else add(648, 640, 236, 90, ToGarage, "Garage", 'o'); focus_ = 1; }
            else { add(400, 640, 236, 90, ToTitle, "Menu", 's'); add(648, 640, 236, 90, Again, "Again", 'o'); focus_ = 1; } break;
        case Garage:
            for (int t = 0; t < Tracks; ++t) add(470, 100 + t * 98, 390, 90, 300 + t, track(t).name, 's');
            for (int w = 2; w < Weapons; ++w) add(880 + (w % 2) * 192, 100 + (w / 2 - 1) * 147, 184, 139, 320 + w, weapon(w).name, 's');
            for (int k = 0; k < Paints; ++k) add(46 + k * 80, 520, 70, 62, 340 + k, "", 's');
            add(20, 708, 200, 80, Back, "Back", 's'); add(236, 708, 214, 80, ToMap, "Map", 'o'); break;
        case Settings:
            add(80, 140, 540, 92, ToKeys, "Controls", 'o'); val(80, 246, 540, 92, Music, "Music"); val(80, 352, 540, 92, Effects, "Effects"); val(80, 458, 540, 92, Quick, "Enemy turns");
            val(660, 140, 540, 92, Lamps, "Pad lights"); val(660, 246, 540, 92, KnobWay, "Angle knob"); val(660, 352, 540, 92, Flip, "Turn picture"); add(660, 458, 540, 92, ToErase, "New campaign", 's'); add(80, 690, 240, 86, Back, "Back", 's'); add(340, 690, 320, 86, ToTune, "Q-Link setup", 's'); add(680, 690, 360, 86, ToLeave, "Exit to MPC", 'o'); break;
        case Keys:
            for (int a = 0; a < Actions; ++a) add(600, 100 + a * 64, 600, 60, 100 + a, actionName(a), 's');
            if (learn_ >= 0) { add(600, 700, 290, 76, ClearIt, "Clear"); add(910, 700, 290, 76, Cancel, "Cancel", 's'); } else { add(80, 700, 200, 76, Back, "Back", 's'); add(600, 700, 290, 76, HandLeft, "Aim: left hand"); add(910, 700, 290, 76, HandRight, "Aim: right hand"); }
            break;
        case Leave: add(420, 440, 440, 92, LeaveNow, "Back to the MPC", 'o'); add(420, 546, 440, 92, Back, "Stay", 's'); focus_ = 1; leaveFrom_ = was == Settings ? Settings : Title; break;
        case Tune: add(420, 620, 210, 84, Back, "Back", 's'); add(650, 620, 210, 84, TuneAgain, "Again", 's'); if (was != Tune) calStart(); break;
        case Erase: add(420, 440, 440, 92, EraseNow, "Erase and start", 'r'); add(420, 546, 440, 92, ToSettings, "Keep it", 's'); focus_ = 1; break;
        case End: add(490, 690, 300, 90, ToTitle, "The end", 'o'); mix_.play(Mixer::Good); break;
        }
        if (stay || (was == p && p != Play)) focus_ = std::min(keep, (int)buttons_.size() - 1);
        if (p != Play && was == Play) signs_.clear();
        if (p != was && !(was == Play && p == Ended)) { sparks_.clear(); if (p != Paused && !(was == Paused && p == Play)) bangs_.clear(); }
    }
    std::string valueOf(int id) const
    {
        switch (id) { case Music: return music_ ? std::to_string(music_) : "Off"; case Effects: return effects_ ? std::to_string(effects_) : "Off"; case Flip: return flip ? "On" : "Off"; case Lamps: return padLight ? std::to_string(padLight) : "Off"; case KnobWay: return knobWay_ > 0 ? "Normal" : "Reversed"; case Quick: return fast_ ? "Fast" : "Normal"; }
        return "";
    }
    void change(int id, int d, bool label = false)
    {
        if (label) d = 1;                                    // a touch on the name goes on to the next one, and round
        const auto turn = [&](int& v, int lo, int hi) { v += d; if (v > hi) v = label ? lo : hi; if (v < lo) v = lo; };
        switch (id) { case Music: turn(music_, 0, 10); break; case Effects: turn(effects_, 0, 10); break; case Flip: flip = !flip; break; case Lamps: turn(padLight, 0, 4); break; case KnobWay: knobWay_ = -knobWay_; break; case Quick: fast_ = !fast_; break; }
        volumes(); mix_.play(Mixer::Point); saveNow = true; for (auto& b : buttons_) if (b.value) b.state = valueOf(b.id);
        repaint_ = true;
    }
    void focused() { if (page_ == Map && focus_ < Levels && open(focus_)) { level_ = focus_; repaint_ = true; } if (page_ == Garage) repaint_ = true; }
    void press(int id)
    {
        if (id >= 340) { load_.paint = id - 340; saveNow = true; mix_.play(Mixer::Ok); repaint_ = true; return; }
        if (id >= 300) { buy(id); return; }
        if (id >= 200) { if (!open(id - 200)) { mix_.play(Mixer::No); return; } level_ = id - 200; press(Start); return; }
        if (id >= 100) { learn_ = id - 100; focus_ = learn_; learnEnd_ = now_ + 10; mix_.play(Mixer::Ok); go(Keys, true); return; }
        mix_.play(id == Back || id == ToTitle || id == Cancel ? Mixer::Back : Mixer::Ok);
        switch (id)
        {
        case ToCampaign: mode_ = Game::Mission; if (!intro_) { intro_ = true; saveNow = true; startTalk(story(0, false), Map, 0); } else go(Map); break;
        case ToEndless: mode_ = Game::Endless; begin(); break; case ToDuel: mode_ = Game::Duel; duel_ = {}; begin(); break;
        case ToMap: mode_ = Game::Mission; go(Map); break; case ToGarage: garageFrom_ = page_; go(Garage); break; case ToSettings: if (page_ == Paused) fromPause_ = true; else if (page_ == Title) fromPause_ = false; go(Settings); break; case ToLeave: go(Leave); break; case Back: back(); break;
        case Start: if (level_ && level_ == reached_ && !story(level_, false).empty()) startTalk(story(level_, false), Play, level_); else begin(); break;
        case Again: begin(); break; case Resume: mix_.band(true); go(Play); break; case ToKeys: go(Keys); break; case ToTune: go(Tune); break; case TuneAgain: calStart(); break; case ToTitle: go(Title); break; case LeaveNow: quit = true; break;
        case Next: if (first_ && !story(g_.level, true).empty()) startTalk(story(g_.level, true), g_.level == Levels - 1 ? End : Map, g_.level); else go(Map); break;
        case ToErase: go(Erase); break; case EraseNow: reached_ = coins_ = level_ = 0; stars_ = {}; intro_ = false; { const int p = load_.paint; load_ = {}; load_.paint = p; } place(0); saveNow = true; go(Title); break;
        case HandLeft: controls.preset(false); saveNow = true; go(Keys, true); break; case HandRight: controls.preset(true); saveNow = true; go(Keys, true); break;
        case ClearIt: controls.clear(learn_); saveNow = true; learn_ = -1; go(Keys, true); break; case Cancel: learn_ = -1; go(Keys, true); break;
        }
    }
    void back()
    {
        switch (page_) { case Map: case End: go(Title); break; case Leave: go(leaveFrom_); break; case Tune: go(Settings); break; case Garage: go(Map); break; case Keys: case Erase: go(Settings); break; case Settings: if (fromPause_) { fromPause_ = false; go(Paused); } else go(Title); break; case Paused: press(Resume); break; case Ended: go(mode_ == Game::Mission ? Map : Title); break; case Talk: talkEnd(); break; default: go(Leave); }
    }
    // Q-Link setup: a whole turn to the left, a whole turn to the right, then a number to try them with
    void calStart() { calStep_ = 0; calKnob_ = -1; calTry_ = 50; calBad_ = false; for (auto& c : cal_) c.clear(); repaint_ = true; }
    void calTurn(int number, int value)
    {
        if (calKnob_ < 0) calKnob_ = number;
        auto& c = cal_[(size_t)calStep_]; if (number != calKnob_ || c.size() >= 600) return;
        c.push_back({ value, now_ }); repaint_ = true;
    }
    void calWait()                                           // the hand is off the knob: on to the next step
    {
        if (calStep_ > 1 || cal_[(size_t)calStep_].size() < 5 || now_ - cal_[(size_t)calStep_].back().t < 1) return;
        ++calStep_; repaint_ = true; if (calStep_ < 2) { mix_.play(Mixer::Ok); return; }
        calBad_ = !qlinks_.learn(cal_[0], cal_[1]); mix_.play(calBad_ ? Mixer::No : Mixer::Buy); if (!calBad_) saveNow = true;
        std::ostringstream o; o << "Q-Link setup, knob " << calKnob_ << (calBad_ ? ": not clear" : ": learned") << ", way " << qlinks_.way << ", left " << qlinks_.left << "%";
        for (int k = 0; k < 2; ++k) { std::map<int, int> n; for (auto& e : cal_[(size_t)k]) ++n[e.value]; o << (k ? "; right" : "; left"); for (auto& e : n) o << " " << e.first << "x" << e.second; }
        report = o.str();
    }
    void buy(int id)
    {
        const bool gun = id >= 320; const int k = gun ? id - 320 : id - 300, price = gun ? weapon(k).price : priceOf(k, load_.level[(size_t)k]); const bool full = gun ? (bool)load_.owns[(size_t)k] : load_.level[(size_t)k] >= track(k).most;
        if (full || coins_ < price) { mix_.play(Mixer::No); if (!full) note("Not enough coins"); return; }
        const int was = load_.tier(); coins_ -= price; if (gun) load_.owns[(size_t)k] = true; else ++load_.level[(size_t)k]; saveNow = true; repaint_ = true; const Button& b = buttons_[(size_t)focus_]; burst((float)(b.x + b.w / 2), (float)(b.y + b.h / 2), Gold, 26, 300);
        if (load_.tier() != was) { mix_.play(Mixer::Grow); tierUp_ = 2.6f; note("NEW TANK!"); burst(240, 320, 0xffffff, 60, 520); burst(240, 320, Gold, 60, 420); } else mix_.play(Mixer::Buy);
    }
    void note(const std::string& s) { signs_.clear(); signs_.push_back({ s, 235, 476, Gold, 1, 0, 1.6f }); }
    void learned(int code) { controls.assign(code, learn_); mix_.play(Mixer::Buy); saveNow = true; const int a = learn_; learn_ = -1; go(Keys, true); focus_ = a; burst(900, (float)(130 + a * 64), ActionColour[(size_t)a], 26, 260); }
    void menu(int a)
    {
        if (page_ == Talk) { if (a == Pause) talkEnd(); else if (a == Fire) talkOn(); return; }
        if (a == Pause) { mix_.play(Mixer::Back); back(); return; }
        if (buttons_.empty()) return;
        const Button b = buttons_[(size_t)focus_];
        if (a == Fire) { if (b.value) change(b.id, 1, true); else press(b.id); return; }
        if (b.value && (a == Left || a == Right)) { change(b.id, a == Left ? -1 : 1); return; }
        if (page_ == Map && b.id >= 200 && (a == Left || a == Right || a == Up)) { const int l = std::max(0, std::min(std::min(Levels - 1, reached_), level_ + (a == Left ? -1 : 1))); if (l != level_) { focus_ = l; focused(); mix_.play(Mixer::Point); } return; }
        const int n = (int)buttons_.size(); int to = focus_;
        if (page_ == Map && a == Down && b.id >= 200) to = n - 1; else if (page_ == Map && a == Up) to = level_;
        else
        {
            int nearest = 1 << 30; const int dx = a == Left ? -1 : a == Right ? 1 : 0, dy = a == Up ? -1 : a == Down ? 1 : 0, cx = b.x + b.w / 2, cy = b.y + b.h / 2; if (!dx && !dy) return;
            for (int i = 0; i < n; ++i) { const Button& o = buttons_[(size_t)i]; if (page_ == Map && o.id >= 200) continue; const int ox = o.x + o.w / 2 - cx, oy = o.y + o.h / 2 - cy, along = ox * dx + oy * dy, side = std::abs(ox * dy) + std::abs(oy * dx); if (i != focus_ && along > 20 && along + 2 * side < nearest) { nearest = along + 2 * side; to = i; } }
        }
        if (to != focus_) { focus_ = to; mix_.play(Mixer::Point); focused(); }
    }

    // --- the story --------------------------------------------------------------------------------------------------
    void startTalk(const std::vector<Line>& l, Page then, int lev) { lines_ = l; line_ = 0; typed_ = 0; then_ = then; talkLevel_ = lev; if (lines_.empty()) { talkEnd(); return; } go(Talk); if (lines_[0].who) { Song s; s.key = 0; s.scale = 6; s.groove = 3; s.bpm = 92; s.tune = 5; mix_.song(s); mix_.mood(1, false); tuneNow_ = -2; } }
    void talking(float dt) { const std::string s = lines_[(size_t)line_].s; const int was = (int)typed_; typed_ = std::min((float)s.size(), typed_ + dt * 42); if ((int)typed_ != was) { if ((int)typed_ % 3 == 0 && s[(size_t)std::min<int>((int)s.size() - 1, (int)typed_)] != ' ') mix_.play(Mixer::Talk, lines_[(size_t)line_].who == 0 ? 0 : 1, (float)chance_.below(5)); } }
    void talkOn() { if (typed_ < (float)std::string(lines_[(size_t)line_].s).size()) { typed_ = 999; return; } mix_.play(Mixer::Point); if (++line_ >= (int)lines_.size()) talkEnd(); else { typed_ = 0; repaint_ = true; } }
    void talkEnd() { if (then_ == Play) begin(); else go(then_); }

    // --- the map ----------------------------------------------------------------------------------------------------
    void place(int l) { tankAt_ = (float)l; }
    void mapMove(float dt) { const float d = (float)level_ - tankAt_; if (std::fabs(d) < .001f) return; tankAt_ += std::max(-dt * std::max(2.2f, std::fabs(d) * 3), std::min(dt * std::max(2.2f, std::fabs(d) * 3), d)); if (chance_.below(3) == 0) sparks_.push_back({ mapX() - 8, mapY() + 8, (float)(chance_.below(30) - 15), -20, .5f, .5f, 0, 12, 0xe0d0b0, Smoke }); }
    float mapX() const { const int i = std::min(Levels - 1, (int)tankAt_), j = std::min(Levels - 1, i + 1); const float f = tankAt_ - (float)i; return (float)node(i).x * (1 - f) + (float)node(j).x * f; }
    float mapY() const { const int i = std::min(Levels - 1, (int)tankAt_), j = std::min(Levels - 1, i + 1); const float f = tankAt_ - (float)i; return (float)node(i).y * (1 - f) + (float)node(j).y * f; }

    // --- playing ----------------------------------------------------------------------------------------------------
    void tune(int w, bool boss = false)
    {
        const int id = w * 2 + boss; if (id == tuneNow_) return;
        tuneNow_ = id; Song s; if (w < 0) { s.key = 9; s.scale = 2; s.groove = 1; s.bpm = 112; s.tune = 7; s.busy = .4f; } else { const WorldInfo& i = tz::world(w); s.key = i.key; s.scale = boss ? 6 : i.scale; s.groove = boss ? 4 : i.groove; s.bpm = i.bpm + (boss ? 16 : 0); s.tune = i.tune + (boss ? 100 : 0); s.busy = boss ? .9f : .55f; }
        bpm_ = s.bpm; mix_.song(s); mix_.mood(1, false); energy_ = 1; air_ = false;
    }
    void begin()
    {
        seed_ = seed_ * 1664525u + 1013904223u + (uint32_t)(now_ * 1000); if (mode_ == Game::Duel) { Loadout l; l.owns.fill(true); l.level = { 2, 1, 2, 2, 0, 0 }; l.paint = load_.paint; g_.start(mode_, 0, l, seed_ >> 3, (int)((seed_ >> 9) % Worlds)); } else g_.start(mode_, level_, load_, seed_ >> 3);
        sparks_.clear(); signs_.clear(); bangs_.clear(); steps_ = 0; slow_ = 1; wait_ = 0; glare_ = 0; go(Play); opening(); saveNow = true;
    }
    void opening()
    {
        const bool boss = g_.boss() != nullptr; mix_.band(true); tune(g_.world, boss); if (boss) mix_.play(Mixer::Alarm);
        const std::string n = mode_ == Game::Endless ? "WAVE " + std::to_string(g_.wave) : mode_ == Game::Duel ? world(g_.world).name : level(g_.level).name; say(n, FieldW / 2, 230, boss ? 0xff5040 : Gold, 2, 2.6f); if (boss) say("BOSS", FieldW / 2, 170, Ink, 1, 2.6f); else if (mode_ == Game::Mission) say("Mission " + std::to_string(g_.level + 1), FieldW / 2, 176, Ink, 1, 2.6f);
        if (mode_ == Game::Mission) say(level(g_.level).tells, FieldW / 2, 306, Ink, 4, 4.6f);
    }
    void act(int a)
    {
        hud_ = true; if (a == Pause) { if (g_.phase != Game::Over) { mix_.play(Mixer::Back); mix_.band(false); go(Paused); } return; }
        Unit& u = g_.me(); if (a == Left) g_.aim(u.angle + 1, u.power); if (a == Right) g_.aim(u.angle - 1, u.power); if (a == Up) g_.aim(u.angle, u.power + 1); if (a == Down) g_.aim(u.angle, u.power - 1); if (a == Swap) g_.swap(1); if (a == Fire) g_.fire();
    }
    void say(const std::string& s, float x, float y, uint32_t c, int size, float last = 1.3f) { const Font& f = fontOf(size); const int w = Canvas::wide(f, s) / 2 + 8; if (signs_.size() < 36) signs_.push_back({ s, std::max(FieldX + w, std::min(ScreenW - w, FieldX + (int)x)), std::max(FieldY + 8, FieldY + (int)y), c, size, 0, last }); }
    const Font& fontOf(int s) const { return s == 0 ? *small_ : s == 1 ? *big_ : s == 2 ? *head_ : s == 4 ? *text_ : *huge_; }
    void burst(float x, float y, uint32_t c, int n, float v, int kind = Glow) { for (int i = 0; i < n && sparks_.size() < 560; ++i) { const float a = kind == Clod ? -Pi * chance_.unit() : 2 * Pi * chance_.unit(), q = v * (.25f + .77f * chance_.unit()), l = .35f + .55f * chance_.unit(); sparks_.push_back({ x, y, q * std::cos(a), q * std::sin(a) - v * .3f, l * (kind == Clod ? 2 : 1), l, 1, kind == Clod ? 2 + chance_.below(5) : chance_.below(3) == 0 ? 40 : 16, c, kind }); } }
    void play(float dt)
    {
        if (g_.phase == Game::Over) { wait_ += dt; const float need = g_.won ? 1.9f : 2.2f; if (wait_ > need) { if (mode_ == Game::Endless && g_.won) { wait_ = 0; g_.nextWave(); bestWave_ = std::max(bestWave_, g_.wave); repaint_ = true; opening(); } else { finish(); return; } } }
        heldFor_ += dt; const auto held = [&](int a) { return held_[(size_t)a]; };
        if (heldFor_ > .3f && g_.phase != Game::Over) { hold_ += dt * std::min(46.f, 9 + (heldFor_ - .3f) * 22); const int n = (int)hold_; hold_ -= (float)n; if (n) { Unit& u = g_.me(); const int da = (held(Left) - held(Right)) * n, dp = (held(Up) - held(Down)) * n; if (da || dp) { g_.aim(u.angle + da, u.power + dp); hud_ = true; } } }
        const bool enemy = !g_.human() && g_.phase != Game::Over && g_.phase != Game::Deal; float want = 1; if (enemy && (held(Fire) || (fast_ && g_.phase != Game::Flight))) want = 2.4f; if (finale_ > 0) { finale_ -= dt; want = .3f; }
        slow_ += (want - slow_) * std::min(1.f, dt * 12); const double spb = 60.0 / bpm_;
        if (std::fabs(slow_ - 1) < .05f) { const double heard = mix_.beats.load() / 256.0; if (heard > 1) beat_ += std::remainder(heard - beat_, 1.0) * std::min(1.0, dt * 2.0); }        // lean on what is heard
        steps_ += dt * Hz * slow_; int drive = held(Ahead) - held(Back2);
        while (steps_ >= 1)
        {
            steps_ -= 1; beat_ += 1.0 / Hz / spb; const long s = (long)(beat_ * 4); g_.newStep = s != s16_; s16_ = s; g_.step16 = s; g_.beat = beat_; g_.spb = spb;
            int d = drive; if (!d && std::fabs(push_) > .001f) { d = push_ > 0 ? 1 : -1; push_ -= (float)d / Hz; if (push_ * (float)d < 0) push_ = 0; } if (d) { g_.drive(1.f / Hz, d); hud_ = true; }
            g_.step(1.f / Hz); for (auto& e : g_.events) happened(e); g_.events.clear();
        }
        const int foes = g_.foesLeft(); const float low = g_.units[0].hp / g_.units[0].most; const int en = g_.phase == Game::Over ? 1 : g_.boss() || low < .3f ? 3 : g_.round > 3 || foes > 2 ? 2 : 1; const bool air = g_.phase == Game::Flight; if (en != energy_ || air != air_) { energy_ = en; air_ = air; mix_.mood(en, air); }
        if (g_.message != shown_ || g_.turn != turnShown_) { shown_ = g_.message; turnShown_ = g_.turn; hud_ = true; }
        weather();
        for (auto& u : g_.units) if (u.dead && !u.info().flies && chance_.below(9) == 0) smoke((float)FieldX + u.x, (float)FieldY + u.y - 26, 0x302c34);
        for (auto& u : g_.units) if (!u.dead && u.hp < u.most * .35f && chance_.below(16) == 0) smoke((float)FieldX + u.x, (float)FieldY + g_.middleY(u) - 14, 0x504c54);
        for (auto& b : g_.bombs) if (b.on && b.y > 0) { const float x = FieldX + b.x, y = FieldY + b.y; if (b.kind == wSeeker || b.stage == 9) sparks_.push_back({ x, y, 0, 0, .3f, .3f, 0, 16, 0xff8020, Glow }); if (chance_.below(2)) smoke(x, y, 0x8c8890); }
    }
    void smoke(float x, float y, uint32_t c) { if (sparks_.size() < 420) sparks_.push_back({ x + (float)(chance_.below(8) - 4), y, (float)(chance_.below(16) - 8) + (float)g_.wind * 4, -(float)(16 + chance_.below(26)), 1.1f, 1.1f, 0, 12, c, Smoke }); }
    void weather()
    {
        if (sparks_.size() > 300) return;
        const float x = (float)(FieldX + chance_.below(FieldW)), wind = (float)g_.wind * 14; const auto add = [&](float y, float vx, float vy, float l, uint32_t c, int s) { sparks_.push_back({ x, y, vx, vy, l, l, 0, s, c, Glow }); };
        switch (g_.world)
        {
        case 0: if (chance_.below(16) == 0) add((float)(FieldY + 380 + chance_.below(200)), (float)(chance_.below(30) - 15), -(float)chance_.below(14), 3, 0xb8ff60, 10); break;
        case 1: if (chance_.below(7) == 0) add((float)(FieldY + 200 + chance_.below(330)), 40 + wind * 2, (float)(chance_.below(12) - 6), 2.4f, 0xc07830, 8); break;
        case 2: if (chance_.below(3) == 0) add((float)FieldY, wind * 1.3f + (float)(chance_.below(20) - 10), 70 + (float)chance_.below(70), 5, 0xd8ecff, 7); break;
        case 3: if (chance_.below(4) == 0) add((float)(ScreenH - 90 - chance_.below(60)), wind + (float)(chance_.below(30) - 15), -(float)(40 + chance_.below(70)), 3.2f, 0xff6818, 8); break;
        default: if (chance_.below(26) == 0) add((float)(FieldY + chance_.below(260)), 0, 0, 1.4f, 0xc8d4ff, 12);
        }
    }
    void happened(const Event& e)
    {
        const float x = e.x + FieldX, y = e.y + FieldY, pan = std::max(-.7f, std::min(.7f, (e.x - FieldW / 2) / FieldW * 1.3f)); char t[64]; const int a = (int)e.a; const uint32_t dirt = world(g_.world).dirt, turf = world(g_.world).turf; hud_ = true;
        switch (e.kind)
        {
        case Event::Turn: mix_.play(Mixer::Turn, a ? 1.f : 0.f, 0, pan); if (g_.human()) { turnT_ = now_; if (mode_ == Game::Duel) say(a ? "PLAYER 2" : "PLAYER 1", FieldW / 2, 250, a ? 0x80b8ff : 0xffa090, 2, 1.1f); } break;
        case Event::AimTick: mix_.play(Mixer::AimTick, e.a, 0, pan); break; case Event::PowerTick: mix_.play(Mixer::PowerTick, e.a, 0, pan); break; case Event::WeaponTick: mix_.play(Mixer::WeaponTick, e.a, 0, pan); break;
        case Event::Tread: mix_.play(Mixer::Tread, (float)(a & 1), 0, pan); smoke(x, y - 2, dirt); break; case Event::Load: mix_.play(Mixer::Load, 0, 0, pan); break;
        case Event::Launch: mix_.play(Mixer::Launch, e.a, 0, pan); burst(x, y, 0xffb050, 14, 260); for (int i = 0; i < 6; ++i) smoke(x, y, 0xb8b0a8); bangs_.push_back({ x, y, 0, .22f, 0 }); break;
        case Event::Flight: mix_.play(Mixer::Flight, e.a, e.b, pan); break;
        case Event::Boom: mix_.play(Mixer::Boom, e.a, e.b, pan); bangs_.push_back({ x, y, 0, a == 0 ? .5f : a == 1 ? .7f : a == 2 ? .95f : 1.3f, a }); burst(x, y, 0xffa030, 14 + 12 * a, 300 + 110.f * e.a); burst(x, y, dirt, 12 + 10 * a, 330 + 60.f * e.a, Clod); burst(x, y, turf, 4 + 4 * a, 300 + 60.f * e.a, Clod); if (a >= 2) glare_ = 1; wave_ = 0; waveColour_ = 0xff7820; break;
        case Event::Earth: mix_.play(Mixer::Earth, 0, 0, pan); burst(x, y, dirt, 40, 300, Clod); break; case Event::Bounce: mix_.play(Mixer::Bounce, e.a, 0, pan); burst(x, y, dirt, 6, 160, Clod); break; case Event::Split: mix_.play(Mixer::Split, 0, 0, pan); burst(x, y, 0xffffff, 12, 200); break;
        case Event::Hurt: std::snprintf(t, sizeof t, "-%d", a); say(t, e.x, e.y - 58, (int)e.b == 0 || mode_ == Game::Duel ? 0xff7060 : Gold, a >= 40 ? 2 : 1, 1.2f); if ((int)e.b == 0) { wave_ = 0; waveColour_ = 0xff1020; } break;
        case Event::Block: mix_.play(Mixer::Block, 0, 0, pan); if (!a) { burst(x, y, 0x60c8ff, 16, 240); say("BLOCKED", e.x, e.y - 90, 0x90dcff, 0, 1.f); } else say("SHIELD UP", e.x, e.y - 110, 0x90dcff, 1, 1.2f); break;
        case Event::Kill: { const Unit& u = g_.units[(size_t)a]; if (e.b > 0) { mix_.play(Mixer::Coin); std::snprintf(t, sizeof t, "+%d", (int)e.b); say(t, e.x, e.y - 100, Gold, 2, 1.7f); burst(x, y, Gold, 24, 420); } if (u.side == 1 && g_.foesLeft() == 0) finale_ = .7f; glare_ = 1; break; }
        case Event::CrateDrop: mix_.play(Mixer::Point); say("Supply drop!", e.x, 40, Ink, 0, 1.6f); break;
        case Event::CrateGot: mix_.play(Mixer::Crate, 0, 0, pan); burst(x, y - 14, 0xffe080, 26, 300); std::snprintf(t, sizeof t, a == 0 ? "REPAIR +%d" : a == 1 ? "COINS +%d" : "+1 SHOT, ALL", (int)e.b); say(t, e.x, e.y - 70, a == 0 ? 0x90ff90 : Gold, 1, 1.6f); break;
        case Event::CrateLost: burst(x, y - 10, 0xc08040, 18, 240, Clod); break; case Event::Drum: break; case Event::Decor: burst(x, y, turf, 14, 260, Clod); burst(x, y, dirt, 8, 220, Clod); break;
        case Event::Burn: mix_.play(Mixer::Burn, 0, 0, pan); say("LAVA!", e.x, e.y - 90, 0xff8030, 1); burst(x, y, 0xff6010, 40, 320); break;
        case Event::Dig: mix_.play(Mixer::Dig, 0, 0, pan); burst(x, y, dirt, 60, 380, Clod); break; case Event::Rise: mix_.play(Mixer::Alarm); say("THE LAVA RISES", FieldW / 2, 250, 0xff7020, 1, 1.4f); break; case Event::Call: mix_.play(Mixer::Alarm); say("REINFORCEMENTS!", FieldW / 2, 250, 0xff5040, 1, 1.5f); break;
        case Event::Won: wait_ = 0; mix_.play(Mixer::Good); if (mode_ != Game::Duel) say(mode_ == Game::Endless ? "WAVE CLEAR" : "VICTORY!", FieldW / 2, 220, Gold, mode_ == Game::Endless ? 2 : 3, 2.2f); break;
        case Event::Lost: wait_ = 0; if (mode_ != Game::Duel) { mix_.play(Mixer::Bad); say("TANK LOST", FieldW / 2, 230, 0xff6050, 2, 2.4f); } else mix_.play(Mixer::Good); break;
        }
    }
    void finish()
    {
        first_ = false; earned_ = 0; counted_ = 0; newStars_ = 0;
        if (mode_ == Game::Mission)
        {
            earned_ = g_.coins; if (g_.won) { const Unit& p = g_.units[0]; const bool again = stars_[(size_t)g_.level] > 0; earned_ += again ? level(g_.level).pay / 2 : level(g_.level).pay; newStars_ = 1 + (p.hp >= p.most * .6f) + (g_.round <= level(g_.level).par); stars_[(size_t)g_.level] = std::max(stars_[(size_t)g_.level], newStars_); first_ = g_.level == reached_; if (first_) { ++reached_; level_ = std::min(Levels - 1, reached_); } }
        }
        else if (mode_ == Game::Endless) { earned_ = g_.coins; bestWave_ = std::max(bestWave_, g_.wave); }
        else { const bool two = g_.units[0].dead; ++duel_[two ? 1 : 0]; }
        coins_ = std::min(999999, coins_ + earned_); saveNow = true; tuneNow_ = -99; mix_.mood(0, false); go(Ended);
    }

    // --- drawing ----------------------------------------------------------------------------------------------------
    bool onField() const { return page_ == Play || page_ == Paused || page_ == Ended; }
    void draw()
    {
        changed = {};
        if (repaint_) { paint(); repaint_ = hud_ = false; g_.dirty0 = FieldW; g_.dirty1 = 0; }
        else if (page_ == Play) { if (g_.dirty0 <= g_.dirty1) { ground(std::max(0, g_.dirty0 - 6), std::min(FieldW, g_.dirty1 + 7)); g_.dirty0 = FieldW; g_.dirty1 = 0; } if (hud_) { panel(); hud_ = false; } }
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j] || base_.touched[(size_t)i][(size_t)j]) { frame.copyTile(base_, i, j); changed[(size_t)i][(size_t)j] = true; }
        frame.touched = {}; base_.touched = {};
        if (page_ == Play) { frame.clip(FieldX, FieldY, FieldW, FieldH); field(frame); } else overPage();
        for (auto& s : sparks_)
        {
            const float f = s.life / s.all; if (s.x < (page_ == Play ? FieldX : 0) || s.x >= ScreenW || s.y < (page_ == Play ? FieldY : 0) || s.y >= ScreenH) continue;
            if (s.kind == Clod) { frame.box((int)s.x, (int)s.y, s.size, s.size, s.colour, 1); continue; }
            if (s.kind == Smoke) { const Picture& p = pic("puff"); const int n = p.h, k = std::min(3, (int)((1 - f) * 4)); frame.stamp(p, k * n, n, (int)s.x - n / 2, (int)s.y - n / 2, s.colour, (uint32_t)(110 * std::min(1.f, f * 1.6f))); continue; }
            const Picture& g = pic(s.size > 20 ? "glow40" : s.size > 10 ? "glow16" : "glow8"); frame.light(g, (int)s.x - g.w / 2, (int)s.y - g.h / 2, s.colour, s.heavy > 0 ? std::min(1.f, f * 1.4f) : std::sin(std::min(1.f, f) * Pi) * .8f);
        }
        if (page_ == Play && glare_ > 0) { for (auto& b : bangs_) if (b.size >= 2 && b.t < .25f) { const Picture& g = pic("glow400"); frame.light(g, (int)b.x - 200, (int)b.y - 200, 0xffb060, glare_ * .8f); } }
        for (auto& s : signs_)
        {
            const float in = std::min(1.f, s.t * 9), out = std::min(1.f, (s.last - s.t) * 3), k = in * out; const Font& f = fontOf(s.size); const int y = s.y - (int)(16 * s.t) + (int)((1 - in) * 26), o = s.size == 0 || s.size == 4 ? 2 : 4;
            frame.middle(f, s.x - 2, y, 0x140c10, s.s, k * .8f); frame.middle(f, s.x + 2, y, 0x140c10, s.s, k * .8f); frame.middle(f, s.x, y + o, 0x140c10, s.s, k * .9f); frame.middle(f, s.x, y, s.colour, s.s, k);
        }
        frame.whole(); for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (frame.touched[(size_t)i][(size_t)j]) changed[(size_t)i][(size_t)j] = true;
    }

    // the ground: each column is sky, a lit upper face, turf, then layers of earth that follow the surface
    static constexpr int Face = 14;
    void ground(int x0, int x1)
    {
        const std::string w = std::to_string(g_.world); const Picture &sky = pic("sky" + w), &strip = pic("strip" + w), &tex = pic("rock"); x1 = std::min(x1, FieldW); if (x0 >= x1) return;
        base_.mark(FieldX + x0, FieldY, x1 - x0, FieldH); const uint32_t *turf = strip.column(0), *earth = strip.column(1), *melt = strip.column(2); const int lavaY = g_.lavaNow > 1 ? FieldH - (int)g_.lavaNow : FieldH;
        for (int x = x0; x < x1; ++x)
        {
            uint32_t* o = base_.at(FieldX + x, FieldY); const float hf = g_.h[(size_t)x], slope = (g_.h[(size_t)std::min(FieldW, x + 5)] - g_.h[(size_t)std::max(0, x - 5)]) / 10; const int s = std::max(Face, FieldH - (int)hf); const int part = (int)((hf - std::floor(hf)) * 256), lit = std::max(150, std::min(256, 226 + (int)(slope * 34)));
            std::memcpy(o, sky.column(x), (size_t)std::min(FieldH, s - Face + 1) * 4); const bool under = s > lavaY; const int face = under ? 0 : Face; if (under) std::memcpy(o, sky.column(x), (size_t)s * 4);
            for (int d = -face; d < 0; ++d) o[s + d] = mul(turf[Face + d], (uint32_t)lit) | 0xff000000;
            if (!under) o[s - face - 1] = blend(o[s - face - 1], mul(turf[0], (uint32_t)lit) | 0xff000000, (float)part / 256);
            const int tuft = under ? 0 : 4 + (int)(2.2f * std::sin((float)x * .9f) + 1.6f * std::sin((float)x * .37f + 1)); const uint32_t* t = tex.column(x & 255);
            for (int y = s, d = 0; y < FieldH; ++y, ++d)
            {
                const int up = FieldH - y, dark = up < 230 ? 150 + up * 106 / 230 : 256; int k = d < 90 ? lit + (228 - lit) * d / 90 : 228; k = k * (int)(200 + ((t[y & 255] >> 24) * 56 >> 8)) >> 8; k = k * dark >> 8;
                o[y] = mul(d < tuft ? turf[Face + 1] : earth[std::min(d, 255)], (uint32_t)std::min(256, k)) | 0xff000000;
            }
            if (under) for (int y = std::max(0, lavaY); y < s; ++y) o[y] = melt[std::min(255, y - lavaY)] | 0xff000000;
        }
    }

    // a vehicle: gun first, then the body, both turned as pictures
    std::string bodyPic(const Unit& u, int paint) const { return u.kind == kPlayer ? "p" + std::to_string(g_.load.tier()) + std::to_string(paint) : u.info().pic; }
    int paintOf(const Unit& u) const { return mode_ == Game::Duel && u.side == 1 ? (load_.paint == 3 ? 1 : 3) : load_.paint; }
    void vehicle(Canvas& c, const Unit& u)
    {
        const float X = FieldX + u.x, Y = FieldY + u.y + u.sink + (u.info().flies ? 5 * (float)std::sin(now_ * 2.2 + u.x) : 0), s = std::sin(u.tilt), k = std::cos(u.tilt), up = u.info().up;
        if (u.dead) { if (u.info().flies) return; const Picture& w = pic(u.info().boss ? "wreckbig" : "wreck"); c.turned(w, 0, 0, w.w, w.h, X + s * 20, Y - k * (u.info().boss ? 40.f : 20.f) + 3, u.tilt); return; }
        const int cy1 = c.cy1; if (u.sink > 0) c.cy1 = FieldY + (int)g_.groundY(u.x) + 3;
        const int paint = paintOf(u); const std::string body = bodyPic(u, paint); const Picture &b = pic(body), &g = pic(u.kind == kPlayer ? "g" + body.substr(1) : body + "_g"); const float gh = (float)g_.gunHeight(u), a = (float)u.angle * Pi / 180, back = -7 * u.kick;
        const auto gun = [&] { c.turned(g, 0, 0, g.w, g.h, X + s * gh + std::cos(a) * back, Y - k * gh - std::sin(a) * back, -a); };
        gun(); c.turned(b, 0, 0, b.w, b.h, X + s * up, Y - k * up + (u.info().flies ? 0 : 3), u.tilt);
        if (u.kind == kChopper) { const float r = 40 * (float)std::fabs(std::cos(now_ * 31)); c.box((int)(X - r), (int)Y - 20, (int)(2 * r), 3, 0xc8d0dc, .8f); }
        if (u.flash > 0) { const Picture& l = pic(u.info().boss ? "glow240" : "glow96"); c.light(l, (int)X - l.w / 2, (int)(Y - u.info().mid) - l.h / 2, 0xffffff, u.flash); }
        c.cy1 = cy1; if (u.shield > .5f && u.sink <= 0) { const Picture& l = pic(u.info().boss ? "bubble180" : "bubble90"); c.light(l, (int)X - l.w / 2, (int)(Y - u.info().mid) - l.h / 2, 0x50b8ff, .45f + .35f * u.shield / std::max(1.f, u.shieldMost) + .1f * (float)std::sin(now_ * 5)); }
    }
    void field(Canvas& c)                                    // what moves
    {
        const std::string w = std::to_string(g_.world);
        for (auto& d : g_.decor) if (d.on) { const Picture& p = pic("d" + w + std::to_string(d.pic)); c.draw(p, FieldX + (int)d.x - p.w / 2, FieldY + (int)g_.groundY(d.x) - 62); }
        if (g_.lavaNow > 1) for (int i = 0; i < 12; ++i) { const float t = (float)std::fmod(now_ * .5 + i * .37, 1.0); const int x = (i * 397 + (int)(now_ * .5 + i * .37) * 131) % FieldW; if (g_.groundY((float)x) > g_.lavaY() + 8) c.light(pic("glow40"), FieldX + x - 20, FieldY + (int)g_.lavaY() - 14, 0xffc040, std::sin(t * Pi) * .8f); }
        for (auto& d : g_.drums) if (d.on) { const Picture& p = pic("drum"); c.draw(p, FieldX + (int)d.x - p.w / 2, FieldY + (int)d.y - 33); }
        if (g_.crate.on) { const int x = FieldX + (int)g_.crate.x, y = FieldY + (int)g_.crate.y; if (!g_.crate.down) { const Picture& p = pic("chute"); c.draw(p, x - p.w / 2 + (int)(3 * std::sin(now_ * 2)), y - 98); } const Picture& p = pic("crate"); c.light(pic("glow96"), x - 48, y - 62, 0xffd060, .3f + .2f * (float)std::sin(now_ * 4)); c.draw(p, x - p.w / 2, y - 33); }
        if (g_.phase == Game::Aim && g_.human()) for (size_t i = 0; i < g_.trace.size(); i += 1) c.light(pic("glow8"), FieldX + g_.trace[i].x - 4, FieldY + g_.trace[i].y - 4, 0xb0b8c8, .45f);                 // where the last one went
        for (auto& u : g_.units) if (u.dead) vehicle(c, u);
        for (auto& u : g_.units) if (!u.dead) vehicle(c, u);
        for (size_t i = 0; i < g_.units.size(); ++i)          // health over each enemy
        {
            const Unit& u = g_.units[i]; if (u.dead || u.sink > 0 || u.info().boss || (i == 0 && mode_ != Game::Duel)) continue;
            const int x = FieldX + (int)u.x - 30, y = std::max(FieldY + 4, FieldY + (int)(g_.middleY(u) - u.info().r) - 40); const float k = u.hp / u.most; c.box(x - 2, y - 2, 64, 11, 0x0c0c10, .75f); c.box(x, y, (int)std::ceil(60 * k), 7, k > .5f ? 0x58d850 : k > .25f ? 0xffb030 : 0xff4030, 1); c.shine(x, y, (int)std::ceil(60 * k), 2, 0xffffff, .3f);
        }
        if (g_.aiming() && page_ == Play)
        {
            Place dot[24]; const int n = g_.guide(std::min(24, g_.load.dots()), .11f, dot); const Unit& u = g_.me(); const float run = (float)std::fmod(now_ * 2.4, 1.0);
            for (int i = 0; i < n; ++i) { const float k = 1 - (float)i / (float)(n + 3), beat = .75f + .25f * std::sin(((float)i * .5f - run * 2) * Pi); c.stamp(pic("dot"), 0, 12, FieldX + dot[i].x - 6, FieldY + dot[i].y - 6, 0x201418, (uint32_t)(150 * k)); c.stamp(pic("dot"), 0, 12, FieldX + dot[i].x - 6, FieldY + dot[i].y - 7, 0xffffff, (uint32_t)(256 * k * beat)); }
            if (now_ - turnT_ < 2.4) c.stamp(pic("arrow"), 0, 32, FieldX + (int)u.x - 16, FieldY + (int)u.y - 118 + (int)(8 * std::sin(now_ * 7)), Gold);
        }
        for (auto& b : g_.bombs) if (b.on)
        {
            if (b.y < 0) { const int x = std::max(FieldX + 16, std::min(ScreenW - 16, FieldX + (int)b.x)); c.stamp(pic("arrow"), 32, 32, x - 16, FieldY + 6, 0xffffff); continue; }
            const int x = FieldX + (int)b.x, y = FieldY + (int)b.y; static const uint32_t col[] = { 0xff6040, 0xffa030, 0xa8b0c0, 0xb07840, 0x50e070, 0x40b0ff, 0xd060ff, 0xffffff, 0xff4030, 0xffe040 }; const uint32_t k = b.stage == 9 ? 0xff7020 : col[b.kind]; c.light(pic(b.kind >= wBig || b.stage == 9 ? "glow96" : "glow40"), x - (b.kind >= wBig || b.stage == 9 ? 48 : 20), y - (b.kind >= wBig || b.stage == 9 ? 48 : 20), k, .9f);
            const Picture& p = pic(b.stage == 9 ? "meteor" : b.kind >= wBig ? "ballbig" : "ball"); c.stamp(p, 0, p.w, x - p.w / 2, y - p.h / 2, k); c.light(pic("glow8"), x - 6, y - 7, 0xffffff, 1);
        }
        for (auto& b : bangs_) { const Picture& p = pic("boom" + std::to_string(b.size)); const int n = p.h, frames = p.w / n, k = std::min(frames - 1, (int)(b.t / b.last * (float)frames)); c.draw(p, k * n, 0, n, n, (int)b.x - n / 2, (int)b.y - n / 2); }
    }

    // the metal round the field
    void glass(int x, int y, int w, int h) { base_.box(x, y, w, h, 0x0c0e10, 1); base_.shine(x, y, w, 1, 0xffffff, .05f); }
    void meter(int x, int y, int w, int h, float k, uint32_t c, int n) { for (int i = 0; i < n; ++i) { const int a = x + i * w / n, b = x + (i + 1) * w / n - 2; const bool on = (float)i + .5f < k * (float)n || (i == 0 && k > 0); base_.box(a, y, b - a, h, on ? c : 0x2c2e30, 1); if (on) base_.shine(a, y, b - a, h * 2 / 5, 0xffffff, .22f); } }
    void panel()
    {
        const Unit& u = g_.me(); base_.draw(pic("side"), 0, 0); base_.stamp(pic("mark"), 0, 100, 50, 9, Ink); static const char* n[] = { "ANGLE", "POWER", "WEAPON", "MOVE" }; const Picture& ic = pic("icons26"); const bool mine = g_.aiming();
        for (int i = 0; i < 4; ++i)
        {
            const int y = CellY + i * CellH; glass(16, y + 3, 168, 64); base_.text(*text_, 18, y - 34, 0x1c2416, n[i]); base_.text(*text_, 18, y - 35, Ink, n[i]);
            const auto heldAt = [&](int a) { return held_[(size_t)a] ? Orange : 0x8c8c7c; }; base_.stamp(ic, 0, 26, 20, y + 22, i == 0 ? heldAt(Left) : i == 1 ? heldAt(Down) : i == 3 ? heldAt(Back2) : 0x8c8c7c); base_.stamp(ic, 26, 26, 154, y + 22, i == 0 ? heldAt(Right) : i == 1 ? heldAt(Up) : i == 3 ? heldAt(Ahead) : 0x8c8c7c);
            if (i == 0) base_.middle(*big_, 100, y + 12, Ink, std::to_string(u.angle));
            if (i == 1) base_.middle(*big_, 100, y + 12, Ink, std::to_string(u.power));
            if (i == 2) { const Picture& p = pic("w" + std::to_string(u.weapon)); base_.draw(p, 100 - p.w / 2, y + 35 - p.h / 2); const int a = u.ammo[(size_t)u.weapon]; if (a >= 0) { base_.right(*small_, 184, y - 31, 0x1c2416, "x" + std::to_string(a)); base_.right(*small_, 184, y - 32, Orange, "x" + std::to_string(a)); } base_.middle(*small_, 100, y + 74, 0x1c2416, weapon(u.weapon).name); base_.middle(*small_, 100, y + 73, Orange, weapon(u.weapon).name); }
            if (i == 3) meter(52, y + 24, 98, 22, u.fuel / g_.load.fuel(), Orange, 9);
        }
        const Picture& f = pic(held_[Fire] ? "fire_1" : "fire_0"); base_.draw(f, 20, 610 + (held_[Fire] ? 2 : 0), 256); if (!mine) base_.stamp(pic("disc140"), 0, 140, 30, 620, 0x101214, 130); const char* word = mine ? "FIRE" : g_.phase == Game::Over ? "" : g_.human() ? "" : "FASTER"; const Font& ff = mine ? *big_ : *text_; base_.middle(ff, 100, mine ? 670 : 672, 0x5c0604, word, .8f); base_.middle(ff, 100, mine ? 667 : 670, mine ? Ink : 0xd8b0a8, word);
        // the bar: your health, what happens, the wind, the enemies
        base_.draw(pic("bar"), FieldX, 0); glass(216, 14, 292, 36); glass(526, 14, 326, 36); glass(870, 14, 142, 36); glass(1030, 14, 166, 36); const Unit& p = g_.units[0]; const float k = p.hp / p.most;
        meter(222, 19, 212, 26, k, k > .5f ? 0xff5040 : k > .25f ? 0xffa030 : 0xff2818, 14); if (p.shield > 0) base_.box(222, 41, (int)(212 * p.shield / std::max(1.f, p.shieldMost)), 5, 0x58c0ff, 1); base_.right(*text_, 502, 13, Ink, std::to_string((int)p.hp));
        const bool foe = g_.message.empty() && !g_.human() && g_.phase != Game::Over && g_.turn < (int)g_.units.size(); const std::string msg = foe ? g_.units[(size_t)g_.turn].info().name : g_.message; const bool wide = Canvas::wide(*text_, msg) > 310; base_.middle(wide ? *small_ : *text_, 689, wide ? 16 : 13, mine ? Gold : foe ? 0xff9080 : Ink, msg);
        const int wind = g_.wind; if (!wind) base_.middle(*small_, 941, 16, Soft, world(g_.world).wind ? "No wind" : "No air"); else { base_.middle(*text_, 941, 13, Ink, std::to_string(std::abs(wind))); for (int i = 0; i < 3; ++i) { const bool on = std::abs(wind) > i * 2; base_.stamp(pic("chev"), wind > 0 ? 0 : 20, 20, wind > 0 ? 958 + i * 15 : 904 - i * 15, 22, on ? 0x78dcff : 0x34383c); } }
        if (const Unit* b = g_.boss()) meter(1036, 19, 154, 26, b->hp / b->most, 0xb050ff, 11); else if (mode_ == Game::Duel) { const Unit& q = g_.units[1]; meter(1036, 19, 154, 26, q.hp / q.most, 0x4090ff, 11); } else { base_.text(*small_, 1040, 16, Soft, "Enemies"); base_.right(*text_, 1188, 13, Ink, std::to_string(g_.foesLeft())); }
        base_.nine(pic("key_s"), 1204, 6, 72, 52, 22); base_.stamp(ic, Pause * 26, 26, 1227, 18, Ink);
    }

    // --- the other pages
    void card(int x, int y, int w, int h) { base_.nine(pic("card"), x, y, w, h, 26); }
    void label(const Font& f, int cx, int y, const std::string& s, uint32_t c = Ink) { base_.middle(f, cx, y + 2, 0x14100c, s, .55f); base_.middle(f, cx, y, c, s); }
    void coinsAt(int right, int y) { const std::string s = number(coins_); base_.right(*big_, right, y + 3, Gold, s); const Picture& p = pic("coin"); base_.draw(p, right - Canvas::wide(*big_, s) - p.w - 8, y + 8); }
    void starsAt(int x, int y, int n, int size = 26, uint32_t off = 0x3c4038) { const Picture& p = pic(size > 30 ? "starbig" : "star"); for (int i = 0; i < 3; ++i) base_.stamp(p, 0, size, x + i * (size + 2), y, i < n ? Gold : off); }
    std::vector<std::string> wrap(const Font& f, const std::string& s, int w) const { std::vector<std::string> out; std::string line, word; std::istringstream i(s); while (i >> word) { const std::string t = line.empty() ? word : line + " " + word; if (Canvas::wide(f, t) > w && !line.empty()) { out.push_back(line); line = word; } else line = t; } out.push_back(line); return out; }
    void button(const Button& b)
    {
        if (b.id >= 340) { static const uint32_t c[] = { 0xe22c22, 0x26a848, 0xf48414, 0x8e4ade, 0xe8eaee }; const bool on = load_.paint == b.id - 340; base_.plate(b.x, b.y, b.w, b.h, 16, c[b.id - 340], 1, on ? 0xffffff : 0x14161a, 1, on ? 5 : 3); base_.shine(b.x + 12, b.y + 8, b.w - 24, 5, 0xffffff, .35f); return; }
        if (b.id >= 200 && b.id < 300) { nodeAt(b.id - 200); return; }
        const char look[] = { 'k', 'e', 'y', '_', b.look, 0 }; base_.nine(pic(look), b.x, b.y, b.w, b.h, 24);
        if (b.id >= 320) { weaponTile(b, b.id - 320); return; }
        if (b.id >= 300) { trackRow(b, b.id - 300); return; }
        if (b.id >= 100) { keyRow(b); return; }
        const Font& f = b.look == 'o' && b.h > 86 && b.label.size() < 9 && b.w > 230 ? *big_ : *text_; const int y = b.y + (b.h - f.height * 5 / 4) / 2 - 2;
        if (!b.value) { label(f, b.x + b.w / 2, y, b.label); return; }
        base_.text(f, b.x + 32, y, 0xe4e4d8, b.label); const int c = b.x + b.w * 3 / 4; label(f, c, y, b.state, Gold); const Picture& ic = pic("icons26"); base_.stamp(ic, 0, 26, b.x + b.w / 2 + 14, b.y + b.h / 2 - 15, Ink); base_.stamp(ic, 26, 26, b.x + b.w - 44, b.y + b.h / 2 - 15, Ink);
    }
    void nodeAt(int l)
    {
        const Place n = node(l); const bool done = stars_[(size_t)l] > 0, can = open(l), boss = bossLevel(l); const int r = boss ? 24 : 18; base_.plate(n.x - r, n.y - r + 3, 2 * r, 2 * r, (float)r, 0, .45f, 0, 0); base_.plate(n.x - r, n.y - r, 2 * r, 2 * r, (float)r, done ? 0x2e9c40 : can ? 0xf07818 : 0x565a60, 1, 0xfff4dc, can ? 1.f : .5f, 3);
        if (!can) base_.stamp(pic("star"), 26, 26, n.x - 13, n.y - 14, 0xb0b4b8); else if (boss) base_.stamp(pic("skull"), 0, 32, n.x - 16, n.y - 16, Ink); else base_.middle(*small_, n.x, n.y - 16, Ink, std::to_string(l + 1));
        if (done) for (int i = 0; i < stars_[(size_t)l]; ++i) base_.stamp(pic("star14"), 0, 14, n.x - stars_[(size_t)l] * 7 + i * 14, n.y + r - 2, Gold);
    }
    void trackRow(const Button& b, int t)
    {
        const TrackInfo& i = track(t); const int have = load_.level[(size_t)t]; base_.text(*text_, b.x + 26, b.y + 9, Ink, i.name); for (int k = 0; k < i.most; ++k) { base_.plate(b.x + 26 + k * 34, b.y + 52, 29, 17, 5, k < have ? Orange : 0x1c1e22, 1, 0x101214, 1, 2); if (k < have) base_.shine(b.x + 30 + k * 34, b.y + 55, 21, 4, 0xffffff, .3f); }
        price(b.x + b.w - 26, b.y + 24, have >= i.most ? -1 : priceOf(t, have));
    }
    void price(int right, int y, int p) { if (p < 0) { base_.right(*text_, right, y, 0xa8f0a0, "Full"); return; } const std::string s = std::to_string(p); const bool can = coins_ >= p; base_.right(*text_, right, y, can ? Gold : 0xb0a8a0, s); const Picture& c = pic("coin"); base_.draw(c, right - Canvas::wide(*text_, s) - c.w - 5, y + 2, can ? 256 : 120); }
    void weaponTile(const Button& b, int w)
    {
        const bool have = load_.owns[(size_t)w]; const Picture& p = pic("w" + std::to_string(w)); base_.draw(p, b.x + 14, b.y + 12, have ? 256 : 190); base_.middle(*small_, b.x + b.w / 2, b.y + 94, Ink, weapon(w).name); if (have) { base_.stamp(pic("star"), 0, 26, b.x + b.w - 48, b.y + 24, 0x90f088); } else price(b.x + b.w - 18, b.y + 22, weapon(w).price);
    }
    void keyRow(const Button& b)
    {
        const int a = b.id - 100; const bool on = learn_ == a; base_.plate(b.x + 16, b.y + 9, 40, 40, 10, ActionColour[a], .95f, 0xffffff, .4f, 1); base_.stamp(pic("icons26"), a * 26, 26, b.x + 23, b.y + 16, 0x101010); base_.text(*text_, b.x + 74, b.y + 10, Ink, b.label);
        std::string s = on ? "Hit a pad, button or key" : controls.list(a); while (!on && s.size() > 12 && Canvas::wide(*small_, s) > 260) { const size_t k = s.rfind(',', s.size() - 5); if (k == std::string::npos) break; s = s.substr(0, k) + ", ..."; } base_.right(*small_, b.x + b.w - 24, b.y + 14, on ? Gold : s == "not set" ? 0xffa090 : 0xe4e4d8, s);
    }
    void face(int who, int x, int y) { const Picture& p = who == 0 ? pic("sarge") : who == 1 ? pic("static") : pic(std::string("h_") + kind(who - 2).pic); base_.draw(p, x + (320 - p.w) / 2, y + 320 - p.h); }
    void missionCard()
    {
        const int l = level_; const Level& v = level(l); card(16, 14, 846, 158); base_.text(*big_, 44, 32, bossLevel(l) ? 0xff8060 : Gold, std::to_string(l + 1) + "  " + v.name); int y = 82; for (auto& s : wrap(*small_, v.tells, 500)) { base_.text(*small_, 46, y, Ink, s); y += 29; }
        starsAt(752, 38, stars_[(size_t)l]); base_.right(*small_, 836, 72, Soft, "Par " + std::to_string(v.par)); int n = 0; for (auto& f : v.foes) n += f.kind != 0; const std::string pay = std::to_string(stars_[(size_t)l] ? v.pay / 2 : v.pay); base_.right(*text_, 836, 118, Gold, pay); const Picture& c = pic("coin"); base_.draw(c, 836 - Canvas::wide(*text_, pay) - c.w - 6, 121);
        int x = 728; for (auto& f : v.foes) if (f.kind) { const Picture& p = pic(kind(f.kind).boss ? std::string("m_") + kind(f.kind).pic : kind(f.kind).pic); x -= n > 3 ? 62 : kind(f.kind).boss ? 88 : 74; base_.draw(p, x + (70 - p.w) / 2, 128 - p.h / 2); }
    }
    void paint()
    {
        base_.whole(); static const char* back[] = { "title", "map", "", "", "", "", "garage", "plain", "plain", "plain", "plain", "plain", "plain" };
        if (onField()) { base_.draw(pic("side"), 0, 0); ground(0, FieldW); panel(); if (page_ != Play) { base_.clip(FieldX, FieldY, FieldW, FieldH); field(base_); base_.whole(); base_.dim(.42f); } } else if (page_ == Talk) { base_.draw(pic("sky" + std::to_string(talkLevel_ / PerWorld)), 200, 64); talkPaint(); } else base_.draw(pic(back[page_]), 0, 0);
        for (auto& r : base_.touched) r.fill(true);
        const auto heading = [&](const std::string& t) { base_.text(*head_, 82, 44, 0, t, .6f); base_.text(*head_, 80, 40, Ink, t); };
        if (page_ == Title) { base_.stamp(pic("mark"), 0, 100, 24, 22, Ink, 240); if (bestWave_ > 1) label(*small_, 640, 706, "Best wave " + std::to_string(bestWave_) + (reached_ ? "    Missions " + std::to_string(reached_) + " / 20" : "")); else if (reached_) label(*small_, 640, 706, "Missions " + std::to_string(reached_) + " / 20"); }
        if (page_ == Map) { missionCard(); card(876, 14, 388, 74); coinsAt(1240, 26); for (int i = 0; i < Worlds; ++i) { const Picture& p = pic("tape" + std::to_string(i)); const bool got = reached_ > i * PerWorld + 3; if (got) base_.draw(p, 206 + i * 70, 716); else base_.stamp(p, 0, p.w, 206 + i * 70, 716, 0x0c2444, 150); } base_.text(*text_, 902, 32, Ink, world(level_ / PerWorld).name); }
        if (page_ == Garage)
        {
            base_.text(*head_, 32, 24, 0, "GARAGE", .6f); base_.text(*head_, 30, 20, Ink, "GARAGE"); coinsAt(1254, 24); const Picture& p = pic("h_p" + std::to_string(load_.tier()) + std::to_string(load_.paint)); base_.draw(p, 235 - p.w / 2, 484 - p.h); static const char* n[] = { "Rookie", "Fighter", "Titan" }; label(*big_, 235, 84, n[load_.tier()], Gold); const int next = load_.tier() == 0 ? 6 : load_.tier() == 1 ? 14 : 0; if (next) label(*small_, 235, 132, std::to_string(next - load_.total()) + " more upgrades: a new tank");
            card(20, 596, 430, 100); const int id = buttons_[(size_t)focus_].id; std::string a = "Win coins, make it stronger", b = ""; if (id >= 300 && id < 320) { a = track(id - 300).name; b = track(id - 300).tells; } else if (id >= 320 && id < 340) { a = weapon(id - 320).name; b = weapon(id - 320).tells; } else if (id >= 340) { a = "Paint"; b = "Free. Looks are everything."; } base_.text(*text_, 46, b.empty() ? 628 : 610, Gold, a); base_.text(*small_, 46, 648, Ink, b);
        }
        if (page_ == Settings) { heading("SETTINGS"); base_.stamp(pic("mark"), 0, 100, 1100, 716, Ink, 200); base_.text(*small_, 84, 580, Ink, "Q-Links, top to bottom: angle, power, weapon, move. The wheel turns the gun."); base_.text(*small_, 84, 614, Ink, "Or put a finger on the battlefield: the gun points there."); }
        if (page_ == Keys)
        {
            base_.text(*head_, 82, 28, 0, "CONTROLS", .6f); base_.text(*head_, 80, 24, Ink, "CONTROLS"); base_.right(*small_, 1200, 50, Ink, learn_ >= 0 ? "Waiting for a hit" : "Choose an action, then hit a pad"); card(76, 100, 498, 580);
            for (int p = 0; p < 16; ++p) { int x, y; padPlace(p, x, y); const int a = controls.find(controls.padCode(p)); base_.plate(x, y, 104, 104, 16, a < 0 ? 0x2a2c30 : ActionColour[a], 1, 0xffffff, a < 0 ? .10f : .4f, 2, a < 0 ? 0 : .25f); if (a >= 0) base_.stamp(pic("icons"), a * 40, 40, x + 32, y + 24, 0x101010); base_.text(*small_, x + 9, y + 72, a < 0 ? 0x8c8c86 : 0x101010, std::to_string(p + 1)); }
            base_.middle(*small_, 325, 624, Soft, "Your pads");
        }
        if (page_ == Leave) { card(360, 190, 560, 480); label(*big_, 640, 240, "Back to the MPC?"); label(*text_, 640, 326, "Tankz closes and the MPC starts."); label(*small_, 640, 376, leaveFrom_ == Settings && fromPause_ ? "Campaign saved. This battle is not." : "Your campaign is saved.", Soft); }
        if (page_ == Tune)
        {
            card(330, 130, 620, 610); label(*big_, 640, 164, "Q-Link setup");
            if (calStep_ < 2) { label(*text_, 640, 280, calStep_ ? "Now one full turn RIGHT" : "Turn a Q-Link one full turn LEFT", Gold); label(*small_, 640, 340, calStep_ ? "The same knob. Then let go." : "At normal speed. Then let go.", Soft); label(*big_, 640, 430, std::to_string(cal_[(size_t)calStep_].size())); }
            else { label(*text_, 640, 280, calBad_ ? "Left and right look the same" : "Done", calBad_ ? 0xff9080 : Gold); label(*small_, 640, 340, calBad_ ? "Nothing changed. Touch Again." : "Try the Q-Links: left is less, right is more.", Soft); if (!calBad_) label(*huge_, 640, 420, std::to_string(calTry_)); }
        }
        if (page_ == Erase) { card(360, 190, 560, 480); label(*big_, 640, 240, "Start all over?"); label(*text_, 640, 326, "Stars, coins and upgrades go."); label(*small_, 640, 376, "Settings stay.", Soft); }
        if (page_ == Paused) { card(370, 110, 540, 540); label(*head_, 640, 142, "PAUSED"); }
        if (page_ == Ended) endedCard();
        if (page_ == End)
        {
            card(190, 60, 900, 610); label(*huge_, 640, 88, "THE END", Gold); label(*text_, 640, 206, "The General is off the air. The tapes are back."); for (int i = 0; i < Worlds; ++i) { const Picture& p = pic("tape" + std::to_string(i)); base_.draw(p, 640 - 200 + i * 80 + (80 - p.w) / 2, 268); }
            int s = 0; for (int k : stars_) s += k; base_.stamp(pic("star"), 0, 26, 560, 372, Gold); base_.text(*text_, 596, 363, Ink, std::to_string(s) + " / 60 stars"); label(*text_, 640, 430, "Art, code and chip band: GreasyCratez", Soft); label(*text_, 640, 476, "Every note was played live by your MPC.", Soft); label(*text_, 640, 540, s == 60 ? "All 60 stars. You are a legend." : "Get all 60 stars. Or try Endless.");
        }
        for (auto& b : buttons_) button(b);
    }
    void endedCard()
    {
        card(350, 90, 580, 660); const bool won = g_.won;
        if (mode_ == Game::Duel) { const bool two = g_.units[0].dead; label(*head_, 640, 150, two ? (g_.units[1].dead ? "BOTH GONE" : "PLAYER 2 WINS") : "PLAYER 1 WINS", Gold); label(*huge_, 640, 300, std::to_string(duel_[0]) + " : " + std::to_string(duel_[1])); return; }
        if (mode_ == Game::Endless) { label(*head_, 640, 130, "WAVE " + std::to_string(g_.wave), Gold); label(*text_, 640, 214, "Best: wave " + std::to_string(bestWave_)); label(*text_, 640, 262, std::to_string(g_.kills) + " in the last wave", Soft); }
        else if (won) { label(*head_, 640, 126, "MISSION CLEAR", Gold); starsAt(640 - 129, 206, newStars_, 84); const Unit& p = g_.units[0]; label(*small_, 640, 306, "Health " + std::to_string((int)(100 * p.hp / p.most)) + "%, star at 60%", p.hp >= p.most * .6f ? 0xa8f0a0 : Soft); label(*small_, 640, 338, "Turns " + std::to_string(g_.round) + ", star at " + std::to_string(level(g_.level).par), g_.round <= level(g_.level).par ? 0xa8f0a0 : Soft); }
        else { label(*head_, 640, 130, "TANK LOST", 0xff8060); label(*text_, 640, 222, "You keep the coins."); label(*text_, 640, 266, "Make the tank stronger and go again.", Soft); }
        label(*text_, 640, 408, "Coins won", Soft); const std::string s = "+" + std::to_string(counted_); base_.middle(*huge_, 640 + 20, 440, Gold, s); const Picture& c = pic("coinbig"); base_.draw(c, 640 + 20 - Canvas::wide(*huge_, s) / 2 - c.w - 12, 462); label(*small_, 640, 560, "You have " + number(coins_), Ink);
        if (won && first_ && bossLevel(g_.level)) { const Picture& p = pic("tape" + std::to_string(g_.world)); base_.draw(p, 800, 100); base_.draw(p, 408, 100); }
    }
    void talkPaint()
    {
        const Picture& sky = pic("sky" + std::to_string(talkLevel_ / PerWorld)); for (int x = 0; x < 200; ++x) std::memcpy(base_.at(x, 64), sky.column(199 - x), (size_t)FieldH * 4); base_.box(0, 0, ScreenW, 64, 0x0a0a10, 1); base_.box(0, 0, ScreenW, ScreenH, 0x0a0a14, .45f); const int who = lines_[(size_t)line_].who; card(60, 470, 1160, 270); if (who >= 2) { const Picture& p = pic(std::string("h_") + kind(who - 2).pic); base_.draw(p, 700, 474 - p.h + 26); } else face(who, who ? 820 : 130, 160);
        const char* name = who == 0 ? "Sarge" : who == 1 ? "General Static" : kind(who - 2).name; base_.nine(pic(who ? "key_r" : "key_g"), who ? 700 : 96, 440, 460, 66, 22); label(*text_, (who ? 700 : 96) + 230, 451, name);
    }
    static void padPlace(int p, int& x, int& y) { x = 98 + p % 4 * 116; y = 126 + (3 - p / 4) * 120; }
    void overPage()                                          // the light round what is chosen, and what moves on the pages
    {
        const float pulse = .55f + .45f * (float)std::sin(now_ * 5);
        if (page_ == Talk)
        {
            const std::string s = std::string(lines_[(size_t)line_].s).substr(0, (size_t)typed_); int y = 536; const auto l = wrap(*talk(), lines_[(size_t)line_].s, 1060); size_t left = s.size(); for (auto& t : l) { if (!left) break; const std::string q = t.substr(0, left); frame.text(*talk(), 108, y, Ink, q); left -= std::min(left, t.size() + 1); y += 56; }
            if (typed_ >= (float)std::string(lines_[(size_t)line_].s).size()) frame.stamp(pic("arrow"), 0, 32, 1150, 684 + (int)(5 * std::sin(now_ * 6)), Gold);
            return;
        }
        if (page_ == Map)
        {
            const Place n = node(level_); const Picture& g = pic("glow96"); frame.light(g, n.x - 48, n.y - 48, 0xffe080, .35f + .35f * pulse); const Picture& p = pic("p" + std::to_string(load_.tier()) + std::to_string(load_.paint)); const float x = mapX(), y = mapY() - 34 + (std::fabs((float)level_ - tankAt_) > .01f ? (float)std::sin(now_ * 30) : 0); frame.draw(p, (int)x - p.w / 2, (int)y - p.h / 2);
            if (focus_ < Levels) return;
        }
        if (!buttons_.empty()) { const Button& b = buttons_[(size_t)focus_]; frame.plate(b.x - 2, b.y - 2, b.w + 4, b.h + 4, 20, 0, 0, learn_ >= 0 ? 0xffd040 : 0xffffff, .75f + .25f * pulse, 4, .4f + .35f * pulse); }
        if (page_ == Keys) for (int p = 0; p < 16; ++p) if (padDown_[(size_t)p]) { int x, y; padPlace(p, x, y); frame.plate(x, y, 104, 104, 16, 0xffffff, .55f, 0xffffff, 1, 3, .9f); }
        if (page_ == Title && chance_.below(5) == 0 && sparks_.size() < 40) sparks_.push_back({ (float)chance_.below(ScreenW), 300.f + (float)chance_.below(420), (float)(chance_.below(30) - 15), -(float)chance_.below(16), 4, 4, 0, 10, 0xc0ff70, Glow });
        if ((page_ == End || (page_ == Ended && g_.won)) && chance_.below(page_ == End ? 12 : 26) == 0) burst((float)(120 + chance_.below(1040)), (float)(80 + chance_.below(300)), ActionColour[chance_.below(8)], 26, 420);
        if (page_ == Garage && tierUp_ > 0) frame.light(pic("glow400"), 35, 140, 0xffe0a0, tierUp_ * .35f);
    }
    const Font* talk() const { return &pack_.fonts.at("talk"); }
    void shineOnPads()                                       // the pads show what they do; each bang sends a ring over them
    {
        for (int p = 0; p < 16; ++p)
        {
            const int a = controls.find(controls.padCode(p)); uint32_t c = a < 0 ? 0 : ActionColour[a]; const bool mine = page_ != Play || g_.aiming(); c = padDown_[(size_t)p] ? 0xffffff : mul(c, mine ? 120 : 30); if (page_ == Play && a == Fire && mine && !padDown_[(size_t)p]) c = mul(ActionColour[Fire], (uint32_t)(150 + 100 * std::sin(now_ * 5)));
            if (page_ == Play) { const float far = std::hypot((float)(p % 4) - 1.5f, (float)(p / 4) - 1.5f), w = 1 - std::fabs(wave_ * 9 - far) / 1.1f; if (w > 0) c = plus(mul(c, 100), mul(waveColour_, (uint32_t)(w * 256))); if (g_.phase == Game::Over && g_.won) c = mul(ActionColour[((int)(now_ * 9) + p % 4 + p / 4) % 8], 200); }
            else if (page_ == Keys && learn_ >= 0) c = std::sin(now_ * 7) > 0 ? ActionColour[learn_] : 0x101010;
            lights[(size_t)p] = padLight ? mul(c, (uint32_t)(64 * padLight)) & 0xffffff : 0;
        }
    }

    const Pack& pack_; Mixer& mix_; const Font *small_, *text_, *big_, *head_, *huge_; Canvas base_;
    QLinks qlinks_; int calStep_ = 0, calKnob_ = -1, calTry_ = 50; bool calBad_ = false; std::array<std::vector<QLinks::Turn>, 2> cal_;
    Page page_ = Title, leaveFrom_ = Title, then_ = Title, garageFrom_ = Map; std::vector<Button> buttons_; int focus_ = 0, learn_ = -1, menuHeld_ = -1, knobSum_ = 0; float menuWait_ = 0, pageT_ = 0; double learnEnd_ = 0, now_ = 0, turnT_ = 0; bool repaint_ = true, hud_ = false, fromPause_ = false;
    std::array<bool, 16> padDown_{}; std::array<bool, Actions> held_{}; Finger finger_ = None; float heldFor_ = 0, hold_ = 0, push_ = 0;
    int music_ = 3, effects_ = 3, knobWay_ = 1, level_ = 0, reached_ = 0, coins_ = 0, bestWave_ = 0; bool fast_ = false, intro_ = false; Loadout load_; std::array<int, Levels> stars_{}; std::array<int, 2> duel_{}; Game::Mode mode_ = Game::Mission;
    std::vector<Line> lines_; int line_ = 0, talkLevel_ = 0; float typed_ = 0, tankAt_ = 0;
    Game g_; uint32_t seed_; Rng chance_; std::string shown_; double beat_ = 0; long s16_ = -1; int turnShown_ = 0, bpm_ = 120, tuneNow_ = -99, energy_ = 1; bool air_ = false; float steps_ = 0, slow_ = 1, wait_ = 0, finale_ = 0, glare_ = 0, tierUp_ = 0, wave_ = 9; uint32_t waveColour_ = 0; bool first_ = false; int earned_ = 0, counted_ = 0, newStars_ = 0;
    std::vector<Spark> sparks_; std::vector<Sign> signs_; std::vector<Bang> bangs_;
};

} // namespace tz
