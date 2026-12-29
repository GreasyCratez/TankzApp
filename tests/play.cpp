// play.cpp - the rules without a screen: a bot with shaky hands plays the whole campaign, buys upgrades on the way, and tells how hard it was.   play [seed]
#include "../src/game.h"
#include <cstdio>
#include <cstdlib>
using namespace tz;
static int fails = 0; static void check(bool ok, const char* what, int l) { if (!ok) { ++fails; std::printf("FAIL mission %d: %s\n", l + 1, what); } }
struct Clock { double beat = 0; long s16 = -1; void tick(Game& g, double spb) { beat += 1.0 / Hz / spb; const long s = (long)(beat * 4); g.spb = spb; g.newStep = s != s16; s16 = s; g.step16 = s; g.beat = beat; } };
static double play(Game& g, Clock& c, Rng& r, float shaky, int l)           // seconds
{
    double t = 0; int moved = 0; const double spb = 60.0 / world(g.world).bpm; int lastRound = 0, tries = 0; float bias = 1; bool shot = false;
    while (g.phase != Game::Over && t < 1200)
    {
        c.tick(g, spb); g.step(1.f / Hz); t += 1.0 / Hz; g.events.clear();
        for (auto& u : g.units) { check(std::isfinite(u.x + u.y + u.hp) && u.x > -10 && u.x < FieldW + 10 && u.y < FieldH + 1, "a vehicle outside", l); }
        if (fails > 5) return t;
        if (!g.aiming()) { shot = false; continue; }
        if (shot) continue;
        if (g.round != lastRound) { lastRound = g.round; tries = 0; moved = 0; bias = std::pow(.82f, (float)std::min(7, g.round - 1)); if (g.me().hp < 60 && g.me().fuel > 20) moved = 40; }
        if (moved > 0) { --moved; g.drive(1.f / Hz, r.below(2) ? 1 : -1); continue; }
        const Unit* at = nullptr; for (auto& u : g.units) if (u.side == 1 && !u.dead && (!at || u.hp < at->hp)) at = &u;
        if (!at) continue;
        Unit& me = g.me(); if (tries == 0) { int w = 0; if (at->hp > 60 || at->shield > 0) for (int k : { wBig, wMelt, wSeeker, wCluster, wRoller, wBouncer, wTriple }) if (me.ammo[(size_t)k] > 0 && r.below(2)) { w = k; break; } me.weapon = w; }
        ++tries; float best = 1e9f; int ba = 60, bp = 60; for (int k = 0; k < 300; ++k) { const int a = k < 220 ? 20 + r.below(70) : ba + r.below(5) - 2, p = k < 220 ? 20 + r.below(80) : std::max(5, std::min(100, bp + r.below(5) - 2)); const float m = g.miss(me, at->x > me.x ? a : 180 - a, p, *at); if (m < best) { best = m; ba = a; bp = p; } }
        if (at->x < me.x) ba = 180 - ba;
        g.aim(ba + (int)std::lround(r.both() * shaky * bias), bp + (int)std::lround(r.both() * shaky * 1.3f * bias)); g.fire(); shot = true;
    }
    check(g.phase == Game::Over, "it ends", l); return t;
}
int main(int n, char** v)
{
    const int seed = n > 1 ? std::atoi(v[1]) : 1; Loadout l; int coins = 0; Clock c; Rng r((uint32_t)seed * 77); double all = 0; int games = 0;
    for (int m = 0; m < Levels; ++m)
    {
        int tries = 0; bool won = false; float left = 0; int rounds = 0; double sec = 0; int earned = 0;
        while (!won && tries < 12)
        {
            Game g; g.start(Game::Mission, m, l, (uint32_t)(seed * 1000 + m * 50 + tries)); sec = play(g, c, r, 6.5f, m); all += sec; ++tries; ++games; won = g.won; left = g.units[0].hp / g.units[0].most; rounds = g.round; const int e = g.coins + (won ? level(m).pay : 0); coins += e; earned += e;
            for (bool more = true; more;) { more = false; int cheap = 1 << 30, what = -1; for (int t = 0; t < Tracks; ++t) if (l.level[(size_t)t] < track(t).most && priceOf(t, l.level[(size_t)t]) < cheap) { cheap = priceOf(t, l.level[(size_t)t]); what = t; } for (int w = 0; w < Weapons; ++w) if (!l.owns[(size_t)w] && weapon(w).price * 2 / 3 < cheap) { cheap = weapon(w).price; what = 100 + w; } if (what >= 0 && coins >= cheap) { coins -= cheap; more = true; if (what >= 100) l.owns[(size_t)(what - 100)] = true; else ++l.level[(size_t)what]; } }
        }
        if (tries >= 12) check(false, "cannot be won", m);
        std::printf("%d:%2d %-17s tries %2d  rounds %2d (par %2d)  health %3.0f%%  %3.0f s  earned %4d  upgrades %2d tier %d\n", seed, m + 1, level(m).name, tries, rounds, level(m).par, left * 100, sec, earned, l.total(), l.tier());
    }
    Game g; g.start(Game::Endless, 0, l, (uint32_t)seed); double t = 0; do { t += play(g, c, r, 5, 0); if (g.won) g.nextWave(); } while (g.phase != Game::Over || (g.won && g.wave < 40)); std::printf("%d: endless to wave %d in %.0f min. Campaign %.0f min in %d games, %d coins left\n", seed, g.wave, t / 60, all / 60, games, coins);
    return fails != 0;
}
