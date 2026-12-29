"""Builds the app for the MPC: build/Launchers/Tankz and dist/Tankz-<version>-MPC.zip.   python tools/build.py"""
import json, os, shutil, struct, subprocess, sys, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
PROJ = Path(__file__).resolve().parents[1]; SDK = Path(os.environ.get("MPC_SDK", PROJ.parents[2])); VERSION = "1.0.2"
ZIG = [str(SDK / ".sdk-tools/zigenv" / ("Scripts/python.exe" if os.name == "nt" else "bin/python")), "-m", "ziglang"]
TARGETS = {"arm32": ("arm-linux-gnueabihf.2.31", "cortex_a17", 1, 40), "arm64": ("aarch64-linux-gnu.2.31", "cortex_a55", 2, 183)}      # as the SDK's plugins
FLAGS = "-std=c++17 -O3 -Wall -Wextra -Werror -ffunction-sections -Wl,--gc-sections -Wl,-s".split()
README = """TANKZ - a tank game for your MPC

General Static has your five golden tapes. Drive a small tank through five worlds and get them back. Win coins, build a bigger tank.

It is an app, not an instrument. It needs MPC OS 3.11 or later on a standalone MPC. It does not run on the MPC Sample.

INSTALL
1. Copy the folder "Launchers" to the top of a USB stick or SD card, and put that in the MPC. (Is there a Launchers folder already? Put "Tankz" in it.)
2. On the MPC: Preferences > Enhancements > Enable Enhancements. Launchers must be on.

PLAY
1. SAVE YOUR PROJECT. The MPC software closes while you play. Work that is not saved is lost.
2. Open the menu, go to the last page, touch "Tankz (save first)".
3. To stop: Quit in the main menu, or Settings > Exit to MPC. The MPC software starts again.

AIM      a finger on the battlefield. Or Q-Links, top to bottom: angle, power, weapon, move. The wheel turns the gun.
         Is a Q-Link bad to the left? Settings > Q-Link setup.
FIRE     the red button on the screen, or pad 4. Hold it in an enemy turn to go faster.
PADS     1 and 3 angle, 2 and 6 power, 5 and 7 drive, 8 weapon, 16 pause. Change them in Settings > Controls.

CAMPAIGN 20 missions in 5 worlds, a boss at the end of each world. Up to 3 stars for each mission.
GARAGE   6 upgrades and 8 more weapons. At 6 and at 14 upgrades you get a new tank.
ENDLESS  wave after wave, with the tank from your campaign.
2 PLAYERS on one MPC, in turns.

tankz.txt in this folder has your campaign and settings. Keep it when you update. log.txt tells about the last start.
Copyright (c) 2026 GreasyCratez, MIT license. Fonts: Archivo Black and Barlow (SIL Open Font License, see FONTS.txt).
Independent project, not affiliated with inMusic or Akai Professional.
"""


def compile_one(job):
    kind, out = job; target, cpu, bits, machine = TARGETS[kind]
    r = subprocess.run(ZIG + ["c++", "-target", target, "-mcpu=" + cpu] + FLAGS + ["src/main.cpp", "-o", str(out), "-lpthread"], cwd=PROJ, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode: return kind + ":\n" + r.stdout.decode("utf-8", "replace")
    b = out.read_bytes()[:20]; return "" if b[:4] == b"\x7fELF" and b[4] == bits and struct.unpack("<H", b[18:20])[0] == machine else kind + ": not a program for this device"


def main():
    out = PROJ / "build/Launchers/Tankz"; shutil.rmtree(out, ignore_errors=True); (out / "bin").mkdir(parents=True)
    with ThreadPoolExecutor(2) as pool: bad = [t for t in pool.map(compile_one, [(k, out / "bin" / ("tankz-" + k)) for k in TARGETS]) if t]
    if bad: print("\n".join(bad)); return 1
    text = lambda name, s: (out / name).write_text(s, encoding="utf-8", newline="\n")
    for f in ("art.bin", "button.png"): shutil.copy(PROJ / "assets" / f, out / f)
    text("launcher.json", json.dumps({"name": "Tankz (save first)", "file32": "start32.sh", "file64": "start64.sh"}, indent=2) + "\n"); text("README.txt", README)
    text("FONTS.txt", "Archivo Black\n\n" + (PROJ / "tools/fonts/OFL-ArchivoBlack.txt").read_text(encoding="utf-8") + "\n\nBarlow Semi Condensed\n\n" + (PROJ / "tools/fonts/OFL.txt").read_text(encoding="utf-8"))
    for f in (PROJ / "launcher").glob("*.sh"): text(f.name, f.read_text(encoding="utf-8"))
    (PROJ / "dist").mkdir(exist_ok=True); pack = PROJ / ("dist/Tankz-%s-MPC.zip" % VERSION)
    with zipfile.ZipFile(pack, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(p for p in out.rglob("*") if p.is_file()):
            i = zipfile.ZipInfo("Launchers/Tankz/" + f.relative_to(out).as_posix(), (2026, 12, 28, 0, 0, 0)); i.create_system, i.compress_type = 3, zipfile.ZIP_DEFLATED
            i.external_attr = (0o100755 if f.parent.name == "bin" or f.suffix == ".sh" else 0o100644) << 16; z.writestr(i, f.read_bytes())
    print("Built %s and %s (%.1f MB)" % (out, pack.name, pack.stat().st_size / 1e6)); return 0


sys.exit(main())
