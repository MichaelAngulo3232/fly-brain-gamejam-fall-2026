"""draw_kitchen_art.py: hand-drawn style art for the kitchen walls: everything is drawn with shapes, strokes and dots.
No renders, no generated imagery. Run: python3 tools/draw_kitchen_art.py Content/Brains/boss.bin SourceArt/Kitchen/Textures
(needs Pillow, numpy, scipy and the Anton, Cardo, Lora and Montserrat fonts; set G to your font folder)"""
import math
import struct
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

BRAIN, OUT = sys.argv[1], sys.argv[2]
G = "/usr/share/fonts/truetype/google-fonts/"
ANTON = G + "ofl/anton/Anton-Regular.ttf"
CARDO = G + "ofl/cardo/Cardo-Regular.ttf"
LORA_I = G + "Lora-Italic-Variable.ttf"
MONT = G + "ofl/montserrat/Montserrat[wght].ttf"
SS = 2                                  # draw at 2x, shrink at the end for smooth edges
rng = np.random.default_rng(11)


def F(path, size, weight=None):
    f = ImageFont.truetype(path, int(size * SS))
    if weight is not None:
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
    return f


def S(v):
    return v * SS


def curve(ctrl, n=200, closed=True):
    """smooth Catmull-Rom curve through control points (in final-pixel units)"""
    P = np.array(ctrl, dtype=float)
    if closed:
        P = np.vstack([P[-1], P, P[0], P[1]])
    else:
        P = np.vstack([P[0], P, P[-1]])
    out = []
    segs = len(P) - 3
    for i in range(segs):
        p0, p1, p2, p3 = P[i], P[i + 1], P[i + 2], P[i + 3]
        for t in np.linspace(0, 1, max(2, n // segs), endpoint=False):
            t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2
                              + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    if not closed:
        out.append(P[-2])
    return np.array(out)


def wobble(pts, amp=1.5, seed=0):
    """tiny hand tremble along a line"""
    r = np.random.default_rng(abs(int(seed)))
    n = len(pts)
    k = np.cumsum(r.normal(0, 1, (n, 2)), axis=0)
    k -= np.linspace(k[0], k[-1], n)
    k = k / (np.abs(k).max() + 1e-9) * amp
    return pts + k


def shape(d, ctrl, fill, outline=(40, 26, 14), width=5, seed=0, closed=True, amp=1.6):
    pts = wobble(curve(ctrl, closed=closed), amp, seed) * SS
    poly = [tuple(p) for p in pts]
    if fill is not None and closed:
        d.polygon(poly, fill=fill)
    if outline is not None:
        d.line(poly + ([poly[0]] if closed else []), fill=outline, width=int(width * SS), joint="curve")
    return pts / SS


def stroke(d, pts, color, width, seed=0, amp=1.0):
    p = wobble(curve(pts, closed=False, n=60), amp, seed) * SS
    d.line([tuple(x) for x in p], fill=color, width=int(width * SS), joint="curve")


def paper(w, h, base, grain=7, blotch=10, seed=0):
    r = np.random.default_rng(seed)
    a = np.ones((h * SS, w * SS, 3)) * np.array(base, dtype=float)
    low = r.normal(0, 1, (h // 40 + 2, w // 40 + 2))
    low = np.array(Image.fromarray(low.astype(np.float32)).resize((w * SS, h * SS), Image.BICUBIC))
    a += low[..., None] * blotch
    a += r.normal(0, grain, (h * SS, w * SS, 1))
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def brush_background(w, h, palette, n=1800, seed=0):
    """painterly background: lots of short overlapping brush strokes"""
    r = np.random.default_rng(seed)
    im = Image.new("RGB", (w * SS, h * SS), palette[0])
    d = ImageDraw.Draw(im, "RGBA")
    for _ in range(n):
        x, y = r.uniform(-50, w + 50), r.uniform(-50, h + 50)
        ang = r.normal(0.6, 0.35)
        ln = r.uniform(40, 140)
        c = palette[r.integers(len(palette))]
        col = tuple(int(np.clip(v + r.normal(0, 6), 0, 255)) for v in c) + (int(r.uniform(70, 150)),)
        pts = [(x, y), (x + math.cos(ang) * ln * 0.5, y + math.sin(ang) * ln * 0.5 + r.normal(0, 4)),
               (x + math.cos(ang) * ln, y + math.sin(ang) * ln)]
        stroke(d, pts, col, r.uniform(10, 26), seed=int(r.integers(1 << 30)), amp=2)
    return im


def vignette(im, strength=0.5):
    w, h = im.size
    y, x = np.mgrid[0:h, 0:w]
    rr = np.sqrt(((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2) / math.sqrt(2)
    a = np.asarray(im).astype(float) * (1 - strength * np.clip(rr, 0, 1) ** 2.2)[..., None]
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def finish(im, w, h, name, canvas=0.0):
    im = im.resize((w, h), Image.LANCZOS)
    if canvas:
        tex = np.random.default_rng(3).normal(0, 1, (h, w))
        weave = (np.sin(np.arange(w)[None, :] * 1.9) + np.sin(np.arange(h)[:, None] * 1.9)) * 0.5
        a = np.asarray(im).astype(float) + (tex * 3 + weave * canvas)[..., None]
        im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    im.save(f"{OUT}/{name}.png")


def banana(d, cx, top, bottom, width, bend, seed, stem_up=True, freckles=0):
    """an upright banana: crescent body, shading strip, highlight, brown ends, outline"""
    h = bottom - top
    left, right = [], []
    for i in range(9):
        t = i / 8
        y = top + h * t
        bow = bend * math.sin(math.pi * t)                 # whole banana curves to one side
        half = width / 2 * (math.sin(math.pi * (0.04 + 0.92 * t)) ** 0.85)
        left.append((cx + bow - half, y))
        right.append((cx + bow + half * 0.9, y))
    body = [left[0]] + left[1:] + right[::-1][:-1] + [right[0]]
    shape(d, body, (247, 205, 58), width=4.5, seed=seed)
    shade = [(x + (r[0] - x) * 0.55, y) for (x, y), r in zip(left[1:-1], right[1:-1])]
    shape(d, shade + [(r[0] - 6, r[1]) for r in right[1:-1][::-1]], (222, 168, 34), outline=None, seed=seed + 1)
    stroke(d, [(x + 9, y) for x, y in left[2:-2]], (255, 236, 150), 5, seed=seed + 2)
    stroke(d, [(x + (r[0] - x) * 0.62, y) for (x, y), r in zip(left[2:-2], right[2:-2])], (196, 140, 30), 3,
           seed=seed + 4)                                                              # the ridge
    for k in range(freckles):
        t = 0.2 + 0.6 * ((k * 0.618) % 1)
        i = int(t * 8)
        lx, ly = left[i]
        rx, _ = right[i]
        fx = lx + (rx - lx) * (0.25 + 0.5 * ((k * 0.37) % 1))
        d.ellipse([S(fx - 3.5), S(ly + (k % 5) * 6 - 3.5), S(fx + 3.5), S(ly + (k % 5) * 6 + 3.5)], fill=(110, 70, 26))
    # brown blossom end and stem
    tip_y = bottom if stem_up else top
    stem_y = top if stem_up else bottom
    tx = left[-1][0] if stem_up else left[0][0]
    sx = left[0][0] if stem_up else left[-1][0]
    d.ellipse([S(tx - 5), S(tip_y - 7), S(tx + 9), S(tip_y + 5)], fill=(60, 38, 16))
    sdir = -1 if stem_up else 1
    shape(d, [(sx - 6, stem_y), (sx + 8, stem_y), (sx + 6, stem_y + sdir * 26), (sx - 4, stem_y + sdir * 26)],
          (128, 122, 52), width=3.5, seed=seed + 3)


# =============================== 1. Brainana portrait (painting) ===============================
W, H = 1100, 1400
im = brush_background(W, H, [(22, 58, 54), (30, 72, 66), (16, 44, 42), (40, 86, 76), (14, 36, 34)], seed=1)
d = ImageDraw.Draw(im, "RGBA")
d.ellipse([S(330), S(1180), S(790), S(1240)], fill=(8, 22, 20, 120))              # shadow
banana(d, 520, 560, 1205, 300, 70, seed=10, stem_up=False)
# peel flaps hanging down from the top, cream inside showing
for k, (dx, droop, flip) in enumerate([(-175, 330, -1), (170, 360, 1), (0, 250, 1)]):
    base_x = 560 + dx * 0.35
    tipx, tipy = 560 + dx * 1.6 + flip * 20, 560 + droop
    outer = [(base_x - 34, 580), (base_x + dx * 0.9 - 20, 520), (tipx - 10, tipy - 120), (tipx, tipy),
             (tipx + 18 * flip, tipy - 40), (base_x + dx * 0.9 + 30, 560), (base_x + 34, 600)]
    shape(d, outer, (247, 205, 58), width=4.5, seed=20 + k)
    inner = [(base_x - 14, 592), (base_x + dx * 0.85, 545), (tipx + 2, tipy - 60), (base_x + 16, 600)]
    shape(d, inner, (250, 236, 196), outline=None, seed=30 + k)
# the brain sitting in the open peel: two round halves, long wiggly folds
def brain_half(im, cx, cy, rx, ry, side, seed):
    ctrl = [(cx - side * rx * 0.15, cy - ry * 0.98), (cx + side * rx * 0.6, cy - ry * 0.9),
            (cx + side * rx * 1.0, cy - ry * 0.3), (cx + side * rx * 0.95, cy + ry * 0.45),
            (cx + side * rx * 0.5, cy + ry * 0.95), (cx - side * rx * 0.15, cy + ry * 0.85)]
    d = ImageDraw.Draw(im, "RGBA")
    pts = shape(d, ctrl, (238, 156, 168), outline=None, seed=seed)
    layer = Image.new("RGBA", im.size, (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    r = np.random.default_rng(seed)
    for k in range(9):                                        # folds: long meanders across the half
        y0 = cy - ry + (k + 0.5) * 2 * ry / 9
        ph, fr, amp = r.uniform(0, 6.28), r.uniform(0.045, 0.07), r.uniform(9, 15)
        line = [(xx, y0 + amp * math.sin(fr * xx + ph) + 6 * math.sin(0.13 * xx + k))
                for xx in np.linspace(cx - side * rx * 0.2, cx + side * rx * 1.1, 40)]
        stroke(ld, line, (150, 62, 80, 255), 5, seed=seed + k, amp=1.5)
    for k in range(4):                                        # a few folds running up and down
        x0 = cx + side * rx * (0.15 + 0.22 * k)
        line = [(x0 + 10 * math.sin(0.06 * yy + k * 2), yy) for yy in np.linspace(cy - ry, cy + ry, 30)]
        stroke(ld, line, (150, 62, 80, 200), 4, seed=seed + 20 + k, amp=1.5)
    mask = Image.new("L", im.size, 0)
    ImageDraw.Draw(mask).polygon([(p[0] * SS, p[1] * SS) for p in pts], fill=255)
    mask = mask.filter(ImageFilter.MinFilter(9))
    im.paste(layer, (0, 0), ImageChops.multiply(layer.split()[3], mask))
    sh = [(cx + side * rx * 0.1, cy + ry * 0.55), (cx + side * rx * 0.75, cy + ry * 0.45),
          (cx + side * rx * 0.5, cy + ry * 0.92), (cx - side * rx * 0.1, cy + ry * 0.82)]
    shape(d, sh, (176, 84, 100, 110), outline=None, seed=seed + 40)
    shape(d, ctrl, None, outline=(92, 34, 44), width=5.5, seed=seed)
    shape(d, [(cx + side * rx * 0.1, cy - ry * 0.75), (cx + side * rx * 0.5, cy - ry * 0.72),
              (cx + side * rx * 0.35, cy - ry * 0.55)], (255, 222, 226, 150), outline=None, seed=seed + 50)


brain_half(im, 556, 440, 135, 125, -1, 41)
brain_half(im, 564, 440, 135, 125, 1, 42)
d = ImageDraw.Draw(im, "RGBA")
# brass name plate
d.rounded_rectangle([S(380), S(1285), S(720), S(1350)], radius=S(10), fill=(170, 128, 52), outline=(92, 64, 22), width=S(4))
d.text((S(550), S(1318)), "BRAINANA", font=F(CARDO, 40), fill=(52, 34, 10), anchor="mm")
im = vignette(im, 0.45)
finish(im, W, H, "T_PortraitBrainana", canvas=2.0)

# =============================== 2. The Bananas, 1957 (old oval family portrait) ===============================
W, H = 1100, 1400
im = paper(W, H, (88, 58, 36), grain=5, blotch=8, seed=2)
d = ImageDraw.Draw(im, "RGBA")
d.ellipse([S(95), S(90), S(1005), S(1250)], fill=(236, 222, 190), outline=(150, 112, 62), width=S(10))
d.ellipse([S(125), S(120), S(975), S(1220)], outline=(196, 166, 110), width=S(3))
# backdrop: soft painted wall and floor inside the oval
d.ellipse([S(140), S(140), S(960), S(1200)], fill=(206, 186, 150))
d.chord([S(140), S(140), S(960), S(1200)], start=20, end=160, fill=(170, 140, 100))
fam = [(365, 290, 925, 170, 75, 101, 16), (735, 320, 935, 160, -75, 102, 0),          # dad (freckles), mom
       (465, 610, 980, 115, 45, 103, 0), (645, 650, 990, 100, -42, 104, 0)]           # kids
for cx, top, bottom, width, bend, seed, freck in fam:
    d.ellipse([S(cx - width * 0.55), S(bottom - 14), S(cx + width * 0.75), S(bottom + 16)], fill=(90, 66, 40, 90))
    banana(d, cx, top, bottom, width, bend, seed, stem_up=True, freckles=freck)
d.text((S(550), S(1300)), "The Bananas, 1957", font=F(LORA_I, 50, 500), fill=(236, 222, 190), anchor="mm")
# age it: warm sepia wash
a = np.asarray(im).astype(float)
gray = a.mean(axis=2, keepdims=True)
a = a * 0.55 + gray * 0.45 * np.array([1.08, 0.97, 0.80])
im = vignette(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), 0.35)
finish(im, W, H, "T_PortraitBananaFamily", canvas=1.0)

# =============================== 3. fruit fly brain: stipple science chart ===============================
b = open(BRAIN, "rb").read()
_, n, e = struct.unpack_from("<III", b, 4)
pos = np.frombuffer(b, "<f4", 3 * n, 16 + 8 * n).reshape(n, 3).astype(float)
W, H = 1400, 2000
im = paper(W, H, (238, 228, 204), grain=6, blotch=7, seed=3)
d = ImageDraw.Draw(im, "RGBA")
d.rectangle([S(50), S(50), S(W - 50), S(H - 50)], outline=(46, 36, 26), width=S(4))
d.rectangle([S(66), S(66), S(W - 66), S(H - 66)], outline=(46, 36, 26), width=3)
d.text((S(W / 2), S(200)), "FRUIT FLY BRAIN", font=F(ANTON, 160), fill=(36, 28, 22), anchor="mm")
d.text((S(W / 2), S(330)), "Fig. 1 — every dot is one neuron", font=F(LORA_I, 46, 500), fill=(70, 56, 42), anchor="mm")
x, y, z = pos[:, 0], pos[:, 1], pos[:, 2]
box = (120, 520, W - 120, 1500)
s = min((box[2] - box[0]) / np.ptp(x), (box[3] - box[1]) / np.ptp(y))
u = (box[0] + box[2]) / 2 + (x - (x.max() + x.min()) / 2) * s
v = (box[1] + box[3]) / 2 + (y - (y.max() + y.min()) / 2) * s
depth = (z - z.min()) / np.ptp(z)
order = rng.permutation(n)
for i in order:
    r = 0.9 + 1.3 * (1 - depth[i])                      # nearer neurons get fatter dots, like pen pressure
    jx, jy = rng.normal(0, 0.6, 2)
    ink = (int(30 + 60 * depth[i]), int(26 + 46 * depth[i]), int(22 + 30 * depth[i]), 150)
    d.ellipse([S(u[i] + jx - r), S(v[i] + jy - r), S(u[i] + jx + r), S(v[i] + jy + r)], fill=ink)
d.line([(S(W / 2 - 320), S(1640)), (S(W / 2 + 320), S(1640))], fill=(46, 36, 26), width=S(3))
d.text((S(W / 2), S(1700)), f"{n:,} neurons · {e:,} connections", font=F(MONT, 40, 500), fill=(46, 36, 26), anchor="mm")
d.text((S(W / 2), S(1800)), "BRAINANA LABS", font=F(ANTON, 84), fill=(150, 30, 26), anchor="mm")
d.text((S(W / 2), S(1905)), "Neuron positions: FlyWire, FAFB v783 (CC BY-NC 4.0)", font=F(MONT, 24, 400),
       fill=(96, 82, 64), anchor="mm")
finish(im, W, H, "T_PosterFlyBrain")

# =============================== 4. KNOW YOUR ENEMY: retro poster with a drawn fruit fly ===============================
W, H = 1400, 2000
im = paper(W, H, (232, 214, 176), grain=6, blotch=9, seed=4)
d = ImageDraw.Draw(im, "RGBA")
RED, INK = (196, 40, 30), (34, 24, 20)
for k in range(14):                                      # sunburst behind the fly
    a0 = k * 2 * math.pi / 14
    pts = [(700, 1060), (700 + 1200 * math.cos(a0), 1060 + 1200 * math.sin(a0)),
           (700 + 1200 * math.cos(a0 + 0.22), 1060 + 1200 * math.sin(a0 + 0.22))]
    d.polygon([(S(px), S(py)) for px, py in pts], fill=(214, 186, 138))
d.ellipse([S(270), S(630), S(1130), S(1490)], fill=(232, 214, 176), outline=RED, width=S(14))
d.ellipse([S(300), S(660), S(1100), S(1460)], outline=RED, width=S(4))
d.line([(S(700), S(600)), (S(700), S(1520))], fill=RED, width=S(5))
d.line([(S(240), S(1060)), (S(1160), S(1060))], fill=RED, width=S(5))
cx = 700
# legs (three per side), thin bent lines
for side in (-1, 1):
    for k, (ya, yb, yc) in enumerate([(950, 880, 830), (985, 990, 1010), (1015, 1120, 1190)]):
        stroke(d, [(cx + side * 55, ya), (cx + side * (150 + 25 * k), yb), (cx + side * (215 + 15 * k), yc)], INK, 7,
               seed=200 + k + side * 10)
# wings: clear with a few veins, spread a little
for side in (-1, 1):
    wing = [(cx + side * 40, 960), (cx + side * 170, 990), (cx + side * 260, 1110), (cx + side * 270, 1260),
            (cx + side * 200, 1330), (cx + side * 120, 1270), (cx + side * 60, 1080)]
    shape(d, wing, (214, 222, 220, 170), outline=INK, width=5, seed=300 + side)
    for k in range(3):
        stroke(d, [(cx + side * 60, 990), (cx + side * (130 + 40 * k), 1120 + 30 * k),
                   (cx + side * (190 + 25 * k), 1260 - 10 * k)], (70, 60, 52), 3, seed=310 + k + side)
# abdomen with dark bands
abd = [(cx - 70, 1060), (cx - 95, 1140), (cx - 80, 1230), (cx - 35, 1290), (cx, 1300), (cx + 35, 1290),
       (cx + 80, 1230), (cx + 95, 1140), (cx + 70, 1060)]
shape(d, abd, (198, 150, 82), width=6, seed=400)
for k, yb in enumerate((1110, 1160, 1210, 1255)):
    w_ = 88 - k * 14
    shape(d, [(cx - w_, yb), (cx, yb - 10), (cx + w_, yb), (cx + w_ - 6, yb + 22), (cx, yb + 14), (cx - w_ + 6, yb + 22)],
          (62, 38, 20), outline=None, seed=410 + k)
# thorax with bristles
thx = [(cx - 85, 960), (cx - 70, 900), (cx, 875), (cx + 70, 900), (cx + 85, 960), (cx + 60, 1060), (cx, 1075),
       (cx - 60, 1060)]
shape(d, thx, (176, 122, 62), width=6, seed=500)
for k in range(10):
    bx = cx + (k - 4.5) * 14
    stroke(d, [(bx, 930 + (k % 3) * 25), (bx + (k - 4.5) * 3, 905 + (k % 3) * 25)], INK, 3, seed=510 + k)
# head with big red eyes and little antennae
head = [(cx - 70, 860), (cx - 55, 805), (cx, 790), (cx + 55, 805), (cx + 70, 860), (cx, 885)]
shape(d, head, (168, 116, 60), width=6, seed=600)
for side in (-1, 1):
    eye = [(cx + side * 30, 800), (cx + side * 80, 790), (cx + side * 105, 830), (cx + side * 90, 875),
           (cx + side * 40, 870)]
    shape(d, eye, RED, width=6, seed=610 + side)
    for k in range(6):                                    # facets
        ex, ey = cx + side * (55 + (k % 3) * 14), 815 + (k // 3) * 26
        d.ellipse([S(ex - 4), S(ey - 4), S(ex + 4), S(ey + 4)], fill=(150, 20, 16))
    stroke(d, [(cx + side * 12, 795), (cx + side * 22, 765), (cx + side * 45, 745)], INK, 4, seed=620 + side)
d.text((S(W / 2), S(250)), "KNOW YOUR", font=F(ANTON, 200), fill=RED, anchor="mm")
d.text((S(W / 2), S(470)), "ENEMY", font=F(ANTON, 260), fill=INK, anchor="mm")
d.rectangle([S(150), S(1600), S(W - 150), S(1760)], fill=INK)
d.text((S(W / 2), S(1680)), "DROSOPHILA MELANOGASTER", font=F(ANTON, 80), fill=(232, 214, 176), anchor="mm")
d.text((S(W / 2), S(1840)), f"{n:,} neurons in its brain. It wants your banana.", font=F(MONT, 40, 600),
       fill=INK, anchor="mm")
d.text((S(W / 2), S(1930)), "BRAINANA LABS · Neuron count: FlyWire, FAFB v783 (CC BY-NC 4.0)", font=F(MONT, 24, 400),
       fill=(96, 70, 50), anchor="mm")
finish(im, W, H, "T_PosterKnowYourEnemy")
print("DRAWN")
