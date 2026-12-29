// web.cpp - the same game in a web page, to try it without an MPC. tools/build_web.py builds it, web/index.html shows it.
// SPDX-License-Identifier: MIT
#include "app.h"
#include <memory>
using namespace tz;
#define OUT(name) extern "C" __attribute__((export_name(#name)))
static Pack pack; static Mixer mix; static std::unique_ptr<App> app; static std::vector<uint8_t> in; static std::vector<uint32_t> rgba((size_t)(ScreenW * ScreenH)); static std::vector<float> wave(4096); static std::string text;
OUT(room) uint8_t* room(int n) { in.assign((size_t)n + 1, 0); return in.data(); }
OUT(load) int load(int n) { return pack.load(in.data(), (size_t)n); }
OUT(begin) void begin(int seed, int saved) { app = std::make_unique<App>(pack, mix, (uint32_t)seed); if (saved) app->load(reinterpret_cast<char*>(in.data())); }
OUT(pad) void pad(int n, int down) { app->key(app->controls.padCode(n), down != 0); }
OUT(key) void key(int code, int down) { app->key(code, down != 0); }
OUT(knob) void knob(int which, int steps) { app->knob(0, which, steps & 127); }
OUT(touch) void touch(int what, int x, int y) { app->touch(what, x, y); }
OUT(draw) uint32_t* draw(float dt)
{
    app->advance(dt); auto& c = app->changed;
    for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j) if (c[(size_t)i][(size_t)j]) for (int x = i * TileN; x < (i + 1) * TileN; ++x) { const uint32_t* s = app->frame.at(x, j * TileN); for (int y = 0; y < TileN; ++y) { const uint32_t v = s[y]; rgba[(size_t)((j * TileN + y) * ScreenW + x)] = 0xff000000 | (v & 0xff00) | (v >> 16 & 255) | (v & 255) << 16; } }
    return rgba.data();
}
OUT(sound) float* sound(int n) { mix.render(wave.data(), n); return wave.data(); }
OUT(light) uint32_t light(int n) { return app->lights[(size_t)n]; }
OUT(action) int action(int n) { return app->controls.find(app->controls.padCode(n)); }
OUT(save) const char* save() { if (!app->saveNow) return nullptr; app->saveNow = false; text = app->save(); return text.c_str(); }
OUT(done) int done() { return app->quit; }
