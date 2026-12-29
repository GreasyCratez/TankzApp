"""Tankz on a pretend Key 61 (Linux or WSL): python3 tests/run.py [folder for pictures]   Needs tools/build.py first."""
import os, shutil, struct, subprocess, sys, tempfile, time, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
P = Path(__file__).resolve().parents[1]; BUILT = P / "build/Launchers/Tankz"; fails, checks = [], 0
PAD = [37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53]
def check(ok, what):
    global checks
    checks += 1
    if not ok: fails.append(what); print("FAIL", what)

class Mpc:
    def __init__(self, work, san="address", keep=None, **env):
        self.t = t = Path(tempfile.mkdtemp(dir=work)); self.app = t / "Launchers/x"; shutil.copytree(BUILT, self.app); keep is not None and (self.app / "tankz.txt").write_text(keep)
        (self.app / "bin/tankz-arm64").write_text('#!/bin/sh\nexec env ASAN_OPTIONS=verify_asan_link_order=0:detect_leaks=0 TSAN_OPTIONS=report_signal_unsafe=0 LD_PRELOAD="%s/snd.so:%s/dev.so" %s/%s "$@"\n' % (work, work, work, san))
        s = self.app / "start.sh"; s.write_text(s.read_text().replace("temp=/run/tankz-app", "temp=%s/run" % t)); (t / "bin").mkdir(); c = t / "bin/systemctl"; (t / "usbid").write_text(env.pop("USB", "09e8:004b") + "\n")
        c.write_text('#!/bin/sh\n[ "$1" = is-failed ] && exit 1\necho "$*" >> %s/asked\n' % t); c.chmod(0o755); self.pipes = {}
        for n in ("touch", "m0", "m1", "m2"): os.mkfifo(t / n); self.pipes[n] = os.open(t / n, os.O_RDWR | os.O_NONBLOCK)
        self.env = {"PATH": "%s/bin:/usr/bin:/bin" % t, "AZ0X_SCRIPT_SRCDIR": str(self.app), "settle": "0", "FAKE_KIND": "portrait", "FAKE_TURNS": "1", "FAKE_SHOWN": str(t / "shown"), "FAKE_LIGHTS": str(t / "lights"), "FAKE_USBID": str(t / "usbid"), "FAKE_SCREEN": str(t / "screen"), "FAKE_TOUCH": str(t / "touch"),
                    "FAKE_WAVE": str(t / "wave"), "FAKE_ASKED": str(t / "asked"), **{"FAKE_MIDI%d" % i: str(t / ("m%d" % i)) for i in range(3)}, **env}
        self.env = {k: v for k, v in self.env.items() if v}; self.p = subprocess.Popen(["/bin/sh", str(self.app / "start64.sh")], cwd=self.app, env=self.env)
    log = lambda s: (s.app / "log.txt").read_text() if (s.app / "log.txt").exists() else ""
    asked = lambda s: (s.t / "asked").read_text().split("\n")[:-1] if (s.t / "asked").exists() else []
    saved = lambda s: (s.app / "tankz.txt").read_text() if (s.app / "tankz.txt").exists() else ""
    def pad(s, n, port=0): os.write(s.pipes["m%d" % port], bytes((0x99, PAD[n - 1], 100))); time.sleep(.12); os.write(s.pipes["m%d" % port], bytes((0x89, PAD[n - 1], 0))); time.sleep(.12)
    def until(s, f, what, sec=20):
        end = time.time() + sec
        while time.time() < end:
            if f(): return True
            time.sleep(.05)
        check(False, what + "\n" + s.log()); return False
    def tap(s, x, y):
        px, py = y, 1279 - x; ev = lambda *a: struct.pack("llHHi", 0, 0, *a); os.write(s.pipes["touch"], ev(3, 47, 0) + ev(3, 57, 5) + ev(3, 53, round(px * 4095 / 799)) + ev(3, 54, round(py * 4095 / 1279)) + ev(0, 0, 0)); time.sleep(.12); os.write(s.pipes["touch"], ev(3, 57, -1) + ev(0, 0, 0)); time.sleep(.2)
    def ready(s): return s.until(lambda: "Sound on" in s.log() and s.log().count("listening") == 3, "started") and (time.sleep(.5) or True)
    def end(s, crashed=False):
        try: s.p.wait(25)
        except subprocess.TimeoutExpired: s.p.kill(); check(False, "did not end\n" + s.log())
        check(not (s.t / "run").exists(), "nothing is left behind"); check(crashed or all(w not in s.log() for w in ("Sanitizer", "runtime error")), "no fault\n" + s.log()[-3000:]); check(s.asked()[-1:] == ["start acvs"] and s.asked().count("start acvs") == 1, "the MPC came back")
    def picture(s, to):
        st = 800 * 4 + 64; k = int((s.t / "shown").read_text() or 0); d = (s.t / "screen").read_bytes()[k * st * 1280:]; rows = b"".join(b"\0" + b"".join(d[(1279 - x) * st + y * 4: (1279 - x) * st + y * 4 + 3][::-1] for x in range(1280)) for y in range(800))
        ch = lambda k, v: struct.pack(">I", len(v)) + k + v + struct.pack(">I", zlib.crc32(k + v)); Path(to).write_bytes(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">2I5B", 1280, 800, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(rows, 1)) + ch(b"IEND", b""))

def lights(m): b = (m.t / "lights").read_bytes(); check(len(b) % 12 == 0 and all(b[i:i + 3] == b"\xf0\x47\x7f" and b[i + 11] == 0xf7 and max(b[i + 1:i + 11]) < 128 for i in range(0, len(b), 12)), "whole light messages"); return b
def whole(work, san, shots):
    m = Mpc(work, san)
    if not m.ready(): return m.end()
    a = m.asked(); check(a[0] == "stop acvs", san + ": nothing was opened before the MPC software was closed: %s" % a)
    b = lights(m); check({b[i + 7] for i in range(0, len(b), 12)} == set(range(16)) and b[3] == 0x4b, "all 16 pads of a Key 61 are lit"); shots and m.picture(shots + "/1.png")
    m.pad(4); time.sleep(.5); m.pad(16); time.sleep(.3); shots and m.picture(shots + "/2.png"); m.pad(4); time.sleep(4)         # Campaign, skip the story, mission 1
    os.write(m.pipes['m0'], bytes((0xb0, 16, 3))); m.pad(1); m.pad(1); m.pad(7); m.pad(6); time.sleep(.3); m.tap(700, 300); m.pad(4); time.sleep(1.2); shots and m.picture(shots + "/3.png")
    again = subprocess.run(["/bin/sh", str(m.app / "start64.sh")], cwd=m.app, env=m.env, timeout=20); check(again.returncode == 0 and m.asked().count("stop acvs") == 1, "a second press does nothing")
    m.pad(16); m.tap(640, 474); m.tap(350, 186); m.tap(900, 320); os.write(m.pipes["m1"], bytes((0x90, 82, 127, 0x80, 82, 0))); time.sleep(.3)          # pause, Settings, Controls, Down, the PLAY button on the other port
    m.tap(900, 386); m.pad(13); shots and m.picture(shots + "/4.png"); m.until(lambda: "bind 82 3" in m.saved() and "bind 1201 4" in m.saved(), san + ": new controls are saved", 5)
    m.tap(170, 738); m.tap(200, 733); m.tap(640, 574); time.sleep(.3); m.tap(100, 748); m.tap(748, 650); m.tap(640, 486); m.end(); l = m.log()                                          # Back, Back, Map, Back, Quit, yes
    for w in ("the player closed it", "takes turns", "1 dropouts", "0 messages lost", "ended (0)", "Knob: channel 1, number 16"): check(w in l, "%s: the log says '%s'\n%s" % (san, w, l[-1500:]))
    b = lights(m); check(b[-9:-1] == bytes((0x4b, 0x65, 0, 4, 15, 0, 0, 0)), "the lights go out"); w = (m.t / "wave").read_bytes(); check(max(map(abs, struct.unpack("<%di" % (len(w) // 4), w))) > 1e8, "there is sound"); print(san, l.strip().split("\n")[-3])
def keeps(work):
    m = Mpc(work, keep="tankz 1\nmusic 2\nturned 1\nintro 1\nreached 3\ncoins 777\nstars 0 3\nlevel 2 1\nbinds\nbind 1201 4\n", FAKE_TURNS=""); m.ready(); m.pad(13); time.sleep(.3)
    for x, y in ((100, 748), (748, 650), (640, 486)): m.tap(1279 - x, 799 - y)
    m.end(); check(all(w in m.saved() for w in ("stars 0 3", "music 2", "coins 777", "level 2 1", "reached 3")) and "one picture" in m.log(), "keeps the campaign, one picture, turned round\n" + m.saved() + m.log()[-600:])
def zones(work): m = Mpc(work, USB="09e8:0058", FAKE_MUTE="1", FAKE_KIND="landscape"); m.until(lambda: "No sound" in m.log(), "says there is no sound"); time.sleep(.5); m.pad(16); b = lights(m); check({b[i + 7] for i in range(0, len(b), 12)} == set(range(64)), "four lights to a pad on a Live III"); subprocess.run(["pkill", "-TERM", "-f", "%s/address %s" % (work, m.app)]); m.end()
def knobs(work):
    m = Mpc(work, keep="tankz 1\nquiet 1\nintro 1\nbinds\nbind 1201 4\n"); m.ready(); m.tap(532, 650); m.tap(500, 730)          # Settings, Q-Link setup
    for v in (127, 1):
        for _ in range(20): os.write(m.pipes["m1"], bytes((0xb0, 17, v))); time.sleep(.02)
        time.sleep(1.5)
    m.until(lambda: "knob 17: learned, way 0, left 100%; left 127x20; right 1x20" in m.log() or m.p.poll() is None and "qlinks 0 100" in m.saved(), "the setup is saved", 5)
    m.tap(520, 660); m.tap(860, 730); m.tap(640, 486); m.end(); check("the player closed it" in m.log() and "Knob 17 sent: 1x20 127x20" in m.log() and "learned, way 0" in m.log(), "setup, then Exit to MPC\n" + m.log()[-900:])
def alone(work, **e): m = Mpc(work, **e); m.p.wait(20); check(m.asked() == [] and "left alone" in m.log(), "no screen: the MPC was left alone")
def crash(work, sig): m = Mpc(work); m.ready(); subprocess.run(["pkill", sig, "-f", "%s/address %s" % (work, m.app)]); m.end(crashed=sig == "-SEGV")
def broken(work): m = Mpc(work, keep="\0\xff nonsense"); m.ready(); subprocess.run(["pkill", "-TERM", "-f", "%s/address %s" % (work, m.app)]); m.end(); check("bind 1189 0" in m.saved(), "a damaged file gives the usual controls")

work = Path(tempfile.mkdtemp(prefix="tankz-")); shots = sys.argv[1] if len(sys.argv) > 1 else None
try:
    F = ["g++", "-std=c++17", "-O2", "-g", "-U_FORTIFY_SOURCE", "-Wall", "-Wextra", "-pthread", str(P / "src/main.cpp")]
    jobs = [subprocess.Popen(F + ["-fsanitize=address,undefined", "-o", str(work / "address")]), subprocess.Popen(F + ["-fsanitize=thread", "-o", str(work / "thread")])] + [subprocess.Popen(["gcc", "-shared", "-fPIC", "-O1", "-w", str(P / "tests" / f), "-o", str(work / o), "-ldl"]) for f, o in (("fake_device.c", "dev.so"), ("fake_snd.c", "snd.so"))]
    if any([j.wait() for j in jobs]): sys.exit("does not compile")
    with ThreadPoolExecutor(4) as pool:
        for f in [pool.submit(whole, work, "address", shots), pool.submit(whole, work, "thread", None), pool.submit(keeps, work), pool.submit(knobs, work), pool.submit(zones, work), pool.submit(alone, work, FAKE_KIND="none"), pool.submit(broken, work)] + [pool.submit(crash, work, s) for s in ("-SEGV", "-KILL", "-TERM")]: f.result()
finally: shutil.rmtree(work, ignore_errors=True)
print("Tankz on a pretend MPC: %d checks, %d failed" % (checks, len(fails))); sys.exit(bool(fails))
