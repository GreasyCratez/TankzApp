"""python tests/look.py : builds and runs shots.cpp and play.cpp on this computer."""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
P = Path(__file__).resolve().parents[1]; (P / "build/shots").mkdir(parents=True, exist_ok=True); SDK = Path(os.environ.get("MPC_SDK", P.parents[2])); X = ".exe" if os.name == "nt" else ""
zig = [str(SDK / ".sdk-tools/zigenv" / ("Scripts/python.exe" if X else "bin/python")), "-m", "ziglang", "c++", "-std=c++17", "-O2", "-Wall", "-Wextra"]
with ThreadPoolExecutor(6) as pool:
    if any(pool.map(lambda n: subprocess.run(zig + ["tests/%s.cpp" % n, "-o", "build/%s%s" % (n, X)], cwd=P).returncode, ("shots", "play"))): sys.exit("does not compile")
    jobs = [["build/shots" + X, "assets", "build/shots", k] for k in ("pages", "w1", "w2", "w3", "w4", "w5", "endless", "duel")] + ([] if "--quick" in sys.argv else [["build/play" + X, str(k)] for k in range(1, 6)])
    done = list(pool.map(lambda j: subprocess.run([str(P / j[0])] + j[1:], cwd=P, stdout=subprocess.PIPE, text=True), jobs))
print("".join(d.stdout for d in done)); sys.exit(any(d.returncode for d in done))
