// levels.h - weapons, vehicles, upgrades, worlds and the 20 missions: every number a player can feel.
// SPDX-License-Identifier: MIT
#pragma once
#include "rules.h"

namespace tz {

constexpr int FieldW = 1080, FieldH = 736;                   // y runs down; the ground is one height for each pixel, measured from the bottom

enum Weapon { wShell, wTriple, wDigger, wDirt, wBouncer, wRoller, wCluster, wSeeker, wBig, wMelt, Weapons };
struct WeaponInfo { const char *name, *tells; int ammo; float radius, damage; int size, price; };      // ammo -1 = endless; size = explosion picture and sound
inline const WeaponInfo& weapon(int w)
{
    static const WeaponInfo t[Weapons] = {
        { "Shell", "Never runs out", -1, 44, 34, 1, 0 }, { "Triple", "Three at once", 3, 28, 19, 0, 0 }, { "Digger", "Digs a deep hole", 2, 26, 34, 0, 100 },
        { "Dirt Bomb", "Builds a wall of earth", 2, 66, 0, 0, 80 }, { "Bouncer", "Hops and bursts, 3 times", 2, 36, 24, 0, 180 }, { "Roller", "Rolls down to its target", 2, 48, 42, 1, 220 },
        { "Cluster", "Splits into five in the air", 2, 30, 18, 0, 320 }, { "Seeker", "Bends to the enemy", 2, 44, 38, 1, 420 }, { "Big One", "A big hole", 1, 84, 60, 2, 480 }, { "Meltdown", "Everything goes", 1, 130, 90, 3, 850 } };
    return t[w];
}

enum Kind { kPlayer, kScout, kTrooper, kMortar, kHeavy, kBunker, kChopper, kCrusher, kDrill, kFrost, kMagma, kStatic, Kinds };
struct KindInfo { const char *name, *pic; float hp, r, mid, gun, barrel, up; float skill; int shots, pay; bool flies, fixed, boss; };
// r and mid: the circle a shell hits, and its height. gun: height of the gun's pivot. up: height of the picture's middle. All above the wheels
inline const KindInfo& kind(int k)
{
    static const KindInfo t[Kinds] = {
        { "You", "", 100, 20, 14, 26, 34, 26, 0, 1, 0, false, false, false },
        { "Scout", "scout", 42, 17, 11, 20, 26, 20, .25f, 1, 25, false, false, false }, { "Trooper", "trooper", 62, 19, 13, 26, 34, 20, .45f, 1, 40, false, false, false },
        { "Mortar", "mortar", 58, 20, 14, 24, 24, 20, .5f, 1, 50, false, false, false }, { "Heavy", "heavy", 110, 25, 21, 36, 44, 26, .5f, 1, 80, false, false, false },
        { "Bunker", "bunker", 85, 27, 14, 31, 34, 18, .6f, 1, 60, false, true, false }, { "Chopper", "chopper", 45, 22, 0, -10, 20, 0, .4f, 1, 50, true, false, false },
        { "Colonel Crunch", "crusher", 150, 48, 36, 65, 69, 44, .35f, 1, 150, false, false, true }, { "Doctor Drill", "drill", 170, 44, 32, 60, 69, 40, .5f, 1, 200, false, false, true },
        { "Baroness Brr", "frost", 150, 46, 34, 56, 69, 46, .5f, 1, 250, false, true, true }, { "Major Magma", "magma", 230, 48, 36, 66, 58, 46, .5f, 2, 300, false, true, true },
        { "General Static", "saucer", 280, 54, 0, -18, 36, 16, .6f, 1, 500, true, false, true } };
    return t[k];
}

// ----- the garage
enum Track { tArmour, tCannon, tEngine, tSights, tShield, tRack, Tracks };
struct TrackInfo { const char *name, *tells; int most, price; };
inline const TrackInfo& track(int t)
{
    static const TrackInfo i[Tracks] = { { "Armour", "+20 health", 5, 90 }, { "Cannon", "+12% damage", 5, 110 }, { "Engine", "Drive farther", 4, 60 }, { "Sights", "Longer aim line", 4, 60 }, { "Shield", "+12 shield each mission", 4, 110 }, { "Ammo rack", "+1 shot, all weapons", 3, 170 } };
    return i[t];
}
inline int priceOf(int t, int have) { return track(t).price * (10 + have * 8) / 10 / 5 * 5; }

struct Loadout                                               // what the player drives
{
    std::array<int, Tracks> level{}; std::array<bool, Weapons> owns{}; int paint = 0;
    Loadout() { owns[wShell] = owns[wTriple] = true; }
    int total() const { int n = 0; for (int l : level) n += l; return n; }
    int tier() const { const int n = total(); return n >= 14 ? 2 : n >= 6 ? 1 : 0; }           // the tank grows
    float hp() const { return 100.f + 20 * (float)level[tArmour]; }
    float damage() const { return 1 + .12f * (float)level[tCannon]; }
    float fuel() const { return 130.f + 60 * (float)level[tEngine]; }
    int dots() const { return 5 + 3 * level[tSights]; }
    float shield() const { return 12.f * (float)level[tShield]; }
    int ammo(int w) const { return !owns[(size_t)w] ? 0 : weapon(w).ammo < 0 ? -1 : weapon(w).ammo + level[tRack]; }
};

// ----- the worlds
constexpr int Worlds = 5, PerWorld = 4, Levels = Worlds * PerWorld;
struct WorldInfo { const char* name; float gravity; int wind; float lava; uint32_t dirt, turf; int key, scale, groove, bpm, tune; };
inline const WorldInfo& world(int w)
{
    static const WorldInfo t[Worlds] = {
        { "Green Hills", 420, 3, 0, 0x4a8a48, 0x8ade4a, 2, 1, 1, 122, 12 }, { "Sunset Sands", 420, 5, 0, 0xc87040, 0xffce70, 4, 4, 2, 116, 31 }, { "Frost Peak", 420, 8, 0, 0x8cc4ea, 0xf4fcff, 7, 5, 2, 126, 45 },
        { "Mount Magma", 420, 5, 84, 0x5a4448, 0xc05a40, 0, 6, 4, 138, 58 }, { "The Moon", 240, 0, 0, 0x8a889c, 0xd8d8e6, 9, 7, 3, 112, 77 } };
    return t[w];
}

struct Foe { int kind, x; };
struct Level { const char* name; int shape, wind; std::array<Foe, 4> foes; std::array<int, 3> drums; int par, pay; float skill, hurt; const char* tells; };
// wind: 0 none, 1 the world's own. skill: added to each vehicle's own. hurt: how hard they hit
inline const Level& level(int l)
{
    static const Level t[Levels] = {
        { "First Steps", 0, 0, { { { kScout, 760 } } }, {}, 4, 100, -.15f, .55f, "One scout. Put a finger on the field to aim, then FIRE." },
        { "Blue Trooper", 1, 1, { { { kTrooper, 880 } } }, {}, 4, 130, -.15f, .6f, "The wind pushes your shells now. Watch the arrows." },
        { "Two On The Ridge", 3, 1, { { { kScout, 700 }, { kScout, 930 } } }, { { 830 } }, 5, 160, -.1f, .6f, "Shoot the red drum. It takes them both." },
        { "Colonel Crunch", 1, 1, { { { kCrusher, 900 } } }, {}, 7, 290, 0, .7f, "He drives at you every turn. Do not let him get close." },
        { "Dust Devils", 2, 1, { { { kTrooper, 760 }, { kScout, 960 } } }, {}, 6, 180, 0, .7f, "Hot sand, strong wind." },
        { "Mortar Valley", 1, 1, { { { kMortar, 690 }, { kTrooper, 940 } } }, { { 820 } }, 6, 210, 0, .7f, "Mortars shoot over any hill." },
        { "Barrel Town", 0, 1, { { { kTrooper, 700 }, { kTrooper, 860 }, { kScout, 1000 } } }, { { 640, 780, 930 } }, 6, 230, 0, .7f, "So many drums. So many bangs." },
        { "Doctor Drill", 5, 1, { { { kDrill, 860 } } }, {}, 8, 390, 0, .75f, "He digs to a new place after every shot." },
        { "Cold Start", 3, 1, { { { kBunker, 760 }, { kScout, 960 } } }, {}, 6, 230, .05f, .75f, "A bunker never moves. It hardly ever misses." },
        { "Chopper Season", 1, 1, { { { kChopper, 720 }, { kTrooper, 940 } } }, {}, 6, 260, .05f, .75f, "Look up." },
        { "White Wall", 2, 1, { { { kBunker, 620 }, { kMortar, 830 }, { kChopper, 960 } } }, { { 720 } }, 8, 290, .05f, .75f, "Dig, or shoot high." },
        { "Baroness Brr", 4, 1, { { { kFrost, 890 } } }, {}, 9, 490, .05f, .8f, "Her ice shield grows back every turn. Hit hard." },
        { "Hot Feet", 1, 1, { { { kHeavy, 860 }, { kScout, 660 } } }, {}, 7, 290, .1f, .85f, "Stay out of the lava." },
        { "Fire Rain", 5, 1, { { { kMortar, 700 }, { kChopper, 820 }, { kMortar, 980 } } }, {}, 8, 310, .1f, .85f, "It comes from above." },
        { "The Furnace", 2, 1, { { { kBunker, 640 }, { kHeavy, 820 }, { kTrooper, 1000 } } }, { { 730, 910 } }, 9, 340, .1f, .85f, "Everybody is home." },
        { "Major Magma", 1, 1, { { { kMagma, 900 } } }, {}, 10, 600, .1f, .85f, "Two shots a turn, and the lava rises." },
        { "Low Gravity", 0, 0, { { { kTrooper, 720 }, { kChopper, 840 }, { kTrooper, 980 } } }, {}, 8, 340, .15f, .9f, "Shells fly far here. Use less power. Mind the meteors." },
        { "Dark Side", 5, 0, { { { kMortar, 660 }, { kHeavy, 840 }, { kChopper, 960 } } }, { { 750 } }, 9, 360, .15f, .9f, "Nobody hears a bang up here. Well, you do." },
        { "Last Line", 2, 0, { { { kBunker, 620 }, { kHeavy, 800 }, { kChopper, 900 }, { kHeavy, 1000 } } }, { { 710 } }, 11, 420, .10f, .8f, "The last guards of the General." },
        { "General Static", 5, 0, { { { kStatic, 820 } } }, {}, 12, 1040, .10f, .82f, "He has the last tape. Switch him off." } };
    return t[l];
}

struct Place { int x, y; };
inline Place node(int l)                                     // on the map; the same places as NODES in tools/art/render.py
{
    static const Place t[Levels] = { { 110, 560 }, { 205, 470 }, { 150, 360 }, { 270, 300 }, { 385, 400 }, { 480, 490 }, { 420, 590 }, { 560, 610 }, { 650, 500 }, { 600, 390 }, { 700, 310 }, { 820, 350 }, { 900, 450 }, { 840, 560 }, { 960, 610 }, { 1080, 540 }, { 1130, 420 }, { 1040, 330 }, { 1130, 230 }, { 1010, 160 } };
    return t[l];
}

// ----- the story. who: 0 Sarge, 1 the General, 2.. a boss
struct Line { int who; const char* s; };
inline std::vector<Line> story(int l, bool after)            // before mission l, or after it was won for the first time
{
    if (!after) switch (l)
    {
        case 0: return { { 1, "Good evening. I am General Static. I have your five golden tapes. No more music!" }, { 0, "He took our beats, rookie. Every one of them." }, { 0, "Five worlds, five tapes. Here is a tank. It is a bit small. It will grow." }, { 0, "Win coins. Spend them in the garage. Now go!" } };
        case 3: return { { 2 + kCrusher, "Nobody passes Colonel Crunch! I will flatten you, and then your tape!" }, { 0, "Big mouth, big target. Hit him before he gets here." } };
        case 7: return { { 2 + kDrill, "You cannot hit what you cannot find. Hee hee!" }, { 0, "The Doctor moves under the sand. Aim fast, he never stays." } };
        case 11: return { { 2 + kFrost, "Darling, your tank is so last year. Do freeze." }, { 0, "Her shield comes back every turn. Small hits do nothing. Save the big ones for her." } };
        case 15: return { { 2 + kMagma, "HOT. HOT. HOT. BURN." }, { 0, "Not much of a talker. Keep to high ground, the lava comes up." } };
        case 19: return { { 1, "So. The little tank from the green hills." }, { 1, "Silence is perfect. One long, flat, beautiful hiss. You will not spoil it!" }, { 0, "This is it, rookie. Turn that thing off." } };
        default: return {};
    }
    switch (l)
    {
        case 3: return { { 0, "The green tape! Listen to that bass. One down." } };
        case 7: return { { 0, "The orange tape! Drums as dry as the sand. Two." } };
        case 11: return { { 0, "The blue tape! Cold, clear strings. Three." }, { 1, "Hm. You are becoming loud." } };
        case 15: return { { 0, "The red tape! It is still warm. Four." }, { 0, "The last one is on the Moon. Yes, tanks can fly there. Do not ask." } };
        case 19: return { { 1, "No... not... a melody... kssshhh..." }, { 0, "The violet tape! That is all five, rookie. No: Captain." }, { 0, "Put them on. Play them loud." } };
        default: return {};
    }
}

} // namespace tz
