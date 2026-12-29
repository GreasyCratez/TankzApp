// shots.cpp - the app without an MPC: a player plays it through its pads, every page becomes a picture (PPM), the drawing is timed.
//   shots <assets> <folder for pictures> <part>      part: pages, or w1 .. w5 (two missions of a world), endless, duel
#include "../src/app.h"
#include <chrono>
#include <fstream>
#include <iterator>
using namespace tz;
static int fails = 0, checks = 0; static std::string dir;
static void check(bool ok, const std::string& what) { ++checks; if (!ok) { ++fails; std::printf("FAIL %s\n", what.c_str()); } }
static std::vector<uint32_t> shown((size_t)(ScreenW * ScreenH));
static void shot(App& a, const std::string& n)
{
    std::ofstream f(dir + "/" + n + ".ppm", std::ios::binary); f << "P6\n1280 800\n255\n"; std::string s((size_t)1280 * 800 * 3, 0); size_t k = 0;
    for (int y = 0; y < 800; ++y) for (int x = 0; x < 1280; ++x) { const uint32_t c = *a.frame.at(x, y); s[k++] = (char)(c >> 16); s[k++] = (char)(c >> 8); s[k++] = (char)c; }
    f << s; size_t bad = 0; for (size_t i = 0; i < shown.size(); ++i) bad += (shown[i] ^ a.frame.px[i]) << 8 != 0; check(!bad, n + ": the squares that were sent make the whole picture");
}
static double worst = 0, sum = 0; static long frames = 0, tiles = 0; static std::vector<float> wave, out(1470); static Mixer mix; static float peak = 0;
static void one(App& a)
{
    const auto q = std::chrono::steady_clock::now(); a.advance(1 / 60.f); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - q).count(); if (a.playing()) { worst = std::max(worst, ms); sum += ms; ++frames; }
    for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (a.changed[(size_t)i][(size_t)j]) { if (a.playing()) ++tiles; for (int x = i * TileN; x < (i + 1) * TileN; ++x) std::copy_n(a.frame.at(x, j * TileN), TileN, &shown[(size_t)((ScreenW - 1 - x) * ScreenH + j * TileN)]); }
    mix.render(out.data(), 735); for (float f : out) { if (!std::isfinite(f)) { check(false, "sound is a number"); break; } peak = std::max(peak, std::fabs(f)); } if (wave.size() < 44100 * 2 * 45) wave.insert(wave.end(), out.begin(), out.end());
}
static void run(App& a, double sec) { for (int i = 0; i < sec * 60; ++i) one(a); }
static void hold(App& a, int act, double sec) { for (auto& e : a.controls.to) if (e.second == act) { a.key(e.first, true); run(a, sec); a.key(e.first, false); one(a); return; } check(false, "no pad for an action"); }
static void tap(App& a, int act) { hold(a, act, .017); }
static void touch(App& a, int x, int y) { a.touch(App::TouchDown, x, y); one(a); a.touch(App::TouchUp, x, y); one(a); }
static void fight(App& a, const std::string& n, bool finish, int most)
{
    run(a, 2.2); shot(a, n + "-1start"); Rng r(5); int fired = 0; bool boom = false, foe = false, fly = false; int guard = 0;
    while (a.playing() && fired <= most && ++guard < 60 * 60 * 8)
    {
        Game& g = a.game();
        if (g.aiming())
        {
            if (fired == most) break;
            const Unit* at = nullptr; for (auto& u : g.units) if (u.side != g.me().side && !u.dead) { at = &u; break; }
            if (!at) { one(a); continue; }
            Unit& me = g.me(); for (int k : { wMelt, wBig, wCluster, wSeeker, wRoller, wTriple }) if (me.ammo[(size_t)k] > 0) { me.weapon = k; break; }
            float best = 1e9f; int ba = 60, bp = 60; for (int k = 0; k < 300; ++k) { const int t = 15 + r.below(75), p = 20 + r.below(80); const float m = g.miss(me, at->x > me.x ? t : 180 - t, p, *at); if (m < best) { best = m; ba = t; bp = p; } }
            g.aim(at->x > me.x ? ba : 180 - ba, bp); if (finish) g.units[1].hp = std::min(g.units[1].hp, 60.f); run(a, .3); if (fired == 1) shot(a, n + "-2aim"); tap(a, Fire); ++fired;
        }
        one(a); if (!fly && g.phase == Game::Flight && fired) { fly = true; run(a, .5); shot(a, n + "-3fly"); } if (!boom && fly && g.phase == Game::Settle) { boom = true; run(a, .15); shot(a, n + "-4boom"); } if (!foe && !g.human() && g.phase == Game::Flight) { foe = true; run(a, .4); shot(a, n + "-5foe"); }
    }
    if (a.playing()) shot(a, n + "-6later");
}
static void toEnd(App& a) { int guard = 0; while (a.playing() && ++guard < 60 * 60 * 6) { Game& g = a.game(); if (g.aiming()) { for (auto& u : g.units) if (u.side == 1) { u.hp = 1; u.shield = 0; } fight(a, "x", true, 1); } one(a); } }
static void pages(const Pack& pack)
{
    auto p = std::make_unique<App>(pack, mix, 11); App& a = *p; run(a, 1); shot(a, "a1-title"); check(!a.coins() && a.pageName() == "title", "starts at the title");
    tap(a, Fire); check(a.pageName() == "talk", "a new campaign tells the story"); run(a, 2.6); shot(a, "a2-talk"); for (int i = 0; i < 9 && a.pageName() == "talk"; ++i) tap(a, Fire); check(a.pageName() == "map", "then the map"); run(a, .4); shot(a, "a3-map-new");
    touch(a, 205, 470); check(a.pageName() == "map", "mission 2 is shut"); tap(a, Fire); check(a.playing(), "mission 1 opens"); run(a, 2.5);
    Game& g = a.game(); check(g.aiming(), "it is the player's turn"); int was = g.me().angle; tap(a, Left); check(g.me().angle == was + 1, "a tap turns the gun one degree"); was = g.me().angle; hold(a, Left, 1.2); check(g.me().angle > was + 8, "holding turns it faster"); was = g.me().power; tap(a, Up); check(g.me().power == was + 1, "power");
    was = g.me().angle; a.knob(0, 16, 3); check(g.me().angle == was - 3, "knob 1 is the angle"); was = g.me().power; a.knob(0, 17, 125); check(g.me().power == was - 3, "knob 2 is the power"); a.knob(0, 18, 3); check(g.me().weapon == 1, "knob 3 is the weapon"); float x = g.me().x; a.knob(0, 19, 5); run(a, .5); check(g.me().x > x + 4, "knob 4 drives"); a.knob(5, 16, 9); a.knob(0, 100, 1);
    was = g.me().angle; touch(a, 40, 120); check(g.me().angle == was + 1, "the panel turns the gun"); was = g.me().power; touch(a, 160, 250); check(g.me().power == was + 1, "the panel sets the power"); was = g.me().weapon; touch(a, 160, 390); check(g.me().weapon != was, "the panel swaps"); g.me().weapon = 0;
    x = g.me().x; hold(a, Ahead, .4); check(g.me().x > x, "a pad drives"); a.touch(App::TouchDown, 700, 300); a.touch(App::TouchMove, 600, 250); a.touch(App::TouchUp, 600, 250); { float px, py; g.pivot(g.me(), px, py); const float want = std::atan2(py - 186, 400 - px) * 180 / Pi; check(std::fabs(want - (float)g.me().angle) < 1.5f, "the gun points at the finger"); }
    tap(a, Pause); run(a, .2); shot(a, "a4-paused"); check(a.pageName() == "paused", "pause"); tap(a, Fire); check(a.playing(), "go on"); touch(a, 100, 690); check(!g.aiming(), "the red button fires"); run(a, .5); toEnd(a); check(a.pageName() == "ended" && g.won, "mission 1 is won"); run(a, 2.5); shot(a, "a5-won"); check(a.reached() == 1 && a.coins() > 100, "the next mission opens, coins came in"); tap(a, Fire); check(a.pageName() == "map", "back on the map"); run(a, 1.2); shot(a, "a6-map2");
    a.begin(Game::Mission, 1); run(a, 2.5); a.game().units[0].hp = 0; a.game().units[0].dead = true; for (int i = 0; i < 60 * 40 && a.playing(); ++i) { if (a.game().aiming()) tap(a, Fire); one(a); } check(a.pageName() == "ended" && !a.game().won, "a lost mission ends"); run(a, 1); shot(a, "a7-lost");
    const int c0 = a.coins(); a.show("garage"); run(a, .3); shot(a, "b1-garage-poor"); tap(a, Fire); check(a.coins() == c0 - 90 && a.loadout().level[0] == 1, "an upgrade is bought"); a.give(9000, 13); for (int i = 0; i < 4; ++i) { tap(a, Fire); } check(a.loadout().level[0] == 5, "to the top"); tap(a, Fire); check(a.loadout().level[0] == 5, "and no farther"); tap(a, Down); tap(a, Fire); run(a, .4); shot(a, "b2-garage-tier"); tap(a, Right); tap(a, Fire); run(a, .3); shot(a, "b3-garage-weapon");
    touch(a, 46 + 3 * 80 + 30, 550); check(a.loadout().paint == 3, "paint"); for (int t = 0; t < Tracks; ++t) a.loadout().level[(size_t)t] = track(t).most; a.loadout().owns.fill(true); a.show("garage"); run(a, .3); shot(a, "b4-garage-full"); a.show("map"); run(a, 1.5); shot(a, "b5-map-13"); a.give(12345, 20); a.show("map"); run(a, .3); shot(a, "b6-map-20");
    for (int l : { 3, 7, 11, 15, 19 }) { a.talk(l, false); run(a, 3); shot(a, "c-talk" + std::to_string(l + 1)); a.talk(l, true); run(a, 1); }
    a.show("settings"); run(a, .3); shot(a, "d1-settings"); tap(a, Down); tap(a, Right); check(a.save().find("music 4") != std::string::npos, "music louder"); a.show("keys"); run(a, .3); shot(a, "d2-keys"); a.show("learn"); run(a, .2); shot(a, "d3-learn"); a.key(9 * 128 + 49, true); a.key(9 * 128 + 49, false); check(a.controls.find(9 * 128 + 49) == Fire, "a pad learned"); a.show("leave"); run(a, .3); shot(a, "d4-leave"); a.show("erase"); run(a, .3); shot(a, "d5-erase"); a.show("end"); run(a, 2); shot(a, "d6-end");
    // Q-Links: both ways alike, a stray step back is dropped, a turned hand is not, setup learns
    { QLinks q; int v = 0; double t = 0; for (int k = 0; k < 20; ++k) v += q.feed(16, 127, t += .02); check(v == -20, "left steps"); v = 0; for (int k = 0; k < 20; ++k) v += q.feed(16, 1, t += .02); check(v == 20, "right steps after left"); v = 0; for (int k = 0; k < 20; ++k) { v += q.feed(17, 127, t += .02); if (k % 4 == 3) v += q.feed(17, 1, t += .005); } check(v == -20, "stray steps are dropped"); check(q.feed(18, 65, t) == -1, "65 is left"); }
    for (int way = 0; way < 4; ++way) { std::vector<QLinks::Turn> l, r; const int lv[] = { 127, 63, 1, 65 }, rv[] = { 1, 65, 127, 1 }; for (int k = 0; k < 24; ++k) { r.push_back({ rv[way], k * .02 }); if (k % 2 || way) l.push_back({ lv[way], k * .02 }); } QLinks q; check(q.learn(l, r) && q.way == (way == 3 ? 0 : way) && q.left == (way ? 100 : 200), "setup learns way " + std::to_string(way)); int v = 0; for (auto& e : l) v += q.feed(3, e.value, e.t); check(v == -24, "a whole turn left is worth one right"); check(!q.learn(r, r), "the same twice is refused"); }
    a.show("settings"); touch(a, 500, 730); check(a.pageName() == "tune", "Q-Link setup opens"); run(a, .2); shot(a, "e1-tune-left"); for (int k = 0; k < 20; ++k) { a.knob(0, 17, 127); one(a); } run(a, 1.2); shot(a, "e2-tune-right"); for (int k = 0; k < 20; ++k) { a.knob(0, 17, 1); one(a); } run(a, 1.2); check(a.report.find("learned") != std::string::npos, "setup: " + a.report); for (int k = 0; k < 9; ++k) a.knob(0, 16, 127); run(a, .2); shot(a, "e3-tune-done"); touch(a, 520, 660); check(a.pageName() == "settings", "back to settings");
    touch(a, 860, 730); check(a.pageName() == "leave", "exit from settings"); touch(a, 640, 590); check(a.pageName() == "settings", "stay goes back to settings"); { App q(pack, mix, 3); q.show("settings"); touch(q, 860, 730); touch(q, 640, 480); check(q.quit, "exit to the MPC"); q.quit = false; q.begin(Game::Mission, 0); q.show("pause"); touch(q, 640, 474); touch(q, 860, 730); run(q, .1); shot(q, "e4-leave-battle"); touch(q, 640, 590); touch(q, 200, 733); check(q.pageName() == "paused", "and back to the battle"); }
    const std::string s = a.save(); { App b(pack, mix, 1); b.load(s); check(b.save() == s, "saved and read back"); b.load("tankz 1\nmusic 99999\nbind 99999 77\nbind -4 1\nstars 99 3\nlevel 77 1\nlevel 0 99\nown 50\nreached 1000\ncoins -5\nrubbish\n"); check(b.loadout().level[0] == 5 && b.reached() == 20, "wild numbers are cut"); b.load("\xff\xfe junk"); }
    a.show("erase"); touch(a, 640, 480); check(!a.reached() && !a.coins() && !a.loadout().total(), "start all over");
}
int main(int n, char** v)
{
    if (n < 4) return 2;
    dir = v[2]; const std::string part = v[3]; Pack pack; { std::ifstream i(std::string(v[1]) + "/art.bin", std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(i)), {}); check(pack.load(d.data(), d.size()), "art.bin"); }
    if (fails) return 1;
    if (part == "pages") pages(pack); else
    {
        App a(pack, mix, 7); Loadout& l = a.loadout(); const int w = part[0] == 'w' ? part[1] - '1' : 0; const auto strong = [&](int k) { for (int t = 0; t < Tracks; ++t) l.level[(size_t)t] = std::min(k, track(t).most); for (int i = 0; i < Weapons; ++i) l.owns[(size_t)i] = i < 2 + 2 * k; l.paint = w; };
        if (part == "endless") { strong(2); a.begin(Game::Endless, 0); for (int k = 0; k < 4 && a.playing(); ++k) { fight(a, "endless" + std::to_string(k), false, 2); for (auto& u : a.game().units) if (u.side == 1) u.hp = 1; } check(a.game().wave > 0, "waves"); }
        else if (part == "duel") { a.begin(Game::Duel, 0); fight(a, "duel", false, 9); toEnd(a); check(a.pageName() == "ended", "a duel ends"); run(a, .5); shot(a, "duel-end"); }
        else { a.give(500, w * 4 + 3); strong(w); a.begin(Game::Mission, w * 4 + 2); fight(a, part + "a", false, 3); a.begin(Game::Mission, w * 4 + 3); fight(a, part + "b", false, 4); toEnd(a); check(a.pageName() == "ended", "a boss mission ends"); run(a, 2.5); shot(a, part + "b-end"); }
    }
    check(peak > .1f && peak <= 1.f, "sound level " + std::to_string(peak)); std::ofstream w(dir + "/" + part + ".raw", std::ios::binary); for (float f : wave) { const int16_t q = (int16_t)(f * 32000); w.write(reinterpret_cast<const char*>(&q), 2); }
    std::printf("%s: %d checks, %d failed. A picture takes %.2f ms, at most %.2f; %.0f of 1000 squares new. Sound peak %.2f\n", part.c_str(), checks, fails, sum / (double)std::max(1L, frames), worst, (double)tiles / (double)std::max(1L, frames), peak); return fails != 0;
}
