"""draw_living_art.py: the painting over the living room couch, "Banana Grove at Dusk".
Drawn with shapes, strokes and dots in code (no renders, no generated imagery), mid-century print style,
in the living room's colors: teal, terracotta, mustard, oatmeal. A few fruit flies on the horizon.
Run: python3 tools/draw_living_art.py SourceArt/LivingRoom/Textures      (needs Pillow and numpy)"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
os.makedirs(OUT, exist_ok=True)
W, H = 1400, 900
SS = 2                                    # draw at 2x, shrink at the end for smooth edges
rng = np.random.default_rng(23)

INK = (38, 26, 18)
CREAM = (238, 226, 200)
OAT = (214, 196, 160)
MUSTARD = (222, 160, 40)
TERRA = (190, 84, 46)
RUST = (150, 58, 32)
TEAL = (24, 92, 88)
TEAL_DARK = (14, 58, 56)
OLIVE = (98, 112, 52)
LEAF = (40, 104, 58)
LEAF_DARK = (22, 66, 40)
YELLOW = (240, 198, 60)


def S(v):
    return int(round(v * SS))


def wobbly(points, amp=2.0, seed=0):
    """a hand tremble along a polygon outline"""
    r = np.random.default_rng(seed)
    out = []
    for x, y in points:
        out.append((S(x + r.normal(0, amp * 0.4)), S(y + r.normal(0, amp * 0.4))))
    return out


img = Image.new("RGB", (S(W), S(H)), OAT)
d = ImageDraw.Draw(img)

# ---- sky: warm bands, lighter toward the sun ----
bands = [(0, (236, 204, 150)), (180, (240, 184, 110)), (330, (232, 150, 82)), (450, (214, 112, 66))]
for i, (y0, col) in enumerate(bands):
    y1 = bands[i + 1][0] if i + 1 < len(bands) else 560
    d.rectangle([0, S(y0), S(W), S(y1)], fill=col)

# ---- sun: a big disc with rings ----
cx, cy = 880, 470
for r, col in [(250, (242, 196, 120)), (200, (246, 210, 140)), (150, MUSTARD), (115, YELLOW)]:
    d.ellipse([S(cx - r), S(cy - r), S(cx + r), S(cy + r)], fill=col)

# ---- hills: three layers, back to front ----
def hill(base, amp, freq, phase, color, seed):
    pts = [(0, H)]
    for x in range(0, W + 20, 20):
        y = base - amp * (0.6 * math.sin(x * freq + phase) + 0.4 * math.sin(x * freq * 2.3 + phase * 1.7))
        pts.append((x, y))
    pts.append((W, H))
    d.polygon(wobbly(pts, 1.5, seed), fill=color)

hill(520, 40, 0.006, 0.4, (176, 120, 80), 1)
hill(575, 35, 0.008, 2.1, TERRA, 2)
hill(640, 30, 0.005, 4.0, RUST, 3)
d.rectangle([0, S(690), S(W), S(H)], fill=TEAL_DARK)
hill(700, 25, 0.009, 1.2, TEAL, 4)

# ---- banana plants: thick trunks, big ragged leaves, hanging bunches ----
def banana_plant(x, ground, height, lean, scale, seed):
    r = np.random.default_rng(seed)
    top = (x + lean, ground - height)
    # trunk: a tapered strip
    w0, w1 = 26 * scale, 14 * scale
    trunk = [(x - w0, ground), (x + w0, ground), (top[0] + w1, top[1]), (top[0] - w1, top[1])]
    d.polygon(wobbly(trunk, 1.0, seed), fill=OLIVE, outline=INK)
    # leaves: long arcs out of the top, each a fat curved blade with torn edges
    for k in range(7):
        a = math.radians(-160 + k * 25 + r.normal(0, 6))
        length = (170 + r.normal(0, 25)) * scale
        droop = 0.55 + r.uniform(0, 0.25)
        spine = []
        for t in np.linspace(0, 1, 14):
            px = top[0] + math.cos(a) * length * t
            py = top[1] + math.sin(a) * length * t + (length * droop) * t * t
            spine.append((px, py))
        left, right = [], []
        for i, (px, py) in enumerate(spine):
            t = i / (len(spine) - 1)
            width = 30 * scale * math.sin(math.pi * min(t * 1.1, 1.0)) ** 0.7
            if i + 1 < len(spine):
                dx, dy = spine[i + 1][0] - px, spine[i + 1][1] - py
            else:
                dx, dy = px - spine[i - 1][0], py - spine[i - 1][1]
            n = math.hypot(dx, dy) or 1
            nx, ny = -dy / n, dx / n
            tear = 0.6 + 0.4 * (r.random() > 0.3)
            left.append((px + nx * width * tear, py + ny * width * tear))
            right.append((px - nx * width, py - ny * width))
        col = LEAF if k % 2 else LEAF_DARK
        d.polygon(wobbly(left + right[::-1], 1.2, seed * 10 + k), fill=col, outline=INK)
        d.line([(S(px), S(py)) for px, py in spine], fill=INK, width=S(2))
    # a hanging bunch of bananas under the crown
    bx, by = top[0] + 10 * scale, top[1] + 40 * scale
    d.line([S(bx), S(top[1] + 10), S(bx), S(by + 60 * scale)], fill=INK, width=S(3))
    for row in range(3):
        for j in range(4):
            ex = bx - 26 * scale + j * 17 * scale + row * 4
            ey = by + row * 22 * scale
            d.ellipse([S(ex), S(ey), S(ex + 12 * scale), S(ey + 30 * scale)], fill=YELLOW, outline=INK)
    # purple heart flower at the end
    fy = by + 75 * scale
    d.polygon(wobbly([(bx - 9 * scale, fy), (bx + 9 * scale, fy), (bx, fy + 30 * scale)], 0.8, seed), fill=(110, 40, 60), outline=INK)

banana_plant(250, 760, 330, -20, 1.15, 11)
banana_plant(470, 720, 250, 15, 0.85, 12)
banana_plant(1180, 770, 360, 25, 1.2, 13)
banana_plant(1010, 715, 210, -10, 0.7, 14)

# ---- a few fruit flies against the sky (the theme): little bodies with two wings ----
for i, (fx, fy, s) in enumerate([(560, 210, 1.0), (610, 180, 0.8), (690, 230, 0.9), (1240, 160, 0.7), (360, 260, 0.6)]):
    d.ellipse([S(fx - 7 * s), S(fy - 4 * s), S(fx + 7 * s), S(fy + 4 * s)], fill=INK)
    d.ellipse([S(fx - 12 * s), S(fy - 12 * s), S(fx - 1 * s), S(fy - 2 * s)], fill=CREAM, outline=INK)
    d.ellipse([S(fx + 1 * s), S(fy - 12 * s), S(fx + 12 * s), S(fy - 2 * s)], fill=CREAM, outline=INK)
    d.ellipse([S(fx + 5 * s), S(fy - 3 * s), S(fx + 9 * s), S(fy + 1 * s)], fill=(200, 30, 30))

# ---- ground stipple, and paper grain over everything ----
for _ in range(2500):
    x, y = rng.uniform(0, W), rng.uniform(700, H)
    r = rng.uniform(0.8, 2.2)
    d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], fill=(10, 44, 42))
img = img.resize((W, H), Image.LANCZOS)
arr = np.asarray(img).astype(np.float32)
grain = rng.normal(0, 6, (H, W, 1))
blotch = np.asarray(Image.fromarray((rng.random((H // 20, W // 20)) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
                    .filter(ImageFilter.GaussianBlur(8))).astype(np.float32)[..., None]
arr = arr + grain + (blotch - 128) * 0.06
# a thin cream border, like a screen print's margin
arr[:24], arr[-24:], arr[:, :24], arr[:, -24:] = CREAM, CREAM, CREAM, CREAM
out = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8))
path = os.path.join(OUT, "T_ArtBananaSunset.png")
out.save(path)
print("saved", path, out.size)
