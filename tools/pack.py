"""Shrinks the 3D pictures, adds the painted ones and the letters, and writes assets/art.bin.   python tools/pack.py"""
import io, struct, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont
HERE = Path(__file__).resolve().parent; PROJ = HERE.parent; sys.path.insert(0, str(HERE / "art")); import paint as P
fit, art = P.fit, P.art; parts = []


def part(kind, name, v, data): assert len(name) < 16; parts.append(kind.encode() + name.encode().ljust(15, b"\0") + struct.pack("<4iI", *(list(v) + [0] * 4)[:4], len(data)) + data)
def png(name, im): b = io.BytesIO(); im.save(b, "PNG", optimize=im.width * im.height < 300000); part("P", name, im.size, b.getvalue())
def jpg(name, im): b = io.BytesIO(); im.convert("RGB").save(b, "JPEG", quality=94, subsampling=0); part("P", name, im.size, b.getvalue())
def look(im, colour=1.12, contrast=1.05, bright=1): a = im.getchannel("A"); im = ImageEnhance.Color(im.convert("RGB")).enhance(colour); im = ImageEnhance.Brightness(ImageEnhance.Contrast(im).enhance(contrast)).enhance(bright); im.putalpha(a); return im


def font(name, file, size):
    f = ImageFont.truetype(str(HERE / "fonts" / file), size); out = b""
    for c in map(chr, range(32, 127)):
        x0, y0, x1, y1 = f.getbbox(c); w, h = max(0, x1 - x0), max(0, y1 - y0); data = b""
        if w and h: im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((-x0, -y0), c, 255, f); data = im.tobytes()
        adv = round(f.getlength("0")) if c.isdigit() else round(f.getlength(c))
        if c.isdigit(): x0 += (adv - round(f.getlength(c))) // 2
        out += struct.pack("<5h", w if data else 0, h if data else 0, x0, y0, adv) + data
    part("F", name, (size,), out)


BOOMS = ((34, 112, 13), (52, 168, 14), (92, 290, 15), (140, 420, 17))
def slow(job):
    kind, k = job
    if kind == "sky": return P.backdrop(k)
    if kind == "boom": r, box, n = BOOMS[k]; f = P.booms(r, box, 5 + k, n); s = Image.new("RGBA", (box * n, box)); [s.paste(i, (j * box, 0)) for j, i in enumerate(f)]; return s
    return P.garage() if kind == "garage" else P.rock()


def main():
    jobs = [("sky", k) for k in range(5)] + [("boom", k) for k in range(4)] + [("garage", 0), ("rock", 0)]
    with ProcessPoolExecutor(6) as pool: done = dict(zip(jobs, pool.map(slow, jobs)))
    for k in range(5): jpg("sky%d" % k, done["sky", k]); png("strip%d" % k, P.strip(k))
    for k in range(4): png("boom%d" % k, done["boom", k])
    png("rock", done["rock", 0]); jpg("garage", done["garage", 0]); jpg("title", P.title(done["sky", 0]))
    m = art("map").convert("RGB").resize((1280, 800), Image.LANCZOS); m = ImageEnhance.Color(m).enhance(1.1); jpg("map", m); jpg("plain", ImageEnhance.Brightness(m.filter(ImageFilter.GaussianBlur(9))).enhance(.42))
    for f in sorted((P.ART / "units").glob("*.png")):
        n = f.stem; im = art("units/" + n); w = im.width // 3; im = look(fit(im, w, w)); gun = n.startswith("pg") or n.endswith("_g")
        if n == "bunker": im.paste((0, 0, 0, 0), (0, w // 2 + 18 + 4, w, w))      # its lower half is under the ground
        png("g" + n[2:] if n.startswith("pg") else n, im)
        if n == "wreck": png("wreckbig", look(fit(art("units/wreck"), 160, 160)))
        if not gun and w >= 176: b = im.crop(im.getbbox()); k = 92 / b.width; png("m_" + n, fit(b, 92, b.height * k))
    for f in sorted((P.ART / "hero").glob("*.png")): im = art("hero/" + f.stem); im = im.crop(im.getbbox()); k = .64; png("h_" + f.stem, look(fit(im, im.width * k, im.height * k)))
    for n in ("sarge", "static"): im = art("face/" + n); im = im.crop(im.getbbox()); k = 316 / max(im.size); png(n, look(fit(im, im.width * k, im.height * k)))
    for f in sorted((P.ART / "things").glob("*.png")): im = art("things/" + f.stem); d = 2 if f.stem == "coin" and False else 3; png(f.stem, look(fit(im, im.width / d, im.height / d)))
    im = art("things/coin"); png("coin", fit(im, 30, 30)); png("coinbig", fit(im, 72, 72))
    png("side", fit(art("ui/side"), 200, 800)); png("bar", fit(art("ui/bar"), 1080, 64))
    for c, b in zip("ogsr", (.80, .74, .74, .86)): png("key_" + c, look(fit(art("ui/key_" + c), 160, 90), 1.45 if c in "or" else 1.15, 1.1, b))
    c = fit(art("ui/card"), 200, 200); k = Image.new("RGBA", c.size); ImageDraw.Draw(k).rounded_rectangle((13, 13, 186, 186), 10, fill=(14, 16, 20, 176)); png("card", Image.alpha_composite(c, k))
    for n in ("fire_0", "fire_1"): png(n, look(fit(art("ui/" + n), 160, 160), 1.3, 1.1, .92))
    for n, p in ((8, 1.1), (16, 1.6), (40, 1.8), (96, 1.9), (240, 2.2), (400, 2.2)): png("glow%d" % n, P.glow(n, p))
    for n in (90, 180): png("bubble%d" % n, P.bubble(n))
    png("dot", P.masks(12, [P.disc])); png("disc140", P.masks(140, [P.disc])); png("ball", P.ball(14)); png("ballbig", P.ball(24)); png("meteor", P.ball(28)); png("puff", P.puff())
    png("icons26", P.masks(26, P.ICONS)); png("icons", P.masks(40, P.ICONS)); png("arrow", P.masks(32, [P.side(P.ARROW, 3), P.side(P.ARROW, 1)])); png("chev", P.masks(20, [P.side(P.BIGCHEV, 2), P.side(P.BIGCHEV, 0)]))
    png("star", P.masks(26, [P.star, P.lock])); png("star14", P.masks(14, [P.star])); png("starbig", P.masks(84, [P.star])); png("skull", P.masks(32, [P.skull]))
    m = Image.open(HERE / "brand/greasy-wtf-mask.png"); m = m.getchannel("A") if "A" in m.getbands() else m.convert("L"); w = 100; m = m.resize((w, round(m.height * w / m.width)), Image.LANCZOS); g = Image.new("RGBA", m.size, "white"); g.putalpha(m); png("mark", g)
    B, A = "BarlowSemiCondensed-SemiBold.ttf", "ArchivoBlack-Regular.ttf"
    for n, f, s in (("small", B, 24), ("text", B, 30), ("talk", B, 38), ("big", A, 36), ("head", A, 50), ("huge", A, 82)): font(n, f, s)
    (PROJ / "assets").mkdir(exist_ok=True); (PROJ / "assets/art.bin").write_bytes(b"TZP1" + b"".join(parts)); print("art.bin %.1f MB, %d parts" % (sum(map(len, parts)) / 1e6, len(parts)))
    t = art("hero/p20"); t = t.crop(t.getbbox()); w = 280; s = Image.new("RGBA", (280, 280)); t = fit(t, w, t.height * w / t.width); s.alpha_composite(t, (0, (280 - t.height) // 2)); s.resize((70, 70), Image.LANCZOS).save(PROJ / "assets/button.png")


if __name__ == "__main__": main()
