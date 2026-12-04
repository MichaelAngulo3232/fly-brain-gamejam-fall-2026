"""Makes T_FlyKill.png, the kill counter icon: the real fruit fly model (Drosophila melanogaster, top view,
rendered by tools/render_icon_fly.py) on a red splat, with a dark outline so it reads small.
Run: python3 tools/make_kill_icon.py fly_top.png SourceArt/UI/Textures/T_FlyKill.png
The model is a white-eyed mutant; render_icon_fly.py tints its eyes wild-type red, the fruit fly everyone knows."""
import math, random, sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter

src = sys.argv[1] if len(sys.argv) > 1 else "fly_top.png"
out_path = sys.argv[2] if len(sys.argv) > 2 else "T_FlyKill.png"

fly = Image.open(src).convert("RGBA")
fly = fly.crop(fly.getbbox()).rotate(180, expand=True)          # head up
W, H = fly.size

# fit it in a square with room for the splat, tilted a little like it got swatted
S = 1024
canvas = Image.new("RGBA", (S, S), (0, 0, 0, 0))
scale = (S * 0.74) / max(W, H)
fly = fly.resize((int(W * scale), int(H * scale)), Image.LANCZOS).rotate(-18, expand=True, resample=Image.BICUBIC)

# dark outline around the fly: grow its shape a little and fill it dark
alpha = fly.split()[3].point(lambda v: 255 if v > 60 else 0)
outline = alpha.filter(ImageFilter.MaxFilter(25))
dark = Image.new("RGBA", fly.size, (28, 18, 12, 255))
outlined = Image.new("RGBA", fly.size, (0, 0, 0, 0))
outlined.paste(dark, (0, 0), outline)
outlined = Image.alpha_composite(outlined, fly)

# the splat: dark juice red, lumpy, a few flung drops
splat = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(splat)
rnd = random.Random(7)
cx, cy = S // 2, S // 2 + 30
RED = (132, 22, 15, 255)
def blob(x, y, r): d.ellipse([x - r, y - r, x + r, y + r], fill=RED)
blob(cx, cy, 250)
for i in range(10):
    a = i / 10 * math.tau + rnd.uniform(-0.25, 0.25)
    rr = rnd.uniform(200, 260)
    blob(cx + math.cos(a) * rr, cy + math.sin(a) * rr, rnd.uniform(70, 105))
for i in range(5):
    a = rnd.uniform(0, math.tau)
    rr = rnd.uniform(390, 440)
    blob(cx + math.cos(a) * rr, cy + math.sin(a) * rr, rnd.uniform(28, 45))

canvas = Image.alpha_composite(canvas, splat)
canvas.alpha_composite(outlined, ((S - outlined.width) // 2, (S - outlined.height) // 2))
canvas.resize((128, 128), Image.LANCZOS).save(out_path)
print("wrote", out_path)
