// game.h - the battlefield: ground that breaks and slides, tanks, bosses, ten weapons, wind, lava, drums, crates, and the enemy gunners.
// Knows nothing about pictures or sound: it tells what happened (events), app.h shows and plays it.
// The musical trick: a shell's whole path is known when it leaves the gun, so its flight runs a few per cent faster or slower and lands on the beat.
// SPDX-License-Identifier: MIT
#pragma once
#include "levels.h"

namespace tz {

struct Event { enum Kind { Turn, AimTick, PowerTick, WeaponTick, Tread, Load, Launch, Flight, Boom, Earth, Bounce, Split, Hurt, Block, Kill, CrateDrop, CrateGot, CrateLost, Drum, Decor, Burn, Dig, Rise, Call, Won, Lost } kind; float x, y; float a = 0, b = 0; };

struct Unit
{
    int kind = 0, side = 1; float x = 0, y = 0, vy = 0, hp = 1, most = 1, shield = 0, shieldMost = 0, fuel = 0, fell = 0, tilt = 0, damage = 1, dying = 0, sink = 0, homeY = 0;
    int angle = 60, power = 60, weapon = 0, shots = 0, called = 0; std::array<int, Weapons> ammo{}; bool dead = false; float kick = 0, flash = 0;
    const KindInfo& info() const { return tz::kind(kind); }
};
struct Bomb { bool on = false; int kind = 0, stage = 0, hops = 0, owner = 0; float x = 0, y = 0, vx = 0, vy = 0, rate = 1, age = 0, seek = 0, damage = 1; };
struct Drum { float x = 0, y = 0, vy = 0; bool on = true; };
struct Crate { float x = 0, y = 0; bool on = false, down = false; int gives = 0; };             // 0 repair, 1 coins, 2 shots
struct Decor { float x = 0; int pic = 0; bool on = true; };
struct Fuse { float x, y, t, r, damage; int size; };

class Game
{
public:
    enum Phase { Deal, Aim, Drive, Armed, Flight, Settle, Over };
    enum Mode { Mission, Endless, Duel };
    static constexpr int Bombs = 12, Most = 8; static constexpr float Low = 34, High = 470, Steep = 2.1f;
    // the clock, set by app.h before every step
    double beat = 0, spb = .5; bool newStep = false, lock = true; long step16 = 0;
    // what the screen shows
    Mode mode = Mission; int world = 0, level = 0, round = 0, wave = 1, turn = 0, wind = 0, coins = 0, kills = 0; bool won = false; Phase phase = Deal; std::string message; float lava = 0, lavaNow = 0, gravity = 420;
    std::vector<Unit> units; std::array<Bomb, Bombs> bombs; std::vector<Drum> drums; std::vector<Decor> decor; Crate crate; std::array<float, FieldW + 1> h{}; std::vector<Event> events; std::vector<Place> trace;
    int dirty0 = 0, dirty1 = FieldW;                         // columns whose ground changed since the screen looked
    Loadout load;

    void start(Mode m, int lev, const Loadout& l, uint32_t seed, int worldOfDuel = 0)
    {
        mode = m; level = lev; load = l; rng_.set(seed); wave = 1; coins = kills = 0; units.clear(); units.reserve(Most); world = m == Mission ? lev / PerWorld : m == Duel ? worldOfDuel : 0;
        units.push_back(player(l, 0)); if (m == Duel) { units.push_back(player(l, 1)); units[1].angle = 120; }
        deal();
    }
    void nextWave() { ++wave; world = (wave - 1) / 2 % Worlds; Unit& p = units[0]; p.hp = std::min(p.most, p.hp + 30); for (int w = 0; w < Weapons; ++w) if (p.ammo[(size_t)w] >= 0 && load.owns[(size_t)w]) p.ammo[(size_t)w] = std::min(load.ammo(w), p.ammo[(size_t)w] + 1); units.resize(1); deal(); }

    bool human() const { return turn < (int)units.size() && (turn == 0 || mode == Duel); }
    bool aiming() const { return phase == Aim && human(); }
    Unit& me() { return units[(size_t)(mode == Duel ? turn & 1 : 0)]; }
    const Unit& me() const { return units[(size_t)(mode == Duel ? turn & 1 : 0)]; }
    int foesLeft() const { int n = 0; for (auto& u : units) n += u.side == 1 && !u.dead; return n; }
    const Unit* boss() const { for (auto& u : units) if (u.info().boss) return &u; return nullptr; }
    float groundY(float x) const { const float c = std::max(0.f, std::min((float)FieldW - .001f, x)); const int i = (int)c; return FieldH - (h[(size_t)i] + (h[(size_t)i + 1] - h[(size_t)i]) * (c - (float)i)); }
    float lavaY() const { return FieldH - lavaNow; }
    float surfaceY(float x) const { const float g = groundY(x); return lavaNow > 1 ? std::min(g, lavaY()) : g; }
    int gunHeight(const Unit& u) const { static const int t[] = { 26, 31, 37 }; return u.kind == kPlayer ? t[load.tier()] : (int)u.info().gun; }
    float barrel(const Unit& u) const { static const float t[] = { 34, 42, 47 }; return u.kind == kPlayer ? t[load.tier()] : u.info().barrel; }
    void pivot(const Unit& u, float& x, float& y) const { const float g = (float)gunHeight(u); x = u.x + std::sin(u.tilt) * g; y = u.y - std::cos(u.tilt) * g; }
    float middleY(const Unit& u) const { return u.y - u.info().mid; }

    // ----- the player's hands
    void aim(int angle, int power)
    {
        if (phase == Over || phase == Deal || (mode == Duel && !aiming())) return;
        Unit& t = me(); angle = std::max(0, std::min(180, angle)); power = std::max(5, std::min(100, power));
        if (angle / 3 != t.angle / 3) tell(Event::AimTick, t.x, t.y, (float)angle); else if (power / 2 != t.power / 2) tell(Event::PowerTick, t.x, t.y, (float)power);
        t.angle = angle; t.power = power;
    }
    void aimAt(float x, float y) { float px, py; pivot(me(), px, py); const float dx = x - px, dy = py - y; float a = std::atan2(dy, dx) * 180 / Pi; if (a < 0) a = dx >= 0 ? 0 : 180; aim((int)std::lround(a), (int)std::lround(std::hypot(dx, dy) / 5.2f)); }
    void swap(int d) { if (phase == Over || (mode == Duel && !aiming())) return; Unit& t = me(); int w = t.weapon; do w = (w + d + Weapons) % Weapons; while (t.ammo[(size_t)w] == 0 && w != t.weapon); if (w != t.weapon) { t.weapon = w; tell(Event::WeaponTick, t.x, t.y, (float)w); } }
    void drive(float dt, int d) { if (aiming()) roll(units[(size_t)turn], dt, d); }
    bool fire() { if (!aiming()) return false; arm(); return true; }

    // ----- one step of time
    void step(float dt)
    {
        const float was = lavaNow; lavaNow += std::max(-30 * dt, std::min(30 * dt, lava - lavaNow)); if ((int)was != (int)lavaNow) { dirty0 = 0; dirty1 = FieldW; }
        slide(dt); for (size_t i = 0; i < units.size(); ++i) stand(units[i], dt);
        for (auto& d : drums) if (d.on) { const float g = groundY(d.x); if (d.y < g) { d.vy += gravity * dt; d.y = std::min(g, d.y + d.vy * dt); } else { d.y = g; d.vy = 0; } if (lavaNow > 1 && d.y > lavaY()) light(d); }
        for (auto& d : decor) if (d.on && lavaNow > 1 && groundY(d.x) > lavaY() + 6) d.on = false;
        parachute(dt);
        for (size_t i = 0; i < fuses_.size();) { if ((fuses_[i].t -= dt) > 0) { ++i; continue; } const Fuse f = fuses_[i]; fuses_.erase(fuses_.begin() + (long)i); burst(f.x, f.y, f.r, f.damage, f.size, -1); }
        for (size_t i = 0; i < units.size(); ++i) die(i, dt);
        switch (phase)
        {
        case Deal: if (beat >= due_) beginRound(); break;
        case Aim: if (!human()) think(); break;
        case Drive: driving(dt); break;
        case Armed: if (beat >= due_) launch(); break;
        case Flight: fly(dt); break;
        case Settle: settle(); break;
        case Over: break;
        }
    }
    // the dotted line: n places, one every `every` seconds
    int guide(int n, float every, Place* out) const { Bomb s = muzzle(me(), 0); if (s.kind == wSeeker || s.kind == wCluster) s.kind = wShell; for (int i = 0; i < n; ++i) { for (int k = 0; k < 6; ++k) { const End e = move(s, every / 6); if (e != Going && e != Top) return i; } out[i] = { (int)s.x, (int)s.y }; } return n; }
    // for the tests
    float miss(const Unit& who, int angle, int power, const Unit& at) const { Unit u = who; u.angle = angle; u.power = power; return tryShot(u, at); }

private:
    enum End { Going, OnGround, OnUnit, Top, Out };
    Rng rng_; double due_ = 0, thinkFrom_ = 0; std::vector<Fuse> fuses_; float goal_ = 0, before_ = 0, digT_ = 0; int tried_ = 0, bestA_ = 90, bestP_ = 50, wantA_ = 90, wantP_ = 50, shotsLeft_ = 0, replan_ = 0; float bestMiss_ = 1e9f; bool told_ = false, slid_ = false, sliding_ = true, meteor_ = false, dug_ = false;

    void tell(Event::Kind k, float x, float y, float a = 0, float b = 0) { if (events.size() < 400) events.push_back({ k, x, y, a, b }); }
    static double grid(double b, double d) { return std::ceil(b / d + 1e-6) * d; }
    void changed(int a, int b) { dirty0 = std::min(dirty0, std::max(0, a)); dirty1 = std::max(dirty1, std::min(FieldW, b)); sliding_ = true; }

    Unit player(const Loadout& l, int side) const
    {
        Unit u; u.kind = kPlayer; u.side = side; u.most = u.hp = l.hp(); u.shield = u.shieldMost = l.shield(); u.damage = l.damage(); u.fuel = l.fuel(); for (int w = 0; w < Weapons; ++w) u.ammo[(size_t)w] = l.ammo(w); return u;
    }
    void add(int k, float x)
    {
        if ((int)units.size() >= Most) return;
        Unit u; const KindInfo& i = tz::kind(k); u.kind = k; u.side = 1; u.x = x; u.most = u.hp = std::round(i.hp * (mode == Endless ? 1 + .05f * (float)(wave - 1) : 1.f)); u.angle = 120; u.damage = mode == Mission ? tz::level(level).hurt : std::min(1.4f, .6f + .05f * (float)wave);
        for (auto& a : u.ammo) a = -1;
        if (k == kFrost) u.shield = u.shieldMost = 24;
        if (i.flies) { u.homeY = i.boss ? 215.f : 170.f + (float)rng_.below(90); u.y = -80; u.angle = 250; }
        units.push_back(u);
    }
    void deal()
    {
        gravity = tz::world(world).gravity; lava = lavaNow = tz::world(world).lava; round = 0; turn = 0; fuses_.clear(); drums.clear(); decor.clear(); crate = {}; trace.clear(); for (auto& b : bombs) b.on = false; won = false; units.resize(mode == Duel ? 2 : 1);
        const Level* l = mode == Mission ? &tz::level(level) : nullptr; makeGround(l ? l->shape : rng_.below(6));
        if (l) { for (auto& f : l->foes) if (f.kind) add(f.kind, (float)f.x); static const float share[] = { 1, 1, .74f, .56f, .46f }; const float k = share[std::min<size_t>(4, units.size() - 1)]; for (auto& u : units) if (u.side == 1) u.damage *= k; }      // a group hits less hard, each of them
        else if (mode == Endless)
        {
            if (wave % 5 == 0) add(kCrusher + std::min(4, wave / 5 - 1) % 5, 880); else { int budget = 1 + wave / 2, x = 640 + rng_.below(60); while (budget > 0 && units.size() < 5) { static const int cost[] = { 0, 1, 1, 2, 3, 2, 2 }; const int k = 1 + rng_.below(std::min(6, 2 + wave / 2)); if (cost[k] > budget) { if (rng_.below(3) == 0) --budget; continue; } budget -= cost[k]; add(k, (float)x); x += 110; } if (units.size() < 2) add(kScout, 800); for (auto& u : units) if (u.side == 1) u.damage /= std::sqrt((float)units.size() - 1); }
        }
        place(units[0], 90.f + (float)rng_.below(60)); if (mode == Duel) place(units[1], FieldW - 90.f - (float)rng_.below(60));
        for (size_t i = mode == Duel ? 2 : 1; i < units.size(); ++i) if (!units[i].info().flies) place(units[i], units[i].x);
        for (auto& u : units) if (u.kind == kPlayer) { u.weapon = u.ammo[(size_t)u.weapon] ? u.weapon : 0; u.fuel = load.fuel(); u.shield = u.shieldMost; }
        if (l) { for (int x : l->drums) if (x) drums.push_back({ (float)x, groundY((float)x), 0, true }); } else for (int k = rng_.below(3); k-- > 0;) { const float x = 420.f + (float)rng_.below(300); drums.push_back({ x, groundY(x), 0, true }); }
        for (int k = 0; k < 40 && decor.size() < 9; ++k) { const float x = 24.f + (float)rng_.below(FieldW - 48); bool ok = std::fabs(h[(size_t)x + 12] - h[(size_t)x - 12]) < 26 && groundY(x) < lavaY() - 4; for (auto& u : units) ok = ok && (u.info().flies || std::fabs(u.x - x) > u.info().r + 34); for (auto& d : drums) ok = ok && std::fabs(d.x - x) > 40; for (auto& d : decor) ok = ok && std::fabs(d.x - x) > 46; if (ok) decor.push_back({ x, rng_.below(5) < 3 ? 0 : 1, true }); }
        phase = Deal; due_ = grid(beat + 3, 4); message = mode == Endless ? "WAVE " + std::to_string(wave) : mode == Duel ? "DUEL" : "MISSION " + std::to_string(level + 1); newWind(); dirty0 = 0; dirty1 = FieldW;
        for (int i = 0; i < 900; ++i) slide(1 / 60.f);       // no loose earth at the start
        for (auto& u : units) if (!u.info().flies) u.y = groundY(u.x);
        for (auto& d : drums) d.y = groundY(d.x);
    }
    void makeGround(int shape)
    {
        const float a = 40 + 50 * rng_.unit(), b = 20 + 34 * rng_.unit(), c = 8 + 12 * rng_.unit(), p = rng_.unit() * 2 * Pi, q = rng_.unit() * 2 * Pi, s = rng_.unit() * 2 * Pi, base = world == 3 ? 200.f : 172.f;
        for (int i = 0; i <= FieldW; ++i)
        {
            const float u = (float)i / FieldW, m = u - .5f; float y = base + a * std::sin(u * 5 + p) * .6f + b * std::sin(u * 11 + q) + c * std::sin(u * 27 + s) + 3 * std::sin(u * 71 + p);
            if (shape == 0) y += 170 * std::exp(-m * m * 34);                                         // a hill between them
            if (shape == 1) y += 110 * (4 * m * m) - 34;                                              // a valley
            if (shape == 2) y += 140 * std::exp(-(m + .12f) * (m + .12f) * 130) + 110 * std::exp(-(m - .16f) * (m - .16f) * 160);     // two peaks
            if (shape == 3) y += 80 * (m > 0 ? 1 : -1) * std::min(1.f, std::fabs(m) * 6);             // they sit high
            if (shape == 4) y += 80 * (m < 0 ? 1 : -1) * std::min(1.f, std::fabs(m) * 6);             // you sit high
            if (shape == 5) y += 26 * std::floor(3 * std::sin(u * 9 + q) + .5f);                      // steps
            h[(size_t)i] = std::max(world == 3 ? 60.f : 70.f, std::min(High - 90, y));
        }
        // the ends stay dry: lava must not drown a place where a tank starts
        if (world == 3) for (int i = 0; i <= FieldW; ++i) { const float e = std::max(0.f, 1 - std::fabs((float)i - 120) / 150) + std::max(0.f, 1 - std::fabs((float)i - 880) / 260); const float pool = ((float)i - 440) / 80; h[(size_t)i] = std::max(std::max(56.f, h[(size_t)i] - 150 * std::exp(-pool * pool)), 84 + 96 * std::min(1.f, e) - 40 * std::max(0.f, 1 - 1.5f * e)); }
        for (int k = 0; k < 6; ++k) for (int i = 1; i < FieldW; ++i) h[(size_t)i] = (h[(size_t)i - 1] + 2 * h[(size_t)i] + h[(size_t)i + 1]) / 4;
    }
    void place(Unit& u, float x)                             // a level spot to park on, with soft ends
    {
        const int w = (int)u.info().r + 14, c = (int)x; float m = 0; int n = 0; for (int i = std::max(0, c - w); i <= std::min(FieldW, c + w); ++i, ++n) m += h[(size_t)i]; m /= (float)n; if (lava > 0) m = std::max(m, lava + 26);
        for (int i = std::max(0, c - 2 * w); i <= std::min(FieldW, c + 2 * w); ++i) { const float d = std::max(0.f, (float)(std::abs(i - c) - w) / (float)w), k = d * d * (3 - 2 * d); h[(size_t)i] = m + (h[(size_t)i] - m) * k; }
        u.x = x; u.y = groundY(x); u.vy = u.fell = u.tilt = 0;
    }
    void newWind() { const int most = mode == Mission && !tz::level(level).wind ? 0 : tz::world(world).wind; wind = most ? rng_.below(2 * most + 1) - most : 0; }

    // ----- whose turn
    void beginRound()                                        // before the player's turn: weather, meteors, a crate
    {
        turn = 0; ++round; if (round > 1) newWind();
        if (mode != Duel && !crate.on && (round == 2 || (round > 2 && round % 3 == 0))) { crate = { 200.f + (float)rng_.below(520), -60, true, false, units[0].hp < units[0].most * .6f ? 0 : rng_.below(3) }; tell(Event::CrateDrop, crate.x, 0); }
        if (world == 4 && round > 1 && !meteor_ && rng_.below(2)) { meteor_ = true; for (auto& b : bombs) b.on = false; Bomb& b = bombs[0]; b = {}; b.on = true; b.kind = wShell; b.owner = -1; b.x = 260.f + (float)rng_.below(560); b.y = -40; b.vx = (float)(rng_.below(160) - 80); b.vy = 160; b.damage = .7f; b.stage = 9; phase = Flight; turn = -1; told_ = true; message = "METEOR!"; snap(b); return; }
        meteor_ = false; beginTurn(0);
    }
    void beginTurn(int t)
    {
        turn = t; Unit& u = units[(size_t)t]; told_ = false; tried_ = 0; bestMiss_ = 1e9f; thinkFrom_ = beat; shotsLeft_ = u.info().shots; before_ = total(1 - u.side); dug_ = false; digT_ = 0;
        if (!u.info().flies && lavaNow > 1 && u.y > lavaY() + 4) { hurt(u, 14, true); tell(Event::Burn, u.x, u.y); if (u.hp <= 0) { phase = Settle; due_ = beat + 1; told_ = true; message = "TOO HOT!"; return; } }
        if (human()) { u.fuel = load.fuel(); if (u.ammo[(size_t)u.weapon] == 0) u.weapon = 0; message = mode == Duel ? (t ? "PLAYER 2" : "PLAYER 1") : "YOUR TURN"; phase = Aim; tell(Event::Turn, u.x, u.y, (float)t); return; }
        message = std::string(u.info().name); for (auto& c : message) c = (char)std::toupper((unsigned char)c);
        tell(Event::Turn, u.x, u.y, 1); chooseMove(u);
    }
    void nextTurn()
    {
        if (over()) return;
        if (mode == Duel) { if (turn == 1) beginRoundDuel(); else beginTurn(1); return; }
        for (int t = turn + 1; t < (int)units.size(); ++t) if (t > 0 && !units[(size_t)t].dead) { beginTurn(t); return; }
        beginRound();
    }
    void beginRoundDuel() { ++round; newWind(); beginTurn(0); }
    float total(int side) const { float n = 0; for (auto& u : units) if (u.side == side) n += std::max(0.f, u.hp); return n; }
    bool over()
    {
        const bool lost = units[0].dead, clear = foesLeft() == 0; if (!lost && !clear) return false;
        won = clear && !lost; phase = Over; message.clear(); tell(won ? Event::Won : Event::Lost, units[0].x, units[0].y); return true;
    }

    // ----- moving
    void roll(Unit& u, float dt, int d)
    {
        if (u.fuel <= 0 || !d) return;
        const float v = 90 * dt * (float)d, slope = (groundY(u.x + v * 8) - groundY(u.x)) / (std::fabs(v) * 8 + 1e-6f), to = u.x + v; if (to < 24 || to > FieldW - 24 || slope < -1.9f) { u.fuel = std::max(0.f, u.fuel - 20 * dt); return; }
        for (auto& o : units) if (&o != &u && !o.dead && !o.info().flies && std::fabs(to - o.x) < o.info().r + u.info().r + 6 && std::fabs(to - o.x) < std::fabs(u.x - o.x)) return;
        u.x = to; u.fuel -= std::fabs(v) * (slope < 0 ? 1 - slope * .8f : 1.f); if (u.y > groundY(u.x)) u.y = groundY(u.x);
        if (newStep) tell(Event::Tread, u.x, u.y, (float)step16);
    }
    void chooseMove(Unit& u)
    {
        phase = Drive; goal_ = u.x; u.fuel = 150;
        if (u.kind == kStatic || u.kind == kMagma || u.kind == kFrost) bossTrick(u);
        if (u.kind == kDrill) { for (int k = 0; k < 30; ++k) { goal_ = 430.f + (float)rng_.below(560); if (std::fabs(goal_ - u.x) > 160) break; } tell(Event::Dig, u.x, u.y); return; }
        if (u.info().fixed) return;
        if (u.info().flies) { goal_ = std::max(420.f, std::min(1000.f, u.x + (float)(rng_.below(360) - 180))); return; }
        const float d = units[0].x < u.x ? -1.f : 1.f;
        if (u.kind == kCrusher) goal_ = std::max(units[0].x + 120, u.x + d * 62); else if (u.kind == kScout) goal_ = u.x + (rng_.below(2) ? 1.f : -1.f) * (float)(50 + rng_.below(70)); else if (rng_.below(3) == 0) goal_ = u.x + (rng_.below(2) ? 1.f : -1.f) * (float)(30 + rng_.below(50));
        goal_ = std::max(330.f, std::min(FieldW - 40.f, goal_)); if (lavaNow > 1 && groundY(goal_) > lavaY() - 14) goal_ = u.x;
    }
    void bossTrick(Unit& u)
    {
        if (u.kind == kFrost && u.shield < u.shieldMost) { u.shield = u.shieldMost; tell(Event::Block, u.x, middleY(u), 1); }
        if (u.kind == kMagma && lava < 150) { lava += 11; tell(Event::Rise, u.x, u.y); }
        if (u.kind == kStatic && u.called < 2 && u.hp < u.most * (u.called ? .36f : .7f)) { ++u.called; const float x = u.x > 700 ? u.x - 230 : u.x + 210; add(u.called == 1 ? kChopper : kTrooper, x); Unit& n = units.back(); if (!n.info().flies) n.y = -40; tell(Event::Call, x, 100); }
    }
    void driving(float dt)
    {
        Unit& u = units[(size_t)turn];
        if (u.kind == kDrill)
        {
            digT_ += dt; if (!dug_) { u.sink = std::min(110.f, digT_ * 150); if (digT_ > .85f) { dug_ = true; u.x = goal_; u.y = groundY(u.x); u.vy = u.fell = 0; tell(Event::Dig, u.x, u.y); } } else { u.sink = std::max(0.f, u.sink - 150 * dt); if (u.sink <= 0) toAim(); }
            return;
        }
        const float d = goal_ - u.x; digT_ += dt;
        if (u.info().flies) { u.x += std::max(-150 * dt, std::min(150 * dt, d * 3 * dt)); if ((std::fabs(d) < 6 && std::fabs(u.y - u.homeY) < 8) || digT_ > 3) toAim(); return; }
        const float was = u.x; if (std::fabs(d) > 2) roll(u, dt, d > 0 ? 1 : -1);
        if (std::fabs(goal_ - u.x) <= 2 || u.x == was || digT_ > 3) toAim();
    }
    void toAim() { phase = Aim; tried_ = 0; bestMiss_ = 1e9f; thinkFrom_ = beat; chooseWeapon(units[(size_t)turn]); }
    void stand(Unit& u, float dt)
    {
        u.kick = std::max(0.f, u.kick - dt * 5); u.flash = std::max(0.f, u.flash - dt * 4);
        if (u.info().flies) { if (!u.dead) { u.y += (u.homeY - u.y) * std::min(1.f, dt * 2.4f); u.tilt = 0; } return; }
        const float g = groundY(u.x);
        if (u.y < g - .5f) { u.vy += std::max(300.f, gravity) * dt; const float d = std::min(g - u.y, u.vy * dt); u.y += d; u.fell += d; }
        else { if (u.fell > 70 && phase != Deal && !u.dead) { hurt(u, std::min(20.f, (u.fell - 70) * .18f), true); tell(Event::Tread, u.x, u.y); } u.y = g; u.vy = u.fell = 0; }
        const float w = u.info().r * .7f, want = std::atan2(groundY(u.x + w) - groundY(u.x - w), 2 * w); u.tilt += (std::max(-.7f, std::min(.7f, want)) - u.tilt) * std::min(1.f, dt * 12);
    }
    void parachute(float dt)
    {
        if (!crate.on) return;
        const float g = surfaceY(crate.x); if (!crate.down) { crate.y += 74 * dt; if (crate.y >= g) { crate.y = g; crate.down = true; } } else crate.y = std::min(g, crate.y + 200 * dt);
        if (crate.down && lavaNow > 1 && groundY(crate.x) > lavaY()) { crate.on = false; tell(Event::CrateLost, crate.x, crate.y); return; }
        if (std::fabs(units[0].x - crate.x) < 34 && std::fabs(units[0].y - crate.y) < 44) take();
    }
    void take()
    {
        crate.on = false; Unit& p = units[0]; float n = 0; if (crate.gives == 0) { n = std::min(p.most - p.hp, 35.f); p.hp += n; } else if (crate.gives == 1) { n = (float)(30 + 10 * world); coins += (int)n; } else { for (int w = 1; w < Weapons; ++w) if (load.owns[(size_t)w]) { ++p.ammo[(size_t)w]; ++n; } }
        tell(Event::CrateGot, crate.x, crate.y, (float)crate.gives, n);
    }

    // ----- ground
    void slide(float dt)                                     // earth slides, it does not jump
    {
        if (!sliding_) return;
        bool any = false; const float most = 300 * dt; int a = FieldW, b = 0;
        for (int i = 0; i < FieldW; ++i) { const float d = h[(size_t)i + 1] - h[(size_t)i], over = std::fabs(d) - Steep; if (over <= .02f) continue; const float m = std::min(over * .5f, most) * (d > 0 ? 1.f : -1.f); h[(size_t)i] += m; h[(size_t)i + 1] -= m; any = any || over > .3f; a = std::min(a, i); b = std::max(b, i + 1); }
        if (a <= b) { dirty0 = std::min(dirty0, a); dirty1 = std::max(dirty1, b); }
        sliding_ = any;
    }
    void carve(float x, float y, float r, float down)
    {
        for (int i = std::max(0, (int)(x - r)); i <= std::min(FieldW, (int)(x + r)); ++i) { const float dx = (float)i - x; if (std::fabs(dx) >= r) continue; const float half = std::sqrt(r * r - dx * dx), top = y - half, bottom = y + half + down, cut = bottom - std::max(top, FieldH - h[(size_t)i]); if (cut > 0) h[(size_t)i] = std::max(Low, h[(size_t)i] - cut); }      // what was above falls in
        changed((int)(x - r) - 1, (int)(x + r) + 1);
    }
    void heap(float x, float r) { for (int i = std::max(0, (int)(x - r)); i <= std::min(FieldW, (int)(x + r)); ++i) { const float dx = (float)i - x; if (std::fabs(dx) < r) h[(size_t)i] = std::min(High, h[(size_t)i] + std::sqrt(r * r - dx * dx) * .95f); } changed((int)(x - r) - 1, (int)(x + r) + 1); for (auto& u : units) if (!u.info().flies) u.y = std::min(u.y, groundY(u.x)); }

    // ----- shooting
    void arm() { Unit& u = units[(size_t)turn]; if (u.ammo[(size_t)u.weapon] == 0) u.weapon = 0; phase = Armed; tell(Event::Load, u.x, u.y); due_ = lock ? grid(beat, .25) : beat; }
    Bomb muzzle(const Unit& u, float spread) const
    {
        Bomb s; s.on = true; s.kind = u.weapon; s.owner = (int)(&u - units.data()); s.damage = u.damage; float px, py; pivot(u, px, py); const float a = ((float)u.angle + spread) * Pi / 180, v = 60 + (float)u.power * 7.6f, b = barrel(u);
        s.vx = std::cos(a) * v; s.vy = -std::sin(a) * v; s.x = px + std::cos(a) * b; s.y = py - std::sin(a) * b; s.seek = units[0].x;
        if (u.side == 0) { float far = 1e9f; for (auto& o : units) if (o.side != u.side && !o.dead) { const float d = std::fabs(o.x - u.x - s.vx * 1.6f); if (d < far) { far = d; s.seek = o.x; } } }
        return s;
    }
    void launch()
    {
        Unit& u = units[(size_t)turn]; const int n = u.weapon == wTriple ? 3 : 1; for (auto& b : bombs) b.on = false; const int own = turn;
        for (int i = 0; i < n; ++i) { Bomb& b = bombs[(size_t)i]; b = muzzle(u, n == 3 ? (i == 0 ? 0.f : i == 1 ? 4.f : -4.f) : 0.f); b.owner = own; snap(b); }
        if (u.ammo[(size_t)u.weapon] > 0) --u.ammo[(size_t)u.weapon];
        ++u.shots; u.kick = 1; --shotsLeft_; tell(Event::Launch, bombs[0].x, bombs[0].y, (float)n, (float)u.angle); phase = Flight; trace.clear(); traceT_ = 0; message.clear();
    }
    End move(Bomb& s, float dt) const                        // exact for free flight, so a prediction and the real thing agree
    {
        s.age += dt;
        if (s.kind == wRoller && s.stage == 1)
        {
            const float slope = (groundY(s.x + 8) - groundY(s.x - 8)) / 16; s.vx += slope * 560 * dt; s.vx *= 1 - .5f * dt; s.x += s.vx * dt; s.y = groundY(s.x) - 7;
            if (hits(s)) return OnUnit;
            if (s.x < 4 || s.x > FieldW - 4) return Out;
            return std::fabs(s.vx) < 14 || s.age > 4.5f || s.y > lavaY() ? OnGround : Going;
        }
        float ax = s.stage == 9 ? 0 : (float)wind * 9; const float up = s.vy; if (s.kind == wSeeker && s.stage == 1) ax += std::max(-460.f, std::min(460.f, (s.seek - s.x) * 2.4f - s.vx * 1.6f));
        s.x += s.vx * dt + .5f * ax * dt * dt; s.y += s.vy * dt + .5f * gravity * dt * dt; s.vx += ax * dt; s.vy += gravity * dt;
        if (s.x < -70 || s.x > FieldW + 70 || s.age > 14 || s.y > FieldH) return Out;
        if (hits(s)) return OnUnit;
        if (s.x >= 0 && s.x <= FieldW && s.y >= surfaceY(s.x)) return OnGround;
        return up < 0 && s.vy >= 0 && s.stage == 0 && (s.kind == wCluster || s.kind == wSeeker) ? Top : Going;
    }
    bool hits(const Bomb& s) const
    {
        for (size_t i = 0; i < units.size(); ++i) { const Unit& u = units[i]; if (u.dead || ((int)i == s.owner && s.age < .25f)) continue; const float r = u.info().r + 3, dx = s.x - u.x, dy = s.y - middleY(u); if (dx * dx + dy * dy < r * r) return true; }
        for (auto& d : drums) if (d.on && std::fabs(s.x - d.x) < 14 && s.y > d.y - 32 && s.y < d.y + 4) return true;
        return crate.on && std::fabs(s.x - crate.x) < 18 && s.y > crate.y - 30 && s.y < crate.y + 3;
    }
    void snap(Bomb& s) const                                 // land on the beat
    {
        s.rate = 1; if (!lock) return;
        Bomb t = s; float sec = 0; End e; do { e = move(t, 1 / 120.f); sec += 1 / 120.f; } while (e == Going && sec < 14);
        const double beats = sec / spb, g = beats < .6 ? .25 : .5; double at = std::floor((beat + beats) / g + .5) * g; if (at - beat < std::min(.1, beats * .4)) at += .25;
        s.rate = (float)std::max(.5, std::min(1.8, beats / (at - beat)));
    }
    void fly(float dt)
    {
        if ((sliding_ || slid_) && ++replan_ >= 12) { replan_ = 0; slid_ = sliding_; for (auto& b : bombs) if (b.on) snap(b); }
        int up = 0;
        for (int i = 0; i < Bombs; ++i)
        {
            Bomb& s = bombs[(size_t)i]; if (!s.on) continue;
            ++up; if (newStep && (up == 1 || (step16 + i) % 2 == 0)) tell(Event::Flight, s.x, s.y, 1 - s.y / FieldH, (float)i);
            const End e = move(s, dt * s.rate); if (e != Going) { happen(s, i, e); slid_ = true; for (auto& b : bombs) if (b.on) snap(b); }
        }
        if (bombs[0].on && turn == 0 && trace.size() < 60 && (traceT_ += dt) > .06f) { traceT_ = 0; trace.push_back({ (int)bombs[0].x, (int)bombs[0].y }); }
        if (!up) { phase = Settle; due_ = beat + .5; }
    }
    void happen(Bomb& s, int index, End e)
    {
        const WeaponInfo& w = weapon(s.kind); if (e == Out) { s.on = false; return; }
        if (e == Top)
        {
            s.stage = 1; if (s.kind == wSeeker) { tell(Event::Split, s.x, s.y, 1); return; }
            tell(Event::Split, s.x, s.y); const Bomb from = s; int k = 0; for (int j = 0; j < Bombs && k < 5; ++j) if (j == index || !bombs[(size_t)j].on) { bombs[(size_t)j] = from; bombs[(size_t)j].vx = from.vx + (float)(k - 2) * 44; bombs[(size_t)j].vy = -30.f * (float)(k & 1); ++k; } return;
        }
        if (s.kind == wRoller && s.stage == 0 && e == OnGround && s.y < lavaY() - 1) { s.stage = 1; s.age = .3f; s.vx = s.vx * .55f + (s.vx > 0 ? 60.f : -60.f); s.vy = 0; s.y = groundY(s.x) - 7; tell(Event::Bounce, s.x, s.y); return; }
        if (s.kind == wBouncer && e == OnGround && s.hops < 2 && s.y < lavaY() - 1)
        {
            const float slope = (groundY(s.x + 10) - groundY(s.x - 10)) / 20; tell(Event::Bounce, s.x, s.y, (float)s.hops); burst(s.x, s.y, w.radius * .7f, w.damage * .6f * s.damage, 0, s.owner); ++s.hops; s.y = groundY(s.x) - 4; s.vy = -std::fabs(s.vy) * .6f - 60; s.vx = s.vx * .8f + slope * 90; s.age = .3f; return;
        }
        s.on = false; if (s.kind == wDirt && s.stage != 9) { heap(s.x, w.radius); tell(Event::Earth, s.x, groundY(s.x), w.radius); return; }
        if (s.kind == wDigger) carve(s.x, s.y, w.radius, 110);
        burst(s.x, s.y, w.radius, w.damage * s.damage, w.size, s.owner);
    }
    void light(Drum& d) { d.on = false; fuses_.push_back({ d.x, d.y - 14, .10f, 88, 46, 2 }); tell(Event::Drum, d.x, d.y); }
    void burst(float x, float y, float r, float damage, int size, int owner)
    {
        carve(x, y, r, 0); float all = 0; const float late = round > 14 ? 1.6f : 1.f;      // long fights get short
        for (size_t i = 0; i < units.size(); ++i)
        {
            Unit& u = units[i]; if (u.dead || u.sink > 60) continue;
            const float d = std::hypot(u.x - x, middleY(u) - y) - u.info().r; if (d >= r) continue;
            float n = damage * late * (d <= 0 ? 1.f : 1 - .75f * d / r); if (owner >= 0 && owner < (int)units.size() && units[(size_t)owner].side == u.side) n *= .5f;       // own side: half
            hurt(u, n, false); all += n;
        }
        for (auto& d : drums) if (d.on && std::hypot(d.x - x, d.y - 14 - y) < r + 12) light(d);
        for (auto& d : decor) if (d.on && std::hypot(d.x - x, groundY(d.x) - 16 - y) < r + 10) { d.on = false; tell(Event::Decor, d.x, groundY(d.x) - 20, (float)d.pic); }
        if (crate.on && std::hypot(crate.x - x, crate.y - 14 - y) < r + 16) { if (owner == 0) take(); else { crate.on = false; tell(Event::CrateLost, crate.x, crate.y); } }
        tell(Event::Boom, x, y, (float)size, all);
    }
    void hurt(Unit& u, float n, bool plain)
    {
        if (!plain && u.shield > 0) { const float s = std::min(u.shield, n); u.shield -= s; n -= s; tell(Event::Block, u.x, middleY(u), 0, s); if (n < .5f) return; }
        n = std::round(n); if (n < 1) return;
        u.hp = std::max(0.f, u.hp - n); u.flash = 1; tell(Event::Hurt, u.x, middleY(u) - u.info().r, n, (float)(&u - units.data()));
    }
    void die(size_t i, float dt)
    {
        Unit& u = units[i]; if (u.hp > 0 || u.dead) return;
        u.dying += dt; const float all = u.info().boss ? 1.5f : .32f; if (u.info().boss && (int)(u.dying * 7) != (int)((u.dying - dt) * 7)) tell(Event::Boom, u.x + rng_.both() * 50, middleY(u) + rng_.both() * 34, 1, 0);
        if (u.dying < all) return;
        u.dead = true; const float x = u.x, y = middleY(u); const bool foe = u.side == 1 && mode != Duel; if (foe) { coins += u.info().pay; ++kills; } tell(Event::Kill, x, y, (float)i, foe ? (float)u.info().pay : 0); burst(x, y, u.info().boss ? 74 : 40, 14, u.info().boss ? 3 : 2, -1);
        if (u.info().boss) for (auto& o : units) if (o.side == u.side) o.hp = 0;               // his helpers go with him
    }
    bool quiet() const { if (!fuses_.empty() || (sliding_ && beat < due_ + 6)) return false; for (auto& u : units) if ((u.hp <= 0 && !u.dead) || (u.vy > 0 && !u.info().flies)) return false; return true; }
    void settle()
    {
        if (beat < due_ || !quiet()) return;
        if (units[0].dead || foesLeft() == 0) { over(); return; }
        if (!told_)
        {
            told_ = true; const int side = units[(size_t)std::max(0, turn)].side; const int dealt = (int)std::lround(before_ - total(1 - side)); message = dealt > 0 ? (human() ? (dealt >= 50 ? "SUPER HIT! " : "HIT! ") : "OUCH! ") + std::to_string(dealt) : human() ? "MISSED" : ""; due_ = grid(beat + (message.empty() ? 0 : .75), .5); return;
        }
        if (turn >= 0 && !human() && shotsLeft_ > 0 && !units[(size_t)turn].dead) { told_ = false; before_ = total(0); toAim(); return; }
        nextTurn();
    }

    // ----- the enemy gunners
    void chooseWeapon(Unit& u)
    {
        static const std::vector<int> pool[Kinds] = { {}, { wShell, wShell, wTriple }, { wShell, wShell, wBouncer, wTriple }, { wShell, wCluster, wShell, wDigger }, { wShell, wRoller, wShell, wBig }, { wShell, wShell, wTriple }, { wShell, wTriple, wShell },
            { wShell, wTriple, wBig }, { wDigger, wRoller, wShell, wSeeker }, { wCluster, wSeeker, wShell }, { wTriple, wCluster, wShell, wBouncer }, { wSeeker, wCluster, wShell, wBig } };
        const auto& p = pool[u.kind]; u.weapon = u.info().boss ? p[(size_t)(u.shots % (int)p.size())] : u.shots == 0 ? wShell : p[(size_t)rng_.below((int)p.size())]; if (u.weapon == wBig) message = "BIG ONE!";
    }
    float tryShot(const Unit& u, const Unit& at) const
    {
        Bomb s = muzzle(u, 0); s.owner = (int)turn; if (s.kind == wCluster) s.stage = 1;
        End e; float t = 0; do { e = move(s, 1 / 60.f); t += 1 / 60.f; if (e == Top) { s.stage = 1; e = Going; } } while (e == Going && t < 14);
        if (e == Out) return 900;
        float m = std::hypot(s.x - at.x, s.y - middleY(at)); if (m < at.info().r + 6) m = 0;
        for (auto& o : units) if (!o.dead && &o != &at && o.side != at.side && std::hypot(s.x - o.x, s.y - middleY(o)) < 70 + o.info().r) m += 300;      // not into a friend
        return m;
    }
    void think()
    {
        Unit& u = units[(size_t)turn]; const Unit& foe = units[0]; const bool right = foe.x > u.x, air = u.info().flies;
        if (tried_ < 110)                                     // one trial shot a step
        {
            const int keepA = u.angle, keepP = u.power; int a, p;
            if (tried_ < 60 || bestMiss_ > 800) { a = air ? 10 + rng_.below(75) : u.kind == kMortar ? 58 + rng_.below(26) : 26 + rng_.below(54); p = air ? 5 + rng_.below(80) : 25 + rng_.below(76); a = air ? (right ? 360 - a : 180 + a) : right ? a : 180 - a; }
            else { a = bestA_ + rng_.below(7) - 3; p = bestP_ + rng_.below(7) - 3; }
            p = std::max(5, std::min(100, p)); u.angle = a; u.power = p; const float m = tryShot(u, foe); if (m < bestMiss_) { bestMiss_ = m; bestA_ = a; bestP_ = p; } u.angle = keepA; u.power = keepP;
            if (++tried_ == 110)                              // now spoil it: people miss
            {
                const float s = std::max(0.f, std::min(1.f, u.info().skill + (mode == Mission ? tz::level(level).skill : -.1f + .02f * (float)wave))), calm = std::pow(.88f, (float)std::min(6, u.shots)), off = (7.5f - 5.5f * s) * calm; float ea = rng_.both() * off, ep = rng_.both() * off * 1.2f; if (u.shots == 0 && std::fabs(ea) + std::fabs(ep) < 4) ep += ep < 0 ? -4.f : 4.f;      // the first one is a warning
                wantA_ = bestA_ + (int)std::lround(ea); wantP_ = std::max(5, std::min(100, bestP_ + (int)std::lround(ep))); if (!air) wantA_ = std::max(5, std::min(175, wantA_));
            }
            return;
        }
        if (!newStep || beat < thinkFrom_ + .75) return;      // the gun turns in sixteenths
        const auto part = [](int d) { const int s = d / 2; return s ? s : (d > 0) - (d < 0); }; const int da = wantA_ - u.angle, dp = wantP_ - u.power;
        if (da) { u.angle += part(da); if (step16 % 2 == 0) tell(Event::AimTick, u.x, u.y, (float)u.angle); } else if (dp) { u.power += part(dp); if (step16 % 2 == 0) tell(Event::PowerTick, u.x, u.y, (float)u.power); } else if (step16 % 4 == 3) arm();
    }
    float traceT_ = 0;
};

} // namespace tz
