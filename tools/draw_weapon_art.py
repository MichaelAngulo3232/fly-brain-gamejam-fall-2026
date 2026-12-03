"""draw_weapon_art.py: hand-drawn decals for the fly swatter and salt gun. everything is drawn with
shapes, strokes and dots (wobbly lines on purpose). no renders, no generated imagery.
Run: python3 tools/draw_weapon_art.py SourceArt/Weapons/Textures
(needs Pillow and numpy, and the Anton + Montserrat fonts; set G to your font folder)"""
import math
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = sys.argv[1]
G = "/usr/share/fonts/truetype/google-fonts/"
ANTON = G + "ofl/anton/Anton-Regular.ttf"
MONT = G + "ofl/montserrat/Montserrat[wght].ttf"
SS = 2                                    # draw at 2x, shrink at the end for smooth edges
INK, RED, CREAM = (34, 24, 20), (188, 40, 30), (232, 214, 176)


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
    """smooth Catmull-Rom curve through control points"""
    P = np.array(ctrl, dtype=float)
    P = np.vstack([P[-1], P, P[0], P[1]]) if closed else np.vstack([P[0], P, P[-1]])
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
    k = np.cumsum(r.normal(0, 1, (len(pts), 2)), axis=0)
    k -= np.linspace(k[0], k[-1], len(pts))
    return pts + k / (np.abs(k).max() + 1e-9) * amp


def shape(d, ctrl, fill, outline=INK, width=5, seed=0, closed=True, amp=1.6):
    pts = wobble(curve(ctrl, closed=closed), amp, seed) * SS
    poly = [tuple(p) for p in pts]
    if fill is not None and closed:
        d.polygon(poly, fill=fill)
    if outline is not None:
        d.line(poly + ([poly[0]] if closed else []), fill=outline, width=int(width * SS), joint="curve")


def stroke(d, pts, color, width, seed=0, amp=1.0):
    p = wobble(curve(pts, closed=False, n=60), amp, seed) * SS
    d.line([tuple(x) for x in p], fill=color, width=int(width * SS), joint="curve")


def oval(cx, cy, rx, ry, n=10, rot=0.0):
    c, s = math.cos(rot), math.sin(rot)
    return [(cx + rx * math.cos(2 * math.pi * k / n) * c - ry * math.sin(2 * math.pi * k / n) * s,
             cy + rx * math.cos(2 * math.pi * k / n) * s + ry * math.sin(2 * math.pi * k / n) * c) for k in range(n)]


def painted_metal(w, h, base, seed=0, grain=5, blotch=8):
    """flat paint with a little grain and blotchiness, like a brushed-on coat"""
    r = np.random.default_rng(seed)
    a = np.ones((h * SS, w * SS, 3)) * np.array(base, dtype=float)
    low = r.normal(0, 1, (h // 30 + 2, w // 30 + 2))
    low = np.array(Image.fromarray(low.astype(np.float32)).resize((w * SS, h * SS), Image.BICUBIC))
    a += low[..., None] * blotch
    a += r.normal(0, grain, (h * SS, w * SS, 1))
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def chip_edges(im, color, seed=0, count=60):
    """paint chipped off along the border, showing bare steel"""
    r = np.random.default_rng(seed)
    w, h = im.size
    d = ImageDraw.Draw(im, "RGBA")
    for _ in range(count):
        side = r.integers(4)
        t = r.uniform(0, 1)
        x, y = [(t * w, 0), (w, t * h), (t * w, h), (0, t * h)][side]
        rx, ry = r.uniform(4, 16) * SS, r.uniform(3, 9) * SS
        pts = [(x + rx * math.cos(a) * r.uniform(0.6, 1.2), y + ry * math.sin(a) * r.uniform(0.6, 1.2))
               for a in np.linspace(0, 2 * math.pi, 9)]
        d.polygon(pts, fill=color + (230,))


def fly_icon(d, cx, cy, s, body, seed, eyes=RED, wings=True):
    """a fruit fly seen from above, nose up. s = body length in pixels"""
    k = s / 100.0
    for side in (-1, 1):                                   # legs
        for j, (p0, p1, p2) in enumerate([((8, -8), (24, -20), (24, -36)), ((10, 0), (30, -2), (38, 8)),
                                          ((9, 8), (27, 24), (30, 44))]):
            d.line([(S(cx + side * p[0] * k), S(cy + p[1] * k)) for p in (p0, p1, p2)], fill=body,
                   width=int(S(max(1.5, 4.0 * k))), joint="curve")
    if wings:
        for side in (-1, 1):
            shape(d, oval(cx + side * 20 * k, cy + 22 * k, 13 * k, 30 * k, rot=side * 0.45),
                  (200, 206, 204, 150), outline=body, width=max(1.2, 2.2 * k), seed=seed + 20 + side)
    shape(d, oval(cx, cy + 26 * k, 15 * k, 25 * k), body, outline=None, seed=seed + 30)          # abdomen
    shape(d, oval(cx, cy - 2 * k, 14 * k, 15 * k), body, outline=None, seed=seed + 31)           # thorax
    shape(d, oval(cx, cy - 24 * k, 12 * k, 9 * k), body, outline=None, seed=seed + 32)           # head
    for side in (-1, 1):
        shape(d, oval(cx + side * 9 * k, cy - 27 * k, 6 * k, 7 * k), eyes, outline=None, seed=seed + 40 + side)


def finish(im, w, h, name):
    im.resize((w, h), Image.LANCZOS).save(f"{OUT}/{name}.png")


def stencil_text(im, xy, text, font, color, bridges, seed):
    """stencil lettering: spray-painted through a cut stencil, so letters have small gaps (bridges)
    and a soft overspray halo"""
    w, h = im.size
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    md.text(xy, text, font=font, fill=255, anchor="mm")
    box = mask.getbbox()
    md2 = ImageDraw.Draw(mask)
    for fx in bridges:                                      # vertical gaps where the stencil holds together
        x = box[0] + fx * (box[2] - box[0])
        md2.rectangle([x - 4 * SS, box[1] - 5, x + 4 * SS, box[3] + 5], fill=0)
    md2.rectangle([box[0] - 5, (box[1] + box[3]) / 2 - 3 * SS, box[2] + 5, (box[1] + box[3]) / 2 + 3 * SS], fill=0)
    r = np.random.default_rng(seed)
    halo = np.asarray(mask.filter(ImageFilter.GaussianBlur(5 * SS))).astype(float) / 255.0
    halo *= r.uniform(0.0, 1.0, halo.shape) < 0.35                     # speckled overspray
    core = np.asarray(mask).astype(float) / 255.0
    core *= 1.0 - 0.25 * (r.uniform(0, 1, core.shape) < 0.08)         # a few thin spots in the paint
    alpha = np.clip(core + halo * 0.45, 0, 1)
    base = np.asarray(im).astype(float)
    out = base * (1 - alpha[..., None]) + np.array(color, dtype=float) * alpha[..., None]
    im.paste(Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)))


# =============================== 1. swatter badge: "NO FLY ZONE" ===============================
W = 512
im = painted_metal(W, W, CREAM, seed=1, grain=4, blotch=6)
d = ImageDraw.Draw(im, "RGBA")
c = W / 2
d.ellipse([S(6), S(6), S(W - 6), S(W - 6)], fill=INK)                      # dark outer band for the lettering
d.ellipse([S(92), S(92), S(W - 92), S(W - 92)], fill=CREAM)
fly_icon(d, c, c + 8, 190, INK, seed=50, eyes=(150, 30, 24))
d.ellipse([S(104), S(104), S(W - 104), S(W - 104)], outline=RED, width=S(26))   # the "no" sign
a = math.radians(45)
x0, y0 = c - 150 * math.cos(a), c - 150 * math.sin(a)
x1, y1 = c + 150 * math.cos(a), c + 150 * math.sin(a)
d.line([(S(x0), S(y0)), (S(x1), S(y1))], fill=RED, width=S(26))
font = F(ANTON, 52)
# ring lettering: "NO FLY" over the top, "ZONE" under the bottom, both reading left to right
for word, center, top in (("NO FLY", 0.0, True), ("ZONE", 180.0, False)):
    step = 14.0
    span = step * (len(word) - 1)
    for i, ch in enumerate(word):
        deg = center - span / 2 + i * step if top else center + span / 2 - i * step   # clockwise from 12 o'clock
        ang = math.radians(deg - 90)
        px, py = c + 207 * math.cos(ang), c + 207 * math.sin(ang)
        tile = Image.new("RGBA", (S(90), S(90)), (0, 0, 0, 0))
        ImageDraw.Draw(tile).text((S(45), S(45)), ch, font=font, fill=CREAM, anchor="mm")
        tile = tile.rotate(-deg if top else -(deg - 180), resample=Image.BICUBIC)
        im.paste(tile, (int(S(px) - S(45)), int(S(py) - S(45))), tile)
for deg in (90, 270):                                                      # little stars between the words
    ang = math.radians(deg - 90)
    px, py = c + 207 * math.cos(ang), c + 207 * math.sin(ang)
    d.regular_polygon((S(px), S(py), S(12)), 5, rotation=0, fill=RED)
finish(im, W, W, "T_SwatterBadge")

# =============================== 2. salt gun side plate: stencil SALT + kill marks ===============================
PW, PH = 1024, 360
im = painted_metal(PW, PH, (200, 186, 150), seed=2, grain=5, blotch=10)
chip_edges(im, (150, 150, 152), seed=3, count=70)
d = ImageDraw.Draw(im, "RGBA")
for k, (x, y) in enumerate([(26, 26), (PW - 26, 26), (26, PH - 26), (PW - 26, PH - 26)]):       # rivets
    d.ellipse([S(x - 11), S(y - 11), S(x + 11), S(y + 11)], fill=(120, 116, 108), outline=INK, width=S(2))
    d.ellipse([S(x - 5), S(y - 7), S(x + 2), S(y - 1)], fill=(220, 218, 210))
stencil_text(im, (S(290), S(170)), "SALT", F(ANTON, 230), RED, bridges=[0.13, 0.38, 0.62, 0.87], seed=4)
d = ImageDraw.Draw(im, "RGBA")
d.text((S(290), S(312)), "BRAINANA ARMS CO.", font=F(MONT, 30, 700), fill=INK, anchor="mm")
# kill marks: two rows of downed flies, painted on like fighter-plane kill markings
for i in range(10):
    row, col = divmod(i, 5)
    fx, fy = 620 + col * 78, 105 + row * 120
    fly_icon(d, fx, fy, 62, INK, seed=100 + i, eyes=(150, 30, 24))
d.line([(S(600), S(300)), (S(1000), S(300))], fill=INK, width=S(3))
d.text((S(800), S(325)), "CONFIRMED", font=F(MONT, 22, 700), fill=INK, anchor="mm")
finish(im, PW, PH, "T_SaltGunPlate")

# =============================== 3. salt gauge: like a fuel gauge, E to F ===============================
W = 512
im = painted_metal(W, W, (236, 230, 214), seed=5, grain=3, blotch=4)
d = ImageDraw.Draw(im, "RGBA")
c = W / 2
d.ellipse([S(4), S(4), S(W - 4), S(W - 4)], outline=INK, width=S(8))
lo, hi = math.radians(150), math.radians(390)           # the dial sweeps 240 degrees, E bottom-left to F bottom-right
d.arc([S(52), S(52), S(W - 52), S(W - 52)], start=150, end=190, fill=RED, width=S(30))       # low-salt warning zone
for k in range(21):
    t = lo + (hi - lo) * k / 20
    big = k % 5 == 0
    r0, r1 = (150 if big else 172), 200
    stroke(d, [(c + r0 * math.cos(t), c + r0 * math.sin(t)), (c + r1 * math.cos(t), c + r1 * math.sin(t))],
           INK, 7 if big else 4, seed=200 + k, amp=0.6)
d.text((S(c + 128 * math.cos(lo)), S(c + 128 * math.sin(lo) - 6)), "E", font=F(ANTON, 54), fill=RED, anchor="mm")
d.text((S(c + 128 * math.cos(hi)), S(c + 128 * math.sin(hi) - 6)), "F", font=F(ANTON, 54), fill=INK, anchor="mm")
d.text((S(c), S(c + 118)), "SALT", font=F(ANTON, 64), fill=INK, anchor="mm")
d.text((S(c), S(c + 168)), "PSI x 10", font=F(MONT, 22, 600), fill=(90, 80, 70), anchor="mm")
t = lo + (hi - lo) * 0.78                                # needle, mostly full
nx, ny = c + 175 * math.cos(t), c + 175 * math.sin(t)
bx, by = c - 30 * math.cos(t), c - 30 * math.sin(t)
px_, py_ = -math.sin(t) * 8, math.cos(t) * 8
d.polygon([(S(bx + px_), S(by + py_)), (S(nx), S(ny)), (S(bx - px_), S(by - py_))], fill=RED, outline=INK)
d.ellipse([S(c - 22), S(c - 22), S(c + 22), S(c + 22)], fill=INK)
d.ellipse([S(c - 8), S(c - 12), S(c + 2), S(c - 3)], fill=(150, 146, 140))
finish(im, W, W, "T_SaltGauge")
print("DRAWN")
