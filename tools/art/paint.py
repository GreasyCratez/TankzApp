"""Painted pictures: skies, ground colours, explosions, icons, the title and the garage. numpy + Pillow + scipy.   Used by tools/pack.py."""
import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
from scipy.ndimage import gaussian_filter, zoom
from scipy.spatial import cKDTree
PROJ = Path(__file__).resolve().parents[2]; ART = PROJ / "build/art"


def lerp(a, b, t): return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
def to_img(a, mode="RGBA"): return Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8), mode)
def fit(im, w, h): return im.convert("RGBa").resize((round(w), round(h)), Image.LANCZOS).convert("RGBA")
def art(n): return Image.open(ART / (n + ".png")).convert("RGBA")


WORLDS = [
    dict(top=(138, 222, 74), top2=(74, 168, 58), lip=(206, 255, 128), bands=[(0, (84, 176, 58)), (14, (62, 146, 56)), (32, (46, 116, 60)), (58, (38, 92, 64)), (96, (32, 72, 62))],
         stone=(66, 118, 88), low=(18, 34, 44), sky=[(0, (13, 10, 38)), (.45, (62, 34, 112)), (.72, (158, 72, 142)), (1, (246, 146, 130))], haze=(196, 108, 150)),
    dict(top=(255, 206, 112), top2=(226, 142, 68), lip=(255, 238, 178), bands=[(0, (232, 128, 62)), (14, (206, 98, 54)), (32, (176, 76, 52)), (58, (142, 60, 54)), (96, (108, 48, 54))],
         stone=(182, 92, 72), low=(54, 26, 42), sky=[(0, (34, 20, 66)), (.4, (142, 50, 84)), (.68, (240, 112, 66)), (1, (255, 214, 130))], haze=(250, 154, 96)),
    dict(top=(244, 252, 255), top2=(166, 214, 240), lip=(255, 255, 255), bands=[(0, (150, 208, 240)), (14, (106, 172, 222)), (32, (76, 136, 198)), (58, (56, 104, 170)), (96, (44, 78, 138))],
         stone=(86, 142, 200), low=(14, 26, 62), sky=[(0, (4, 10, 30)), (.45, (8, 48, 82)), (.75, (22, 112, 130)), (1, (150, 226, 206))], haze=(70, 160, 170)),
    dict(top=(196, 92, 62), top2=(138, 56, 50), lip=(255, 150, 90), bands=[(0, (112, 62, 62)), (14, (92, 54, 60)), (32, (74, 46, 56)), (58, (58, 38, 50)), (96, (46, 32, 44))],
         stone=(90, 66, 74), low=(18, 10, 18), sky=[(0, (16, 6, 14)), (.4, (74, 18, 24)), (.72, (178, 52, 28)), (1, (255, 154, 66))], haze=(168, 62, 44)),
    dict(top=(222, 222, 236), top2=(166, 164, 186), lip=(255, 255, 255), bands=[(0, (142, 140, 162)), (14, (122, 120, 144)), (32, (102, 100, 126)), (58, (82, 80, 108)), (96, (66, 64, 92))],
         stone=(120, 118, 142), low=(18, 18, 36), sky=[(0, (2, 2, 10)), (.5, (8, 8, 30)), (.8, (22, 20, 58)), (1, (52, 44, 96))], haze=(60, 56, 100)),
]


def backdrop(w):
    wd = WORLDS[w]
    W, H = 1080, 736
    rnd = np.random.default_rng(90 + w)
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    t = np.clip(yy / (H * 0.80), 0, 1)
    pos = [p for p, _ in wd["sky"]]
    sky = np.stack([np.interp(t, pos, [c[k] for _, c in wd["sky"]]) for k in range(3)], -1)

    def glow(cx, cy, r, col, a): return np.exp(-(((xx - cx) ** 2 + (yy - cy) ** 2) / r ** 2))[..., None] * np.array(col, float) * a

    def disc(cx, cy, r, soft=1.2): return np.clip((r - np.hypot(xx - cx, yy - cy)) / soft + 0.5, 0, 1)[..., None]

    star = np.zeros((H, W))
    for _ in range((190, 60, 230, 40, 420)[w]):
        x, y, v = rnd.integers(2, W - 2), int(rnd.random() ** 1.5 * H * 0.55), rnd.random() ** 3
        star[y, x] += 0.35 + v
        if v > 0.7:
            star[y, x - 1:x + 2] += .3
            star[y - 1:y + 2, x] += .3
    sky += (np.clip(gaussian_filter(star, 0.55) * 2.0, 0, 1) * np.clip(1.15 - t * 1.4, 0, 1))[..., None] * 210
    cloud = sum(zoom(rnd.random((5 * 2 ** o + 3, 3 * 2 ** o + 3)), (H / (5 * 2 ** o + 3), W / (3 * 2 ** o + 3)), order=3)[:H, :W] * .5 ** o for o in range(4))
    cloud = np.clip((cloud - np.percentile(cloud, 58)) * 2.6, 0, 1)
    if w == 0:                                                                 # a big low moon
        sky += glow(792, 168, 200, (150, 90, 160), .55)
        m = disc(792, 168, 58)
        tex = 1 - 0.13 * np.clip(gaussian_filter(rnd.random((H, W)), 9) * 14 - 6.6, 0, 1)
        lit = np.clip(1.12 - ((xx - 762) + (yy - 140)) / 260, .72, 1.08)
        sky = sky * (1 - m) + (np.array((255, 232, 214), float) * (tex * lit)[..., None]) * m
        sky += (cloud * np.exp(-((yy - 250) / 90) ** 2))[..., None] * np.array((92, 40, 72), float)
    elif w == 1:                                                               # the sun going down
        sky += glow(300, 196, 330, (120, 62, 20), 1)
        m = disc(300, 190, 72, 1.6)
        sky = sky * (1 - m) + lerp((255, 246, 196), (255, 176, 84), np.clip((yy - 118) / 144, 0, 1)[..., None]) * m
        sky += (cloud * np.exp(-((yy - 170) / 70) ** 2))[..., None] * np.array((86, 26, 6), float)
    elif w == 2:                                                               # northern lights
        for k, (cy, amp, col) in enumerate(((150, 40, (40, 210, 140)), (214, 30, (60, 150, 220)), (104, 30, (130, 70, 190)))):
            line = cy + amp * np.sin(xx / (150 + 40 * k) + k * 2) + amp * .5 * np.sin(xx / 61 + k)
            d = line - yy
            rays = 0.72 + 0.28 * np.sin(xx / 9.0 + 3 * np.sin(xx / 47)) * np.sin(xx / 23.0 + k)
            sky += (np.where(d > 0, np.exp(-d / 74), np.exp(d / 9)) * rays)[..., None] * np.array(col, float) * .55
    elif w == 3:                                                               # smoke lit from below
        sky += glow(700, 520, 420, (150, 52, 10), 1) + (cloud * np.exp(-((yy - 210) / 150) ** 2))[..., None] * np.array((120, 34, 12), float)
        sky *= (1 - .45 * np.clip(cloud - .5, 0, 1) * np.exp(-((yy - 90) / 110) ** 2))[..., None]
    else:                                                                      # the Earth, with its night side
        sky += glow(800, 210, 190, (30, 60, 130), .6); m = disc(800, 210, 96, 1.6); u, v = (xx - 800) / 96, (yy - 210) / 96
        land = np.clip((cloud - .30) * 6, 0, 1)[..., None]; white = np.clip((np.roll(cloud, 170, 1) - .45) * 3, 0, 1)[..., None]
        ball = lerp(lerp((34, 96, 200), (70, 150, 84), land), (244, 250, 255), white * .85) * np.clip(.82 - u * .55 - v * .55, .05, 1.1)[..., None]; sky = sky * (1 - m) + ball * m
    im = to_img(np.dstack([np.clip(sky, 0, 255), np.full((H, W), 255.)]))
    for layer in range(4):                                                     # far to near, each less lost in the air
        r = np.asarray(Image.open(ART / "hills" / ("w%d_%d.png" % (w, layer))).convert("RGBA"), float)
        far = (0.70, 0.52, 0.34, 0.16)[layer]
        foot = np.clip((yy - (330 + 58 * layer)) / 220, 0, 1)[..., None] * (0.5 - layer * .08)          # mist in the valleys
        haze = np.array(wd["haze"], float)
        if w == 1:                                                             # one warm rock for every ridge
            grey = r[..., :3].mean(-1, keepdims=True)
            r = np.concatenate([grey * np.array((1.55, .84, .58)), r[..., 3:]], -1)
        rgb = np.clip(r[..., :3], 0, 255) * (0.95, .86, .74, .60)[layer]
        rgb = rgb * (1 - far) + haze * far
        rgb = rgb * (1 - foot) + haze * foot
        im.alpha_composite(to_img(np.dstack([rgb, r[..., 3]])))
    a = np.asarray(im, float)[..., :3]
    a *= (1 - 0.20 * np.clip((yy - 480) / 240, 0, 1))[..., None]
    a += rnd.uniform(-1.2, 1.2, a.shape[:2])[..., None]                        # keeps the gradients from banding
    return to_img(a, "RGB")


FIRE_RAMP = [(0, (40, 20, 30)), (.25, (120, 30, 20)), (.45, (232, 76, 20)), (.65, (255, 160, 40)), (.85, (255, 232, 130)), (1, (255, 255, 236))]


def booms(radius, box, seed, count, dirt=False):
    """the frames of one explosion: flash, fireball, sparks, smoke. Or thrown earth."""
    rnd = np.random.default_rng(seed)
    n = box
    yy, xx = np.mgrid[0:n, 0:n].astype(float)
    c = n / 2
    dx, dy = (xx - c) / radius, (yy - c) / radius
    r, th = np.hypot(dx, dy), np.arctan2(dy, dx)
    puffs = [(rnd.random() * 6.28, rnd.random() ** .6, rnd.uniform(.34, .6), rnd.random()) for _ in range(16)]
    bits = [(rnd.uniform(-math.pi * .95, -.05 * math.pi), rnd.uniform(.7, 1.6), rnd.uniform(1.2, 2.6), rnd.random()) for _ in range(34)]
    noise = gaussian_filter(rnd.random((n, n)), max(1.2, radius / 22)); noise = (noise - noise.min()) / (noise.max() - noise.min())
    frames = []
    for k in range(count):
        t = k / (count - 1)
        grow = 1 - (1 - min(1, t * 1.5 + .22)) ** 2.4
        heat, dens = np.zeros((n, n)), np.zeros((n, n))
        for a, q, s, late in puffs:
            px, py = math.cos(a) * q * grow * .72, math.sin(a) * q * grow * .72 - t * t * .42
            d2 = ((dx - px) ** 2 + (dy - py) ** 2) / (s * (.55 + .6 * grow)) ** 2
            ball = np.clip(1.25 - d2, 0, 1)
            hill = np.clip(1.0 + (-(dx - px) - (dy - py)) * 1.0, .45, 1.6)      # lit from the upper left: round, not flat
            dens = np.maximum(dens, ball)
            heat = np.maximum(heat, ball * hill * (1 - t * (0.9 + .35 * late)))
        rag = np.clip((dens - (.10 + .75 * t * t) * (0.45 + noise * 1.1)) * 3.2, 0, 1)
        if dirt:
            col = np.stack([np.interp(np.clip(heat * .8 + noise * .35, 0, 1), (0, .5, 1), v) for v in ((70, 128, 206), (48, 90, 158), (34, 60, 112))], -1)
            alpha = rag * (1 - t ** 3) * .95
        else:
            h = np.clip(heat * (.62 + .62 * noise) * (1.28 - .55 * t), 0, 1)
            col = np.stack([np.interp(h, [p for p, _ in FIRE_RAMP], [q[v] for _, q in FIRE_RAMP]) for v in range(3)], -1)
            smoke = np.array((92, 82, 98), float) * (.55 + .75 * heat[..., None] + .3 * noise[..., None])
            cold = np.clip(t * 2.1 - .72, 0, 1)
            col = col * (1 - cold) + smoke * cold
            alpha = rag * (1 - np.clip((t - .62) / .42, 0, 1) * .85)
        rgba = np.dstack([col * alpha[..., None], alpha * 255])
        im = Image.new("RGBa", (n * 2, n * 2))
        d = ImageDraw.Draw(im)
        for a, v, size, late in bits:                                          # sparks and clods on their own arcs
            life = t * 1.15
            if life > .55 + .45 * late or life < .16:
                continue
            bx, by = math.cos(a) * v * life * 1.55, math.sin(a) * v * life * 1.7 + 1.25 * life * life
            q = size * (1.15 - life) * (radius / 46 + .35) * (1.7 if dirt else 1)
            x, y = (c + bx * radius) * 2, (c + by * radius) * 2
            if not (q * 2 < x < n * 2 - q * 2 and q * 2 < y < n * 2 - q * 2):
                continue
            col = ((116, 74, 46) if late < .5 else (84, 52, 38)) if dirt else tuple(int(v) for v in lerp((255, 240, 170), (255, 110, 30), min(1, life * 1.3)))
            d.ellipse((x - q * 2, y - q * 2, x + q * 2, y + q * 2), fill=col + (255,))
        chips = np.asarray(im.resize((n, n), Image.LANCZOS), float)
        rgba = chips + rgba * (1 - chips[..., 3:] / 255)
        if not dirt and t < .62:                                                 # the light it throws
            g = np.exp(-(r / (0.95 + .5 * t)) ** 2 * 1.6) * (.85 - t * 1.25) * np.clip((n / 2 - np.hypot(xx - c, yy - c)) / (n * .12), 0, 1)
            g = np.clip(g, 0, 1)[..., None]
            under = np.dstack([np.broadcast_to(np.array((255, 178, 80), float), (n, n, 3)) * g, g[..., 0] * 255])
            rgba = rgba + under * (1 - rgba[..., 3:] / 255)
        if not dirt and t < .16:
            f = np.clip((.62 - t - r) * 5, 0, 1)[..., None] * (1 - 3 * t)
            rgba = rgba * (1 - f) + np.array((255, 255, 246, 255), float) * f
        al = np.maximum(rgba[..., 3:] / 255, 1e-5)
        frames.append(to_img(np.dstack([rgba[..., :3] / al, rgba[..., 3]])))
    return frames


def strip(w):
    """3 columns of 256: the upper face and turf, earth by depth, lava by depth"""
    wd = WORLDS[w]; a = np.zeros((256, 3, 3)); t = np.arange(14)[:, None] / 13
    a[:14, 0] = lerp(wd["top2"], wd["top"], t); a[0, 0] += 18; a[12:14, 0] = lerp(a[13, 0], wd["lip"], .7); a[14:, 0] = np.array(wd["top2"], float) * 1.02
    d = np.arange(256.); pos = [b[0] for b in wd["bands"]] + [256]; col = np.array([b[1] for b in wd["bands"]] + [tuple(v * .8 for v in wd["bands"][-1][1])], float)
    e = np.stack([np.interp(d, pos, col[:, c]) for c in range(3)], -1)
    for p in pos[1:-1]: e += (np.exp(-((d - p) / 1.6) ** 2) * 16)[:, None]
    a[:, 1] = e * (1 - .34 * np.exp(-np.clip(d - 3, 0, None) / 7))[:, None]
    a[:, 2] = np.stack([np.interp(d, (0, 3, 14, 50, 130, 256), v) for v in ((255, 255, 255, 236, 170, 120), (250, 226, 150, 84, 34, 18), (190, 110, 34, 16, 14, 14))], -1)
    return to_img(a, "RGB")


def rock():
    """256 x 256 of rock face that repeats both ways; only the see-through part is used"""
    r = np.random.default_rng(4); n = 74; p = r.random((n, 2)) * 256; tone = r.uniform(-1, 1, n); q = np.concatenate([p + (i, j) for i in (-256, 0, 256) for j in (-256, 0, 256)])
    yy, xx = np.mgrid[0:512, 0:512] / 2.; d, i = cKDTree(q * (1, 1.35)).query(np.stack([xx, yy * 1.35], -1).reshape(-1, 2), 2); d, i = d.reshape(512, 512, 2), i[:, 0].reshape(512, 512)
    v = tone[i % n] * .5 + np.clip((q[i, 1] - yy) / 30, -1, 1) * .35 - (1 - np.clip((d[..., 1] - d[..., 0]) / 2.5, 0, 1)) * .5; v = v.reshape(256, 2, 256, 2).mean((1, 3)); v = (v - v.min()) / (v.max() - v.min())
    return to_img(np.dstack([np.full((256, 256, 3), 255.), 255 * v]))


def ground(im, w, y, bend, box):                          # a hill of world w across a picture
    W, H = im.size; st = np.asarray(strip(w), float); tx = np.asarray(rock())[..., 3] / 255.; a = np.asarray(im.convert("RGB"), float).copy(); yy, xx = np.mgrid[0:H, 0:W]
    s = y + bend * ((xx - W / 2) / (W / 2)) ** 2 + 5 * np.sin(xx / 61.) + 3 * np.sin(xx / 23.); d = yy - s; k = 26.
    face = (d >= -k) & (d < 0); fi = np.clip((d + k) / k * 14, 0, 13).astype(int); tuft = 6 + 3 * np.sin(xx * .6) + 2 * np.sin(xx * .23)
    e = st[np.clip(d / 1.6, 0, 255).astype(int), 1] * (.78 + .22 * tx[(yy % 256), (xx % 256)])[..., None]; e = np.where((d < tuft)[..., None], st[15, 0], e); a = np.where(face[..., None], st[fi, 0], np.where((d >= 0)[..., None], e, a)); return to_img(a, "RGB").convert("RGBA")
def shadow(im, x, y, w, h, k=130): s = Image.new("RGBA", im.size); ImageDraw.Draw(s).ellipse((x - w / 2, y - h / 2, x + w / 2, y + h / 2), fill=(0, 0, 0, k)); im.alpha_composite(s.filter(ImageFilter.GaussianBlur(9)))
def put(im, n, cx, foot, wide):
    p = art(n); p = p.crop(p.getbbox()); h = p.height * wide / p.width; shadow(im, cx, foot - 8, wide * .95, 34); im.alpha_composite(fit(p, wide, h), (round(cx - wide / 2), round(foot - h)))


def title(sky):
    im = ground(sky.resize((1600, 1090), Image.LANCZOS).crop((0, 110, 1280, 910)), 0, 690, -46, None)
    put(im, "hero/p20", 218, 716, 400); put(im, "hero/crusher", 1066, 716, 384)
    logo = Image.open(PROJ.parent / "tools/chassis/logo.png").convert("RGBA"); logo = logo.crop(logo.getbbox()); w = 800; h = round(logo.height * w / logo.width); l = fit(logo, w, h)
    s = Image.new("RGBA", im.size); s.paste((10, 6, 24, 190), (240, 94), l.getchannel("A")); im.alpha_composite(s.filter(ImageFilter.GaussianBlur(14))); im.alpha_composite(l, (240, 78)); return im


def garage():
    W, H = 1280, 800; yy, xx = np.mgrid[0:H, 0:W].astype(float); wall = lerp((52, 62, 48), (28, 34, 32), np.clip(yy / 520, 0, 1)[..., None]); wall *= (1 - .16 * (np.abs((xx % 160) - 80) > 77))[..., None] * (1 - .12 * (np.abs((yy % 130) - 65) > 63))[..., None]
    z = 60 / np.maximum(yy - 440, 1.); u, v = (xx - 235) * z / 26, z * 60; tile = ((np.floor(u) + np.floor(v)) % 2) * np.clip((yy - 460) / 90, 0, 1); floor = lerp((44, 46, 50), (58, 60, 64), tile[..., None]) * np.clip(.7 + (yy - 480) / 600, .5, 1.1)[..., None]
    a = np.where((yy > 480)[..., None], floor, wall); band = (yy > 462) & (yy <= 480); a = np.where(band[..., None], np.where((((xx + yy) % 48) < 24)[..., None], np.array((214, 150, 30.)), np.array((30, 30, 32.))), a)
    a += (np.exp(-(((xx - 235) / 230) ** 2 + ((yy - 330) / 200) ** 2)))[..., None] * np.array((92, 84, 56.)); a += (np.exp(-(((xx - 235) / 240) ** 2 + ((yy - 480) / 34) ** 2)))[..., None] * np.array((60, 54, 36.))
    a += np.random.default_rng(1).uniform(-1.5, 1.5, (H, W, 1)); im = to_img(a, "RGB").convert("RGBA"); shadow(im, 235, 470, 380, 44, 170); return im


# ----- masks. Each draws in a square of n pixels at x
def masks(s, fs):
    k = 8; n = s * k; sheet = Image.new("L", (n * len(fs), n))
    for i, f in enumerate(fs): t = Image.new("L", (n, n)); f(ImageDraw.Draw(t), n); sheet.paste(t, (i * n, 0))
    a = sheet.resize((s * len(fs), s), Image.LANCZOS); im = Image.new("RGBA", a.size, "white"); im.putalpha(a); return im
def poly(*p): return lambda d, n: d.polygon([(n * x, n * y) for x, y in p], 255)
def both(*f): return lambda d, n: [g(d, n) for g in f]
def side(f, turn):                                        # the same shape turned: 0 left, 1 up, 2 right, 3 down
    r = {0: lambda x, y: (x, y), 1: lambda x, y: (1 - y, x), 2: lambda x, y: (1 - x, 1 - y), 3: lambda x, y: (y, 1 - x)}[turn]; return poly(*[r(x, y) for x, y in f])
ARROW = [(.14, .5), (.52, .14), (.52, .36), (.86, .36), (.86, .64), (.52, .64), (.52, .86)]
def star(d, n, c=(.5, .53), q=.48): d.polygon([(n * (c[0] + (q if k % 2 == 0 else q * .44) * math.sin(k * math.pi / 5)), n * (c[1] - (q if k % 2 == 0 else q * .44) * math.cos(k * math.pi / 5))) for k in range(10)], 255)
def lock(d, n): d.arc((n * .28, n * .08, n * .72, n * .62), 180, 360, 255, int(n * .10)); d.rectangle((n * .28, n * .34, n * .375, n * .5), 255); d.rectangle((n * .625, n * .34, n * .72, n * .5), 255); d.rounded_rectangle((n * .16, n * .46, n * .84, n * .92), n * .08, 255)
def aim(d, n):
    d.ellipse((n * .16, n * .16, n * .84, n * .84), outline=255, width=int(n * .11)); d.ellipse((n * .41, n * .41, n * .59, n * .59), 255)
    for a, b, c, e in ((.45, .04, .55, .30), (.45, .70, .55, .96), (.04, .45, .30, .55), (.70, .45, .96, .55)): d.rectangle((n * a, n * b, n * c, n * e), 255)
SWAP = both(poly((.04, .34), (.32, .06), (.32, .24), (.88, .24), (.88, .44), (.32, .44), (.32, .62)), poly((.96, .70), (.70, .44), (.70, .60), (.14, .60), (.14, .80), (.70, .80), (.70, .96)))
CHEV = [[(.08, .5), (.42, .16), (.56, .16), (.24, .5), (.56, .84), (.42, .84)], [(.42, .5), (.76, .16), (.90, .16), (.58, .5), (.90, .84), (.76, .84)]]
def chevs(turn): return both(*[side(c, turn) for c in CHEV])
PAUSE = both(poly((.22, .16), (.42, .16), (.42, .84), (.22, .84)), poly((.58, .16), (.78, .16), (.78, .84), (.58, .84)))
ICONS = [side(ARROW, 0), side(ARROW, 2), side(ARROW, 1), side(ARROW, 3), aim, SWAP, chevs(0), chevs(2), PAUSE]
def skull(d, n):
    d.ellipse((n * .14, n * .10, n * .86, n * .74), 255); d.rounded_rectangle((n * .30, n * .56, n * .70, n * .92), n * .06, 255)
    for x in (.34, .66): d.ellipse((n * (x - .11), n * .34, n * (x + .11), n * .58), 0)
    d.polygon([(n * .5, n * .56), (n * .56, n * .68), (n * .44, n * .68)], 0)
    for x in (.42, .5, .58): d.line((n * x, n * .78, n * x, n * .92), 0, int(n * .03))
def disc(d, n): d.ellipse((n * .02, n * .02, n * .98, n * .98), 255)
BIGCHEV = [(.18, .5), (.60, .06), (.86, .06), (.46, .5), (.86, .94), (.60, .94)]


def puff():                                               # 4 frames of a little smoke cloud, growing
    out = Image.new("RGBA", (128, 32), "white"); a = np.zeros((32, 128)); yy, xx = np.mgrid[0:32, 0:32] - 15.5
    for k in range(4): r = 5 + 3.2 * k; a[:, k * 32:k * 32 + 32] = np.clip(1.15 - (np.hypot(xx, yy) / r) ** 2, 0, 1) * (1 - .16 * k)
    out.putalpha(to_img(a * 255, "L")); return out
def bubble(n):                                            # a glass ball of light: strong at the rim
    yy, xx = np.mgrid[0:n, 0:n] - (n - 1) / 2; r = np.hypot(xx, yy) / (n / 2 - 1); a = np.clip(r ** 6 * .95 + .10, 0, 1) * np.clip((1 - r) * n / 5, 0, 1) + np.exp(-(((xx / n + .18) ** 2 + (yy / n + .24) ** 2) / .006)) * .5
    im = Image.new("RGBA", (n, n), "white"); im.putalpha(to_img(np.clip(a, 0, 1) * 255, "L")); return im
def glow(n, p):
    yy, xx = np.mgrid[0:n, 0:n] - (n - 1) / 2; im = Image.new("RGBA", (n, n), "white"); im.putalpha(to_img(255 * np.clip(1 - np.hypot(xx, yy) / (n / 2), 0, 1) ** p, "L")); return im
def ball(d):                                              # a mask with a lit side
    yy, xx = (np.mgrid[0:d * 4, 0:d * 4] + .5) / (d * 2) - 1; r = np.hypot(xx, yy); v = np.clip((1 - r) * d * .5, 0, 1) * np.clip(.72 - .3 * xx - .4 * yy, .35, 1); im = Image.new("RGBA", (d, d), "white"); im.putalpha(to_img(v * 255, "L").resize((d, d), Image.LANCZOS)); return im
