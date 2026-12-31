# Tankz, the app

![Tankz](docs/screenshots/tankz-app.png)

The tank game as an **app** for standalone MPCs (an Akai "Launcher"): its own picture in the MPC's menu, not in the instrument list. The Tankz instrument is a separate plugin ([GreasyCratez/Tankz](https://github.com/GreasyCratez/Tankz)).
General Static has five golden tapes. 20 missions in 5 worlds, a boss at the end of each. Win coins, buy 6 kinds of upgrades and 8 more weapons; at 6 and 14 upgrades the tank becomes a bigger one.
Also: Endless (wave after wave, best wave kept) and 2 players on one MPC. The music is a chip band played live; shots and bangs are notes of the song.

Opening it closes the MPC software, and unsaved work is lost: that is how Akai's app format works. "Quit", or Settings > Exit to MPC, starts it again, and so does a crash.
Needs MPC OS 3.11 or later with Launchers on. Not for the MPC Sample.

**State (1.0.2, 2026-12-29):** 1.0.0 was played on an MPC Key 61 (MPC OS 3.11.0.12); 1.0.2 was tested on a PC. If a Q-Link turns badly to the left, use
Settings > Q-Link setup. Not tried on a 64-bit MPC.

## Install

1. Download `Tankz-1.0.2-MPC.zip` from the release and unzip it.
2. Copy the folder `Launchers` to the top of a USB stick or SD card, and put that in the MPC. (Is there a `Launchers` folder
   already? Put `Tankz` in it.)
3. On the MPC: Preferences > Enhancements > Enable Enhancements. Launchers must be on.
4. **Save your project first**: opening the app closes the MPC software.
5. Open the menu, go to the last page, touch "Tankz (save first)". To stop: **Quit** in the main menu, or **Settings > Exit to MPC**.

## Controls
Finger on the battlefield aims. Q-Links, top to bottom: angle, power, weapon, move. Wheel: angle. Pads: 1 / 3 angle, 2 / 6 power, 5 / 7 drive, 8 weapon, 4 fire, 16 pause. All can be changed in Settings > Controls.

## Build and test
    bash tools/art/all.sh         # Blender: build/art (minutes)
    python tools/pack.py          # tools/art/paint.py + build/art -> assets/art.bin
    python tools/build.py         # build/Launchers/Tankz and dist/Tankz-<version>-MPC.zip
    python tools/build_web.py     # build/web/Tankz.html, the same game in a browser
    python tests/look.py          # plays every kind of page through the pads; pictures in build/shots, tests/sheet.py puts them together
    bash tests/balance.sh         # a player with shaky hands plays five campaigns: how many tries each mission takes
    bash tests/rules.sh           # Linux or WSL: the same player under the memory checkers
    python3 tests/run.py          # Linux or WSL: a pretend Key 61, address and thread checkers, crashes

`src/levels.h` every number a player can feel, `src/game.h` the rules, `src/app.h` pages and drawing, `src/audio.h` + `music.h` the band. `panel.h`, `sound.h`, `main.cpp`, `canvas.h`, `pack.h` come from Pegz.

The app folder is expected at `<sdk>/plugins/Tankz/app` of the MPC plugin SDK; elsewhere, set `MPC_SDK`. `tools/art/render.py` uses models and helpers from
the instrument's `tools/render_scene.py` (`../../../tools`), which is in the instrument's repository, so re-rendering needs that folder.

## Changes

- 1.0.2: Settings has "Exit to MPC" and "Q-Link setup" (one full turn left, one right: it learns what the knobs send).
  A single stray step back is ignored. `log.txt` lists every value each knob sent.
- 1.0.1: music and effects start at 3 of 10.
- 1.0.0: 20-mission campaign, bosses, garage, Endless, 2 players.

## Contact

Found a bug? Open an issue here with the app version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, (c) 2026 GreasyCratez. Art, levels and music are our own. `stb_image.h` is public domain. Fonts: Archivo Black, Barlow (OFL). Independent project, not affiliated with inMusic or Akai.
