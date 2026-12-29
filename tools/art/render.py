"""Everything in the Tankz app that is a real 3D picture. Uses the models and helpers of the instrument (../../../tools/render_scene.py).

    blender -b -P tools/art/render.py -- units heroes faces things hills ui map      [--draft]

Results go to build/art. tools/pack.py makes the game's pictures from them. 1 unit = 10 px on the battlefield."""
import math, random, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE.parents[2] / "tools"))
import render_scene as R  # noqa: E402
from render_scene import *  # noqa: E402,F403
OUT = HERE.parents[1] / "build/art"; R.OUT = OUT; OUT.mkdir(parents=True, exist_ok=True)
PAINTS = [(226, 44, 34), (38, 168, 72), (244, 132, 20), (142, 74, 222), (232, 234, 238)]          # red, green, orange, violet, white
FOE = (38, 104, 226)
A = R.ARGS


def ball(x, y, z, r, m, s=(1, 1, 1), parent=None, seg=40):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=r, location=(x, y, z)); o = bpy.context.object; o.scale = s; return finish(o, m, parent=parent)
def cone(x, y, z, r, h, m, parent=None, verts=8, rot=(0, 0, 0), r2=0.0, bevel=.03):
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r, radius2=r2, depth=h, location=(x, y, z), rotation=rot); return finish(bpy.context.object, m, bevel, 2, smooth=verts > 10, parent=parent)
def turnbox(rot, *a, **k): o = box(*a, **k); o.rotation_euler = rot; return o


def tracks(root, L, wheels, m, steel, hub, w=1.0, y=1.45, top=1.35):
    pts = [(-L, .55), (-L + .45, 0), (L - .45, 0), (L, .55), (L, .95), (L - .5, top), (-L + .5, top), (-L, .95)]
    for s in (-1, 1):
        poly(pts, s * y - w / 2, s * y + w / 2, m, .16, root)
        for i in range(wheels):
            x = -(L - .9) + i * 2 * (L - .9) / (wheels - 1); r = min(.45, (L - .9) / (wheels - 1) * .9)
            cyl(x, s * y - w / 2 - .02, .62, r, .16, steel, parent=root); cyl(x, s * y - w / 2 - .12, .62, r * .4, .12, hub, parent=root)
        n = int(L * 5)
        for i in range(n): box(-L + .6 + i * (2 * L - 1.2) / (n - 1), s * y, -.01, .16, w + .06, .12, m, .03, root)


def common(col):
    return dict(paint=mat("paint", col, .32, 0, .6), deep=mat("deep", tuple(int(c * .55) for c in col), .42, 0, .4), dark=mat("dark", (34, 35, 40), .55), steel=mat("steel", (158, 162, 172), .33, .85),
                cream=mat("cream", (250, 236, 206), .5), glow=mat("glow", (255, 226, 130), .4, emit=3.0), red=mat("rg", (255, 50, 30), .4, emit=4.0), black=mat("bore", (12, 12, 14), .9), glass=mat("glass", (20, 40, 60), .08, 0, 1))


def player(tier, col):
    if tier == 0: return tank(col, detail=True)
    root = empty(); m = common(col); p, d, k, s = m["paint"], m["deep"], m["dark"], m["steel"]
    if tier == 1:
        tracks(root, 3.3, 6, k, s, p)
        poly([(-3.2, 1.2), (-2.9, 2.15), (-2.3, 2.5), (2.2, 2.5), (3.1, 1.9), (3.35, 1.2), (2.5, .8), (-2.5, .8)], -1.25, 1.25, p, .14, root)
        for y in (-1.98, 1.98):
            for i in range(4): box(-2.1 + i * 1.4, y, 1.32, 1.24, .14, .72, p, .06, root)                 # side skirts
        box(0, -1.32, 2.2, 4.4, .12, .2, m["cream"], .03, root)
        cyl(-2.75, 0, 2.62, .42, 2.0, d, "Y", .08, root); cyl(0, 0, 2.6, 1.6, .3, s, "Z", .06, root)
        poly([(-1.6, 2.65), (-1.25, 3.55), (.9, 3.6), (1.65, 2.65)], -1.15, 1.15, p, .22, root); cyl(-.5, .1, 3.7, .5, .22, s, "Z", .05, root)
        cyl(-1.2, .7, 4.3, .035, 1.7, s, "Z", 0, root, 12); ball(-1.2, .7, 5.1, .11, m["glow"], parent=root)
        for x in (-2.9, 3.0): cyl(x, -1.2, 1.75, .2, .16, m["glow"], parent=root)
        return root
    tracks(root, 3.7, 7, k, s, p, 1.15, 1.55, 1.5)
    poly([(-3.7, 1.3), (-3.4, 2.4), (-2.6, 2.85), (2.4, 2.85), (3.5, 2.1), (3.8, 1.3), (2.9, .8), (-2.9, .8)], -1.35, 1.35, p, .16, root)
    for y in (-2.16, 2.16):
        poly([(-3.4, 1.0), (-3.2, 1.95), (3.0, 1.95), (3.55, 1.0)], y - .1, y + .1, p, .07, root)
        for i in range(5): cyl(-2.4 + i * 1.2, y - .12, 1.68, .1, .08, s, parent=root)
        box(0, y - .12, 1.3, 5.6, .06, .12, m["glow"], .02, root)
    for i in range(3): cone(4.15, -1.1 + i * 1.1, 1.2, .3, .9, s, root, 16, (0, math.pi / 2, 0))
    for y in (-.6, .6): cyl(-3.3, y, 3.2, .22, 1.3, s, "Z", .04, root); cyl(-3.3, y, 3.86, .15, .04, m["black"], "Z", 0, root)
    cyl(0, 0, 3.0, 1.85, .35, s, "Z", .08, root); poly([(-2.0, 3.1), (-1.7, 4.15), (.9, 4.3), (1.95, 3.5), (1.9, 3.1)], -1.3, 1.3, p, .24, root)
    box(-.3, -1.5, 4.1, 1.7, .5, .8, d, .1, root)                                                         # rocket pod
    for i in range(3): cyl(-.85 + i * .55, -1.76, 4.1, .2, .1, m["black"], parent=root); cyl(-.85 + i * .55, -1.8, 4.1, .12, .1, m["red"], parent=root)
    cyl(-.4, .3, 4.4, .5, .24, s, "Z", .05, root); cyl(-1.5, .8, 5.0, .035, 1.6, s, "Z", 0, root, 12); ball(-1.5, .8, 5.8, .12, m["glow"], parent=root)
    return root


def barrel(tier, col, scale=1.0):
    if tier == 0: return gun(col)
    root = empty(); m = common(col); s = m["steel"]
    if tier == 1:
        cyl(1.7, 0, 0, .42, 3.4, s, "X", .05, root); cyl(1.1, 0, 0, .6, 1.0, m["paint"], "X", .08, root); cyl(2.55, 0, 0, .5, .2, m["paint"], "X", .04, root)
        cyl(3.75, 0, 0, .62, .9, s, "X", .1, root); box(3.75, 0, 0, .3, 1.5, .5, m["dark"], .05, root); cyl(4.21, 0, 0, .38, .04, m["black"], "X", 0, root)
    else:
        cyl(1.2, 0, 0, .8, 1.5, m["paint"], "X", .12, root)
        for z in (-.42, .42): cyl(2.5, 0, z, .36, 3.8, s, "X", .05, root); cyl(4.35, 0, z, .48, .7, m["dark"], "X", .08, root); cyl(4.71, 0, z, .28, .04, m["red"], "X", 0, root)
        for x in (2.3, 2.9, 3.5): box(x, 0, 0, .16, .95, 1.5, m["paint"], .05, root)
    return root


def foe(kind):
    root = empty(); m = common({"scout": (20, 170, 180), "trooper": FOE, "mortar": (150, 60, 200), "heavy": (62, 78, 120), "crusher": (150, 24, 40), "drill": (240, 176, 20), "frost": (150, 214, 246), "magma": (40, 32, 34)}.get(kind, FOE))
    p, d, k, s = m["paint"], m["deep"], m["dark"], m["steel"]
    if kind == "trooper": return tank(FOE, detail=True)
    if kind == "wreck": return tank(FOE, True)
    if kind == "scout":
        tracks(root, 2.3, 4, k, s, p, .8, 1.15, 1.1); poly([(-2.4, 1.0), (-1.9, 1.75), (.9, 1.85), (2.5, 1.0), (1.8, .7), (-1.8, .7)], -1.0, 1.0, p, .12, root); ball(-.1, 0, 1.8, .95, p, (1.15, 1, .75), root); ball(.5, -.5, 2.05, .42, m["glass"], parent=root)
        cyl(-1.5, .3, 3.0, .04, 2.6, s, "Z", 0, root, 12); poly([(-1.5, 4.3), (-1.5, 3.5), (-.4, 3.9)], .28, .32, m["red"], .01, root); cyl(1.9, -1.0, 1.35, .16, .12, m["glow"], parent=root)
    if kind == "mortar":
        tracks(root, 2.7, 5, k, s, p); poly([(-2.8, 1.2), (-2.9, 2.5), (-1.7, 2.7), (-1.2, 2.0), (1.2, 2.0), (1.7, 2.7), (2.9, 2.5), (2.8, 1.2), (2.1, .8), (-2.1, .8)], -1.3, 1.3, p, .12, root)
        for x in (-2.25, 2.25): box(x, -1.36, 1.95, .7, .1, .5, m["cream"], .04, root)
        for i in range(3): cyl(-.5 + i * .5, -1.45, 1.6, .2, .3, m["red"] if i == 1 else s, "Y", .04, root)
        cyl(0, 0, 2.1, 1.1, .5, s, "Z", .08, root)
    if kind == "heavy":
        tracks(root, 3.6, 7, k, s, d, 1.2, 1.6, 1.6); poly([(-3.6, 1.4), (-3.5, 2.7), (3.0, 2.8), (3.7, 1.4), (2.8, .8), (-2.8, .8)], -1.5, 1.5, p, .12, root)
        for x in range(-2, 3): box(x * 1.2, -1.6, 2.1, .95, .2, .8, d, .07, root)
        poly([(-2.2, 2.9), (-2.0, 4.2), (1.6, 4.2), (2.2, 2.9)], -1.45, 1.45, p, .14, root); box(0, -1.52, 3.3, 2.9, .1, .26, m["red"], .03, root); cyl(-.8, .2, 4.35, .55, .3, s, "Z", .06, root)
        for x in (-1.6, .9): cyl(x, .9, 4.6, .16, .8, s, "Z", .03, root)
    if kind == "bunker":
        con = mat("con", (150, 148, 140), .85); sand = mat("sand", (196, 168, 112), .9)
        ball(0, .2, .4, 3.1, con, (1, .7, .92), root, 48); cyl(0, .2, .3, 3.3, .7, con, "Z", .15, root); box(0, -1.7, 1.75, 2.6, .8, .5, m["black"], .08, root); box(0, -1.95, 2.12, 3.0, .5, .22, s, .05, root)
        for x in (-.6, .6): ball(x, -2.0, 1.75, .15, m["red"], parent=root)
        for r in range(2):
            for i in range(6 - r): ball(-2.7 + r * .5 + i * 1.08, -2.4, .3 + r * .5, .55, sand, (1, .7, .55), root, 20)
        cyl(0, 0, 3.05, .9, .4, s, "Z", .06, root)
    if kind == "chopper":
        ball(.2, 0, 0, 1.5, p, (1.25, .85, .85), root); ball(1.05, -.25, .15, 1.05, m["glass"], (1, .85, .8), root); poly([(-1, .45), (-4.2, .75), (-4.3, .4), (-1, -.4)], -.2, .2, p, .08, root); poly([(-4.0, .4), (-4.7, 1.7), (-4.2, 1.7), (-3.5, .5)], -.08, .08, d, .04, root)
        cyl(-4.3, -.25, 1.1, .6, .06, s, "Y", 0, root); cyl(0, 0, 1.4, .16, .8, s, "Z", .03, root); box(0, 0, 1.2, 1.2, .8, .35, d, .1, root); box(-.6, -1.25, .1, 1.0, .08, .22, m["cream"], .03, root)
        for y in (-.8, .8):
            cyl(.1, y, -1.75, .09, 3.4, s, "X", .02, root)
            for x in (-.8, .9): cyl(x, y * .9, -1.45, .06, .7, s, "Z", 0, root)
    if kind == "crusher":
        tracks(root, 6.4, 9, k, s, p, 1.7, 2.3, 2.6); bone = mat("bone", (244, 232, 204), .4)
        poly([(-6.6, 2.4), (-6.2, 4.6), (-4.6, 5.3), (4.6, 5.3), (6.2, 4.4), (6.6, 2.4), (5, 1.3), (-5, 1.3)], -2.2, 2.2, p, .2, root)
        for i in range(7): cone(-5.1 + i * .95, -2.6, 2.75, .45, 1.1, bone, root, 4, (math.pi, 0, .785)); cone(-4.6 + i * .95, -2.7, 1.55, .42, 1.0, bone, root, 4, (0, 0, .785))
        for x in (-4.4, -2.2): ball(x, -2.25, 4.15, .55, m["red"], (1, .5, 1), root); turnbox((0, .45 if x > -3 else -.45, 0), x, -2.45, 4.72, 1.5, .4, .3, k, .06, root)
        for i in range(4): cyl(1.6 + i * 1.15, -2.3, 3.7, .32, .3, s, "Y", .06, root)
        cyl(.6, 0, 5.4, 2.6, .5, s, "Z", .1, root); poly([(-2.1, 5.6), (-1.6, 7.4), (2.4, 7.5), (3.3, 5.6)], -1.9, 1.9, p, .3, root); box(.6, -2.0, 6.4, 3.0, .15, .35, m["cream"], .04, root)
        for y in (-.8, .8): cyl(5.2, y, 6.0, .35, 2.4, s, "Z", .06, root); cyl(5.2, y, 7.22, .24, .05, m["red"], "Z", 0, root)
    if kind == "drill":
        tracks(root, 5.2, 8, k, s, p, 1.5, 2.0, 2.2); poly([(-4.6, 2.0), (-4.6, 4.8), (-3.6, 5.5), (3.6, 5.5), (5.2, 4.4), (5.4, 2.0), (4, 1.2), (-4, 1.2)], -1.9, 1.9, p, .2, root)
        for i in range(6): turnbox((0, .6, 0), -3.2 + i * 1.3, -1.98, 2.7, .5, .1, 1.5, k, .02, root)
        cyl(-5.0, 0, 3.3, 2.0, .9, s, "X", .12, root)
        for i in range(9): r = 1.95 * (1 - i / 9.0); cyl(-5.7 - i * .42, 0, 3.3, r, .32, s if i % 2 else k, "X", .1, root, 48, r * .86)
        ball(1.4, -1.6, 4.4, 1.0, m["glass"], (1.2, .6, .8), root); ball(3.6, -2.0, 3.9, .32, m["glow"], parent=root); cyl(0.8, 0, 5.6, 1.7, .5, s, "Z", .1, root); ball(.8, 0, 5.8, 1.55, p, (1, 1, .8), root)
    if kind == "frost":
        ice = mat("ice", (170, 226, 255), .08, 0, 1, .12); b = ice.node_tree.nodes["Principled BSDF"].inputs; b["Transmission Weight"].default_value = .35
        tracks(root, 5.4, 8, mat("ft", (46, 66, 100), .4), s, p, 1.5, 2.1, 2.2); poly([(-5.5, 2.0), (-5.0, 4.2), (-3.8, 4.8), (3.8, 4.8), (5.0, 4.2), (5.5, 2.0), (4.2, 1.2), (-4.2, 1.2)], -2.0, 2.0, mat("fw", (236, 244, 252), .3, 0, .6), .2, root)
        box(0, -2.1, 3.0, 8.6, .12, .4, p, .04, root); random.seed(4)
        for i in range(16):
            x = -4.8 + i * .64; h = random.uniform(1.2, 3.2) * (1.15 - abs(x) / 9); cone(x, random.uniform(-1.4, 1.5), 4.6 + h / 2, random.uniform(.4, .7), h, ice, root, 6, (random.uniform(-.2, .2), x * .09, random.random()), .02)
        for i in range(8): cone(-4.2 + i * 1.2, -2.2, 1.75, .26, 1.1, ice, root, 6, (math.pi, 0, 0))
        cyl(0, 0, 4.9, 2.2, .5, s, "Z", .1, root); ball(0, 0, 5.1, 2.0, p, (1, 1, .85), root); ball(-1.0, -1.6, 5.5, .35, m["red"], parent=root); ball(.5, -1.75, 5.5, .35, m["red"], parent=root)
    if kind == "magma":
        lava = mat("lava", (255, 90, 10), .5, emit=6.0); rock = mat("rock", (52, 44, 46), .8)
        tracks(root, 5.8, 8, k, lava, k, 1.6, 2.2, 2.3); poly([(-5.9, 2.0), (-5.2, 4.6), (-3.0, 5.6), (3.2, 5.6), (5.4, 4.4), (5.9, 2.0), (4.6, 1.2), (-4.6, 1.2)], -2.1, 2.1, rock, .25, root); random.seed(8)
        for i in range(14): q = turnbox((random.random(), random.random(), random.random()), random.uniform(-5, 5), random.uniform(-2.0, 1.6), random.uniform(3.6, 5.6), 1.4, 1.1, 1.0, rock, .15, root)
        for i in range(13): x = -5.0 + i * .8; turnbox((0, random.uniform(-.9, .9), 0), x, -2.3, 2.9 + .7 * math.sin(i * 1.7), 1.1, .3, .17, lava, .04, root)
        cyl(0, 0, 5.7, 2.4, .6, k, "Z", .1, root); poly([(-2.2, 5.9), (-1.4, 7.6), (1.5, 7.6), (2.3, 5.9)], -1.8, 1.8, rock, .3, root)
        for x in (-1.0, .9): turnbox((0, .4 if x > 0 else -.4, 0), x, -1.95, 6.9, 1.0, .3, .3, lava, .05, root)
        for x in (-4.2, 4.0): cone(x, .6, 6.4, 1.0, 2.0, rock, root, 10, r2=.55); cyl(x, .6, 7.42, .5, .1, lava, "Z", 0, root)
    if kind == "saucer":
        hull = mat("sh", (96, 104, 122), .28, .8); cyl(0, 0, 0, 7.2, .9, hull, "Z", .35, root, 96, 6.0); cyl(0, 0, .75, 5.6, .8, m["paint"], "Z", .25, root, 96, 4.0); cyl(0, 0, -.8, 6.0, .9, hull, "Z", .3, root, 96); cyl(0, 0, -1.4, 3.4, .6, k, "Z", .2, root, 64, 4.4)
        for i in range(22): a = i / 22 * math.tau; ball(6.9 * math.cos(a), 6.9 * math.sin(a), .05, .34, m["red"] if i % 2 else m["glow"], parent=root, seg=20)
        tv(root, (0, -.6, 3.0), .75)
        g = mat("dome", (200, 230, 255), .02, 0, 1); b = g.node_tree.nodes["Principled BSDF"].inputs; b["Transmission Weight"].default_value = 1; b["IOR"].default_value = 1.05; ball(0, 0, 1.2, 3.7, g, (1, 1, 1.05), root, 64)
    return root


def tv(root, at, k=1.0):
    """General Static: an old television with a peaked cap and a bad picture"""
    e = empty(); e.parent = root; e.location = at; e.scale = (k, k, k); wood = mat("w", (120, 62, 30), .35, 0, .5); dark = mat("td", (26, 26, 30), .5); steel = mat("ts", (190, 190, 196), .3, .9); capm = mat("cap", (40, 50, 40), .6); g = mat("tg", (232, 172, 60), .3, .9)
    box(0, 0, 0, 4.4, 2.6, 3.3, wood, .3, e, 5); box(-.45, -1.3, 0, 3.2, .2, 2.7, dark, .25, e, 5)
    scr = mat("scr", (150, 220, 235), .2, 0, 1); t = scr.node_tree; n = t.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 26; w = t.nodes.new("ShaderNodeTexWave"); w.inputs["Scale"].default_value = 3.2; w.bands_direction = "Z"; mu = t.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY"
    r = t.nodes.new("ShaderNodeValToRGB"); r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = .42, .6; c = t.nodes.new("ShaderNodeTexCoord"); b = t.nodes["Principled BSDF"].inputs
    t.links.new(c.outputs["Object"], n.inputs["Vector"]); t.links.new(c.outputs["Object"], w.inputs["Vector"]); t.links.new(n.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b["Emission Color"]); b["Emission Strength"].default_value = .9
    box(-.45, -1.42, 0, 2.8, .16, 2.3, scr, .22, e, 5); blk = mat("eye", (8, 8, 12), .5)
    for x, a in ((-1.05, .4), (.2, -.4)): turnbox((0, a, 0), x, -1.53, .4, .85, .1, .34, blk, .04, e)                    # angry eyes
    for i in range(5): turnbox((0, .75 if i % 2 else -.75, 0), -1.25 + i * .4, -1.53, -.55, .55, .1, .13, blk, .02, e)
    for z in (.8, .05): cyl(1.7, -1.4, z, .3, .3, steel, "Y", .05, e)
    for i in range(4): box(1.7, -1.35, -.5 - i * .22, .7, .1, .09, dark, .02, e)
    cyl(0, .1, 1.95, 1.9, .5, capm, "Z", .08, e, 64); cyl(0, .1, 2.5, 2.1, .8, capm, "Z", .2, e, 64, 2.55); ball(0, .1, 2.86, 2.5, capm, (1, 1, .26), e); cyl(0, -1.2, 1.78, 1.5, .14, dark, "Z", .05, e, 48); cyl(0, -1.86, 2.3, .42, .16, g, "Y", .04, e, 5)
    return e


def foegun(kind):
    root = empty(); m = common({"scout": (20, 170, 180), "mortar": (150, 60, 200), "heavy": (62, 78, 120), "crusher": (150, 24, 40), "drill": (240, 176, 20), "frost": (150, 214, 246), "magma": (60, 48, 48)}.get(kind, FOE)); p, s, k, b = m["paint"], m["steel"], m["dark"], m["black"]
    if kind in ("trooper", "bunker"): return gun(FOE if kind == "trooper" else (120, 118, 112))
    if kind == "scout": cyl(1.2, 0, 0, .24, 2.4, s, "X", .04, root); cyl(2.45, 0, 0, .34, .4, k, "X", .05, root); cyl(.4, 0, 0, .42, .6, p, "X", .06, root)
    if kind == "mortar": cyl(1.0, 0, 0, .82, 2.0, s, "X", .1, root, r2=.95); cyl(2.05, 0, 0, 1.1, .4, p, "X", .1, root); cyl(2.27, 0, 0, .75, .04, b, "X", 0, root)
    if kind == "heavy": cyl(1.9, 0, 0, .5, 3.8, s, "X", .05, root); cyl(1.2, 0, 0, .74, 1.4, p, "X", .1, root); cyl(3.9, 0, 0, .78, 1.0, k, "X", .12, root); cyl(4.42, 0, 0, .46, .04, b, "X", 0, root)
    if kind == "chopper": cyl(.9, 0, 0, .3, 1.8, s, "X", .05, root); cyl(1.85, 0, 0, .4, .3, k, "X", .04, root)
    if kind in ("crusher", "drill", "frost"):
        cyl(3.0, 0, 0, .85, 6.0, s, "X", .08, root); cyl(1.9, 0, 0, 1.2, 2.2, p, "X", .14, root); cyl(6.1, 0, 0, 1.25, 1.5, k if kind != "frost" else p, "X", .16, root); cyl(6.87, 0, 0, .8, .06, b, "X", 0, root)
        for x in (3.6, 4.3): cyl(x, 0, 0, 1.02, .25, p, "X", .05, root)
    if kind == "magma":
        lava = mat("lava", (255, 90, 10), .5, emit=6.0)
        for z in (-.75, .75): cyl(2.6, 0, z, .62, 5.2, k, "X", .08, root); cyl(5.3, 0, z, .85, .9, p, "X", .14, root); cyl(5.77, 0, z, .55, .05, lava, "X", 0, root)
        for x in (1.6, 2.6, 3.6): box(x, -.1, 0, .22, 1.6, 2.5, lava, .05, root)
    if kind == "saucer": cyl(1.6, 0, 0, .55, 3.2, s, "X", .06, root); cyl(3.2, 0, 0, .9, .8, k, "X", .1, root, r2=1.1); cyl(3.63, 0, 0, .8, .05, m["red"], "X", 0, root)
    return root


# picture size on the field, and how far its middle is above the wheels (units)
UNITS = dict(scout=(80, 2.0), trooper=(80, 2.0), mortar=(80, 2.0), heavy=(96, 2.6), bunker=(96, 1.8), chopper=(112, 0), crusher=(176, 4.4), drill=(200, 4.0), frost=(176, 4.6), magma=(176, 4.6), saucer=(176, 1.6), wreck=(80, 2.0))


def units():
    for t in range(3):
        for c, col in enumerate(PAINTS):
            scene(96 * 3, 96 * 3, 96); player(t, col); sprite_view(96, 2.6); shoot("units/p%d%d.png" % (t, c))
            scene(112 * 3, 112 * 3, 96); barrel(t, col); sprite_view(112, 0); shoot("units/pg%d%d.png" % (t, c))
    for k, (n, up) in UNITS.items():
        if "--only" in A and k not in A: continue
        scene(n * 3, n * 3, 110); foe(k); sprite_view(n, up); shoot("units/%s.png" % k)
        if k != "wreck": g = 160 if n >= 176 else 112; scene(g * 3, g * 3, 96); foegun(k); sprite_view(g, 0); shoot("units/%s_g.png" % k)


def show(build, name, w, h, size, at, turn=-28, gunz=None, gunk=None, ang=30):
    scene(w * 2, h * 2, 200); p = empty(); p.rotation_euler = (0, 0, math.radians(turn)); r = build(); r.parent = p
    if gunk: g = gunk(); q = empty(); q.parent = p; q.location = (0, 0, gunz); q.rotation_euler = (0, -math.radians(ang), 0); g.parent = q
    camera((0, -40, 13), (0, 0, at), ortho=size); light("AREA", (-9, -12, 14), (0, 0, 2), 3600, 7, (1, .93, .82)); light("AREA", (13, -5, 6), (0, 0, 2), 1100, 6, (.55, .7, 1)); light("AREA", (2, 13, 9), (0, 0, 3), 3000, 6, (1, .7, .75)); shoot(name)


GUNZ = (2.55, 3.1, 3.7)
def heroes():
    for t in range(3):
        for c, col in enumerate(PAINTS): show(lambda: player(t, col), "hero/p%d%d.png" % (t, c), 440, 340, (10.5, 12, 13)[t], (2.3, 2.6, 3.0)[t], -28, GUNZ[t], lambda: barrel(t, col), 32)
    for k, size, at, z in (("crusher", 21, 4.6, 6.5), ("drill", 23, 3.8, 6.2), ("frost", 21, 4.6, 5.6), ("magma", 21, 4.8, 6.6), ("saucer", 20, 1.2, -1.4)):
        show(lambda: foe(k), "hero/%s.png" % k, 440, 340, size, at, 24, z, lambda: foegun(k), 215 if k == "saucer" else 150)


def faces():
    def sarge():
        e = empty(); m = common((60, 96, 60)); s, k = m["steel"], m["dark"]; body = mat("bx", (226, 60, 40), .3, 0, .6)
        box(0, 0, 0, 6.0, 2.2, 3.4, body, .3, e, 5); box(0, -1.05, 0, 5.6, .2, 3.0, k, .15, e)
        for x in (-1.75, 1.75): cyl(x, -1.2, .25, 1.15, .25, s, "Y", .06, e); cyl(x, -1.3, .25, .95, .2, k, "Y", .05, e); ball(x, -1.35, .25, .55, mat("ew", (255, 250, 236), .3, 0, .6), (1, .5, 1), e); ball(x + .12, -1.6, .2, .24, m["black"], (1, .5, 1), e); turnbox((0, .25 if x < 0 else -.25, 0), x, -1.55, 1.1, 1.5, .3, .28, m["paint"], .06, e)
        box(0, -1.2, .1, 1.1, .2, 1.0, m["cream"], .08, e)
        for x in (-.25, .25): cyl(x, -1.32, .1, .18, .1, k, "Y", .02, e, 12)
        poly([(-1.3, -1.0), (1.3, -1.0), (.9, -1.45), (-.9, -1.45)], -1.35, -1.1, m["cream"], .06, e); ball(0, 0, 1.35, 3.0, m["paint"], (1.05, .62, .72), e, 48); cyl(0, 0, 1.55, 3.45, .22, m["paint"], "Z", .08, e, 64).scale = (1, .64, 1)
        cyl(0, -1.85, 2.4, .42, .2, mat("star", (255, 214, 90), .3, .6), "Y", .03, e, 5); return e
    show(sarge, "face/sarge.png", 300, 300, 9, .8, -14); show(lambda: tv(empty(), (0, 0, 0)), "face/static.png", 300, 300, 7.4, .5, 16)


def things():
    """scenery (two for each world), props and the weapons' pictures"""
    def small(name, n, up, build):
        if "--only" in A and name not in A: return
        scene(n * 3, n * 3, 96); build(); sprite_view(n, up); shoot("things/%s.png" % name)
    trunk = lambda: mat("tr", (110, 72, 44), .8)
    def tree(): t = trunk(); g = mat("g", (70, 176, 62), .7); cyl(0, 0, 1.3, .32, 2.6, t, "Z", .05); [ball(x, y, z, r, g, seg=10) for x, y, z, r in ((0, 0, 4.0, 1.6), (-1.0, -.4, 3.2, 1.1), (1.0, -.3, 3.3, 1.15), (.2, -.6, 5.0, 1.0))]
    def bush(): g = mat("g", (96, 196, 66), .7); f = mat("f", (255, 120, 170), .5); [ball(x, y, z, r, g, seg=10) for x, y, z, r in ((0, 0, .8, 1.1), (-1.1, 0, .6, .8), (1.1, 0, .6, .8))]; [ball(x, -1.0, z, .17, f, seg=12) for x, z in ((-.9, .8), (-.2, 1.2), (.5, .7), (1.2, .8))]
    def cactus():
        g = mat("g", (72, 150, 84), .6); cyl(0, 0, 2.2, .6, 4.4, g, "Z", .3, verts=12); ball(0, 0, 4.4, .6, g, seg=12); cyl(-.9, 0, 2.0, .34, 1.5, g, "X", .1, verts=12); cyl(-1.5, 0, 2.7, .36, 1.5, g, "Z", .15, verts=12); cyl(.9, 0, 2.6, .32, 1.4, g, "X", .1, verts=12); cyl(1.4, 0, 3.3, .34, 1.5, g, "Z", .15, verts=12); ball(0, -.2, 5.0, .3, mat("f", (255, 100, 150), .5), seg=12)
    def bones(): b = mat("b", (244, 228, 196), .55); k = mat("k", (30, 20, 20), .9); ball(0, 0, .9, 1.1, b, (1.2, .9, .9)); box(0, -.5, .3, 1.3, .7, .6, b, .15); [ball(x, -.85, 1.0, .3, k, seg=16) for x in (-.45, .45)]; [cone(x, 0, 1.7, .25, 1.6, b, None, 12, (0, .9 if x > 0 else -.9, 0)) for x in (-1.5, 1.5)]
    def pine(): t = trunk(); g = mat("g", (36, 110, 92), .7); s = mat("s", (244, 250, 255), .5); cyl(0, 0, .6, .28, 1.2, t, "Z", .03); [(cone(0, 0, z, r, 2.0, g, None, 9), cone(0, 0, z + .42, r * .62, 1.2, s, None, 9)) for z, r in ((1.9, 1.7), (3.1, 1.35), (4.2, .95))]
    def crystal(): i = mat("i", (120, 220, 255), .08, 0, 1, .5); [cone(x, y, h / 2 - .1, r, h, i, None, 6, (0, a, 0), .05) for x, y, r, h, a in ((0, 0, .6, 3.8, .05), (-.9, -.1, .45, 2.4, -.35), (.9, -.2, .5, 2.8, .3), (.3, -.6, .35, 1.5, .1))]
    def burnt(): k = mat("k", (44, 36, 40), .85); o = mat("o", (255, 100, 20), .5, emit=5); cyl(0, 0, 1.9, .34, 3.8, k, "Z", .05, verts=9, r2=.18); [cyl(x, 0, z, .14, 1.9, k, "Z", .02, verts=8, r2=.05).__setattr__("rotation_euler", (0, a, 0)) for x, z, a in ((-.6, 2.8, -.8), (.7, 3.3, .8), (.4, 2.2, 1.0))]; [ball(x, -.3, z, .13, o, seg=10) for x, z in ((0, 1.0), (.05, 1.9), (-.1, 2.6))]
    def lavarock(): k = mat("k", (56, 46, 50), .85); o = mat("o", (255, 90, 15), .5, emit=6); cone(0, 0, 1.0, 1.7, 2.1, k, None, 9, r2=.7); cyl(0, 0, 2.06, .55, .1, o, "Z", 0, verts=9); [turnbox((0, a, 0), x, -1.2 + abs(x) * .2, 1.0, .16, .5, 1.5, o, .04) for x, a in ((-.5, .3), (.3, -.2))]
    def dish(): s = mat("s", (200, 206, 216), .3, .7); cyl(0, 0, 1.1, .18, 2.2, s, "Z", .02); [cyl(x, 0, .5, .08, 1.3, s, "Z", 0).__setattr__("rotation_euler", (0, -x * .8, 0)) for x in (-.5, .5)]; o = ball(0, 0, 3.0, 1.6, mat("d", (240, 244, 250), .4), (1, 1, .32)); o.rotation_euler = (.75, .5, 0); ball(.5, -.9, 3.9, .16, mat("r", (255, 40, 30), .4, emit=6), seg=12)
    def flag(): s = mat("s", (210, 210, 216), .3, .8); cyl(-.8, 0, 2.2, .08, 4.4, s, "Z", 0); poly([(-.8, 4.3), (1.6, 4.15), (1.45, 3.4), (1.6, 2.7), (-.8, 2.85)], -.04, .04, mat("f", (255, 70, 50), .5), .01); ball(0.2, .2, 0, 1.0, mat("r", (150, 146, 158), .9), (1.4, 1, .4), seg=12)
    for n, b in (("d00", tree), ("d01", bush), ("d10", cactus), ("d11", bones), ("d20", pine), ("d21", crystal), ("d30", burnt), ("d31", lavarock), ("d40", dish), ("d41", flag)): small(n, 72, 2.6, b)
    def drum(): r = mat("r", (222, 40, 26), .35, 0, .5); s = mat("s", (180, 180, 186), .3, .9); cyl(0, 0, 1.4, 1.0, 2.8, r, "Z", .1); [cyl(0, 0, z, 1.07, .16, s, "Z", .04) for z in (.12, 1.0, 1.85, 2.7)]; o = cone(0, -1.05, 1.42, .5, .06, mat("y", (255, 210, 40), .4), None, 3, (math.pi / 2, 0, 0)); o.rotation_euler = (math.pi / 2, 0, 0)
    small("drum", 40, 1.4, drum)
    def crate(): w = mat("w", (196, 132, 66), .6); k = mat("k", (128, 80, 40), .6); y = mat("y", (255, 210, 60), .4, .3); box(0, 0, 1.4, 2.6, 2.6, 2.6, w, .08); [box(x, 0, z, a, 2.75, b, k, .05) for x, z, a, b in ((-1.2, 1.4, .34, 2.76), (1.2, 1.4, .34, 2.76), (0, .2, 2.7, .34), (0, 2.6, 2.7, .34))]; cyl(0, -1.42, 1.4, .62, .12, y, "Y", .03, verts=5)
    small("crate", 40, 1.4, crate)
    def chute():
        a, b = mat("a", (250, 240, 220), .6), mat("b", (240, 80, 40), .6)
        for i in range(12):
            t0, t1 = i / 12 * math.tau, (i + 1) / 12 * math.tau; me = bpy.data.meshes.new("c"); v, f = [], []
            for j in range(9): q = j / 8 * math.pi / 2; v += [(3.2 * math.cos(q) * math.cos(t), 3.2 * math.cos(q) * math.sin(t), 2.3 * math.sin(q)) for t in (t0, t1)]
            f = [(2 * j, 2 * j + 1, 2 * j + 3, 2 * j + 2) for j in range(8)]; me.from_pydata(v, [], f); o = bpy.data.objects.new("c", me); bpy.context.collection.objects.link(o); finish(o, a if i % 2 else b)
        s = mat("s", (230, 224, 210), .6)
        for x in (-3.1, -1.4, 1.4, 3.1): o = cyl(x / 2, 0, -1.5, .05, 3.0 + abs(x) * .12, s, "Z", 0, verts=6); o.rotation_euler = (0, math.atan2(x, 3.0) * .98, 0)
    small("chute", 80, .2, chute)
    def coin(): g = mat("g", (255, 196, 40), .22, .75); e = empty(); cyl(0, 0, 0, 1.5, .34, g, "Y", .08, e, 64); cyl(0, -.18, 0, 1.15, .1, mat("g2", (255, 220, 110), .3, .6), "Y", .03, e, 64); poly([(-.5, .7), (.5, .7), (.5, .35), (.2, .35), (.2, -.7), (-.2, -.7), (-.2, .35), (-.5, .35)], -.34, -.2, g, .03, e); e.rotation_euler = (0, 0, .35)
    small("coin", 36, 0, coin)
    def tape(col):
        b = mat("b", col, .3, 0, .6); k = mat("k", (24, 24, 28), .5); w = mat("w", (250, 244, 230), .5); box(0, 0, 0, 5.4, .9, 3.4, b, .22); box(0, -.42, .35, 4.6, .14, 1.9, w, .12); box(0, -.5, .2, 2.8, .1, .9, k, .12); poly([(-1.7, -1.7), (-1.4, -1.0), (1.4, -1.0), (1.7, -1.7)], -.56, -.4, b, .05)
        for x in (-.85, .85): cyl(x, -.56, .2, .32, .1, w, "Y", .03, verts=6)
    for i, c in enumerate(((60, 190, 70), (250, 140, 40), (90, 190, 250), (240, 50, 40), (170, 90, 240))): small("tape%d" % i, 72, 0, lambda: tape(c))
    # the ten weapons, tipped to the right
    def weapon(i):
        e = empty(); m = common([(210, 60, 40), (240, 150, 30), (120, 124, 134), (150, 96, 50), (60, 190, 90), (40, 160, 220), (190, 70, 210), (230, 230, 236), (40, 42, 50), (240, 200, 30)][i]); p, s, k = m["paint"], m["steel"], m["dark"]
        def round_(x, z, r, L, a, b): cyl(x, 0, z, r, L, a, "Z", .06, e); ball(x, 0, z + L / 2, r, b, (1, 1, 1.5), e); cyl(x, 0, z - L / 2, r * 1.12, .3, s, "Z", .05, e)
        if i == 0: round_(0, -.5, .95, 2.6, s, p)
        if i == 1: [round_(x, -.4 - abs(x) * .3, .6, 2.0, s, p) for x in (-1.45, 0, 1.45)]
        if i == 2: cyl(0, 0, 1.2, 1.0, 1.6, p, "Z", .1, e); [cyl(0, 0, .2 - j * .42, 1.0 * (1 - j / 6), .34, s if j % 2 else k, "Z", .06, e) for j in range(6)]
        if i == 3: ball(0, 0, -.2, 1.7, p, (1.1, 1, .95), e, 14); cyl(0, 0, 1.5, .5, .7, m["deep"], "Z", .1, e, r2=.8); cyl(0, 0, 1.25, .62, .2, m["cream"], "Z", .05, e)
        if i == 4: ball(0, 0, 0, 1.7, p, parent=e); [cyl(0, 0, z, r, .16, m["cream"], "Z", .03, e) for z, r in ((.55, 1.63), (-.55, 1.63))]
        if i == 5: cyl(0, 0, 0, 1.7, 1.3, p, "Y", .15, e, 48); cyl(0, -.7, 0, 1.0, .2, s, "Y", .06, e); [cone(1.8 * math.cos(a), 0, 1.8 * math.sin(a), .3, .7, s, e, 12, (0, math.pi / 2 - a, 0)) for a in [j * math.tau / 10 for j in range(10)]]
        if i == 6: ball(0, 0, 0, 1.0, p, parent=e); [ball(1.45 * math.cos(a), -.2, 1.45 * math.sin(a), .62, p if j % 2 else s, parent=e) for j, a in enumerate([j * math.tau / 6 for j in range(6)])]
        if i == 7: cyl(0, 0, 0, .7, 2.8, p, "Z", .05, e); cone(0, 0, 1.95, .7, 1.2, m["red"], e, 32); [box(x, 0, -1.2, .7, .12, 1.0, m["red"], .05, e) for x in (-.9, .9)]; ball(0, -.65, .5, .3, m["glass"], parent=e); cyl(0, 0, -1.6, .45, .4, k, "Z", .05, e)
        if i == 8: ball(0, 0, -.3, 1.8, p, parent=e); cyl(0, 0, 1.6, .55, .5, s, "Z", .06, e); q = cyl(.3, 0, 2.2, .1, 1.0, m["cream"], "Z", 0, e); q.rotation_euler = (0, .5, 0); ball(.6, 0, 2.7, .28, m["glow"], parent=e)
        if i == 9:
            cyl(0, 0, 0, 1.15, 2.6, p, "Z", .12, e); ball(0, 0, 1.3, 1.15, p, (1, 1, .7), e); [box(0, -.02, z, 2.34, 2.34, .3, k, .12, e) for z in (-.7, .75)]; cyl(0, -1.14, 0, .7, .12, k, "Y", .03, e, 48); [cone(.36 * math.cos(a), -1.24, .36 * math.sin(a), .3, .06, m["glow"], e, 3, (math.pi / 2, -a + math.pi / 2, 0)) for a in (math.pi / 2, math.pi * 7 / 6, math.pi * 11 / 6)]; [box(x, 0, -1.6, .2, 1.4, .9, k, .05, e) for x in (-.9, .9)]
        e.rotation_euler = (0, math.radians(0 if i in (4, 5, 6) else 28), 0)
    for i in range(10): small("w%d" % i, 52, 0, lambda: weapon(i))


R.WORLDS += [
    dict(rock=(64, 44, 54), cap=(150, 62, 48), sun=(1, .5, .3), sky=(.4, .1, .08), seed=41, steep=1.35),
    dict(rock=(112, 112, 128), cap=(214, 214, 226), sun=(1, .98, .94), sky=(.10, .12, .24), seed=57, steep=.55)]
def ranges():
    for w, wd in enumerate(R.WORLDS):
        for layer in range(4):
            scene(1080, 736, 96, world=wd["sky"], strength=.9); ridge(wd, layer); camera((0, -90, 22), (0, 0, 14), ortho=108)
            light("SUN", (-14, -7, 11), (0, 0, 0), 4.2, col=wd["sun"]); light("SUN", (12, -10, 3), (0, 0, 0), .5, col=wd["sky"]); shoot("hills/w%d_%d.png" % (w, layer))


def ui():
    """the left panel and the top bar, keys and cards that are stretched to size (their middle repeats)"""
    def flat(w, h, name, build, clear=True, k=1.0):
        s = scene(w * 2, h * 2, 160, clear=clear, world=(.62, .64, .68), strength=.55); camera((0, 0, 900), (0, 0, 0), ortho=max(w, h)); s.camera.rotation_euler = (0, 0, 0); s.camera.data.clip_end = 3000
        light("SUN", (-300, 420, 420), (0, 0, 0), 2.1 * k, col=(1, .97, .92)); light("AREA", (-w * .4, h * .7, 700), (0, 0, 0), 4.0e6 * k, 500, (1, .96, .9)); build(); shoot("ui/" + name)
    P = lambda x, y, w, h, W, H: (x - W / 2 + 640, y - H / 2 + 314, w, h)                      # slab() thinks in a 1280 x 628 page
    enamel = lambda: mat("enamel", R.GREEN, .55); glass = lambda: mat("glass", R.BLACK, .28); steel = lambda: mat("scr", (170, 168, 158), .3, .9)
    def side():
        W, H = 200, 800; slab(P(-50, -50, 300, 900, W, H), 4, -30, -14, glass(), 1); holes = [(P(13, 85 + i * 134, 174, 70, W, H), 8) for i in range(4)]; slab(P(3, 3, 194, 794, W, H), 12, -10, 8, enamel(), 3, holes)
        for i in range(1, 4): slab(P(16, 51 + i * 134, 168, 2, W, H), 1, 7, 8.6, mat("deep", R.DEEP, .6), .4)
        cyl(0, 400 - 690, 11, 83, 7, mat("ring", (34, 34, 36), .45, .4), "Z", 2.2)
        for x, y in ((16, 18), (184, 18), (16, 784), (184, 784)): screw(x - W / 2 + 640, y - H / 2 + 314, 8, steel(), mat("slot", (30, 30, 30), .8))
    flat(200, 800, "side.png", side, False)
    def bar():
        W, H = 1080, 64; slab(P(-50, -50, 1200, 200, W, H), 4, -30, -14, glass(), 1); slab(P(2, 3, 1075, 58, W, H), 12, -10, 8, enamel(), 3, [(P(x, 12, w, 40, W, H), 7) for x, w in ((14, 296), (324, 330), (668, 146), (828, 170))])
    flat(1080, 64, "bar.png", bar, False)
    def key(col, down): 
        def f():
            z = 5 if down else 15; slab(P(2, 2, 156, 86, 160, 90), 18, 0, 3, mat("well", (22, 22, 24), .6), 1); slab(P(7, 6, 146, 76, 160, 90), 14, 2, z, mat("cap", col, .36, 0, .5), 3.5)
        return f
    for n, c in (("o", (232, 112, 22)), ("g", (92, 108, 78)), ("s", (84, 90, 100)), ("r", (206, 40, 30))): flat(160, 90, "key_%s.png" % n, key(c, 0), True, .42)
    def card(): slab(P(2, 2, 196, 196, 200, 200), 20, -10, 6, enamel(), 3, [(P(14, 14, 172, 172, 200, 200), 12)]); slab(P(10, 10, 180, 180, 200, 200), 12, -14, -8, glass(), 1)
    flat(200, 200, "card.png", card)
    for d in (0, 1):
        def fire():
            red = mat("red", (226, 34, 26), .22, 0, .9, .55 if d else 0); z = 6 if d else 15; cyl(0, 0, z / 2 + 2, 70, z + 8, red, "Z", 5); bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=63, location=(0, 0, z + 5)); o = bpy.context.object; o.scale = (1, 1, .14); finish(o, red)
        flat(160, 160, "fire_%d.png" % d, fire, True, .5)


# the map: mission places on the screen (also in src/levels.h)
NODES = [(110, 560), (205, 470), (150, 360), (270, 300), (385, 400), (480, 490), (420, 590), (560, 610), (650, 500), (600, 390), (700, 310), (820, 350), (900, 450), (840, 560), (960, 610), (1080, 540), (1130, 420), (1040, 330), (1130, 230), (1010, 160)]
def island():
    PIT = math.radians(48); s = scene(2560, 1600, 128, clear=False, world=(.6, .7, .95), strength=.55); camera((0, -120 * math.cos(PIT), 120 * math.sin(PIT)), (0, 0, 0), ortho=128); s.camera.data.clip_end = 400
    light("SUN", (-14, 4, 11), (0, 0, 0), 3.3, col=(1, .93, .8)); light("SUN", (12, -10, 6), (0, 0, 0), .5, col=(.6, .7, 1))
    W = lambda x, y: ((x - 640) / 10, (400 - y) / 10 / math.sin(PIT)); N = [W(*n) for n in NODES]; rnd = random.Random(3); COL = [(92, 188, 74), (236, 164, 88), (226, 242, 252), (74, 56, 60), (168, 166, 184)]
    def near(x, y): d = sorted((math.hypot(x - a, (y - b) * .8), i) for i, (a, b) in enumerate(N)); return d[0][0], d[0][1] // 4
    def path(x, y):
        best = 99
        for (a, b), (c, d) in zip(N, N[1:]): L = (c - a) ** 2 + (d - b) ** 2; t = max(0, min(1, ((x - a) * (c - a) + (y - b) * (d - b)) / L)); best = min(best, math.hypot(x - a - t * (c - a), y - b - t * (d - b)))
        return best
    mats = [mat("m%d" % i, c, .85) for i, c in enumerate(COL)] + [mat("beach", (246, 224, 160), .9), mat("road", (206, 158, 100), .8), mat("ash", (150, 60, 40), .8)]; nx, ny = 170, 140; v, f, mi = [], [], []; hs = {}
    for j in range(ny + 1):
        for i in range(nx + 1):
            x, y = -68 + 136 * i / nx + rnd.uniform(-.25, .25), -58 + 116 * j / ny + rnd.uniform(-.25, .25); d, w = near(x, y); wob = 1.6 * math.sin(x * .31 + 1) + 1.4 * math.sin(y * .37 + x * .13); e = 11.5 + wob - d; p = path(x, y)
            z = max(-3, min(1.6, e * .55)) + (max(0, min(1, (p - 2.6) / 4)) * max(0, min(1, e / 4)) * (1.2 + 1.3 * math.sin(x * .7) * math.cos(y * .6) + rnd.uniform(0, .5)))
            v.append((x, y, z)); hs[(i, j)] = (z, w, p, e)
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i; z, w, p, e = hs[(i, j)]; f.append((a, a + 1, a + nx + 2, a + nx + 1)); mi.append(5 if z < .75 and w < 3 else 6 if p < .75 else w)
    me = bpy.data.meshes.new("isle"); me.from_pydata(v, [], f); o = bpy.data.objects.new("isle", me); bpy.context.collection.objects.link(o)
    for m in mats: me.materials.append(m)
    me.polygons.foreach_set("material_index", mi)
    sea = mat("sea", (16, 84, 150), .12, 0, .6); bpy.ops.mesh.primitive_grid_add(x_subdivisions=90, y_subdivisions=90, size=220, location=(0, 0, 0)); q = bpy.context.object; q.data.materials.append(sea)
    for t in q.data.vertices: t.co.z = .13 * math.sin(t.co.x * .8 + math.sin(t.co.y * .4)) + rnd.uniform(-.06, .06)
    tr, gr, sn, pn, cc, rk, lv, mo = mat("tr", (110, 72, 44), .8), mat("gr", (50, 140, 60), .7), mat("sn", (250, 253, 255), .5), mat("pn", (40, 112, 96), .7), mat("cc", (62, 140, 80), .6), mat("rk", (70, 54, 58), .85), mat("lv", (255, 92, 16), .5, emit=7), mat("mo", (140, 138, 156), .9)
    n = 0
    while n < 210:
        x, y = rnd.uniform(-62, 62), rnd.uniform(-50, 50); d, w = near(x, y); p = path(x, y)
        if p < 3.0 or d > 9.5 or min(math.hypot(x - a, y - b) for a, b in N) < 3.6: continue
        n += 1; h = 2.2; k = rnd.uniform(.8, 1.3)
        if w == 0: cyl(x, y, h, .25 * k, 2 * k, tr, "Z", 0, verts=6); ball(x, y, h + 1.8 * k, 1.25 * k, gr, seg=8)
        if w == 1: (cyl(x, y, h + .8, .35 * k, 2.6 * k, cc, "Z", .1, verts=8) if rnd.random() < .55 else cone(x, y, h, 1.8 * k, 2.6 * k, mats[1], None, 5))
        if w == 2: cone(x, y, h + .6, 1.1 * k, 2.0 * k, pn, None, 7); cone(x, y, h + 1.6 * k, .8 * k, 1.8 * k, sn, None, 7)
        if w == 3: cone(x, y, h, 1.3 * k, 2.8 * k, rk, None, 6, (rnd.uniform(-.2, .2), 0, rnd.random()), .15)
        if w == 4: cyl(x, y, h - .3, 1.3 * k, .7, mo, "Z", .2, verts=14); cyl(x, y, h + .1, .9 * k, .1, mat("ho", (92, 90, 108), .9), "Z", 0, verts=14)
    def big(x, y, r, h, m, cap, capr): X, Y = W(x, y); cone(X, Y, h / 2, r, h, m, None, 9, r2=r * capr); (cone(X, Y, h * .82, r * (.18 + capr) * 1.12, h * .4, cap, None, 9, r2=r * capr * 1.05) if cap is sn else cyl(X, Y, h + .05, r * capr * .86, .3, cap, "Z", 0, verts=9))
    big(960, 500, 5.6, 9, rk, lv, .34); big(765, 262, 4.0, 8, mat("bl", (120, 160, 200), .8), sn, .02); big(610, 330, 0.1, .1, mat("bm", (150, 180, 210), .8), sn, .02); big(300, 400, 3.0, 5, mat("gm", (90, 140, 90), .8), sn, .02)
    for k in range(9): X, Y = W(960 + rnd.uniform(-50, 50), 530 + rnd.uniform(-10, 40)); cyl(X, Y, 2.4, rnd.uniform(.4, .9), .2, lv, "Z", 0, verts=8)
    R.shoot("map.png")


for w, f in (("units", units), ("heroes", heroes), ("faces", faces), ("things", things), ("ranges", ranges), ("ui", ui), ("island", island)):
    if w in A: f()
