# make_banana_icon.py: turns the render from render_icon_banana.py into the HUD's banana life icon (T_BananaLife):
# warms Will's olive-yellow toward ripe banana yellow (like a color adjustment in Photoshop), gives it a dark outline
# like the HUD lettering, crops it tight,
# and prints where the stem is (0-1 across and down), which the HUD fans the bunch around.
#   python3 tools/make_banana_icon.py <render.png> <out.png>
import sys
import numpy as np
from PIL import Image

source, out = sys.argv[1], sys.argv[2]
pixels = np.asarray(Image.open(source).convert('RGBA')).astype(np.float32)
color, alpha = pixels[..., :3], pixels[..., 3:]
color = np.clip(color * np.array([1.48, 1.3, 0.78]), 0, 255)   # warmer, riper yellow; brown speckles stay brown
pixels = np.concatenate([color, alpha], axis=-1).astype(np.uint8)

# a dark outline around it, like the HUD's lettering (#1C120C), so it reads on a yellow banana too
from PIL import ImageFilter
OUTLINE_PX = 7
alpha = Image.fromarray(pixels[..., 3])
grown = alpha.filter(ImageFilter.MaxFilter(OUTLINE_PX * 2 + 1)).filter(ImageFilter.GaussianBlur(0.8))
outline = Image.new('RGBA', alpha.size, (0x1C, 0x12, 0x0C, 0))
outline.putalpha(grown)
outline.alpha_composite(Image.fromarray(pixels, 'RGBA'))
pixels = np.asarray(outline)

# tight crop with a small margin, then 256 tall
ys, xs = np.where(pixels[..., 3] > 8)
margin = 6
left, right = max(xs.min() - margin, 0), min(xs.max() + margin, pixels.shape[1] - 1)
top, bottom = max(ys.min() - margin, 0), min(ys.max() + margin, pixels.shape[0] - 1)
icon = Image.fromarray(pixels[top:bottom + 1, left:right + 1], 'RGBA')
height = 256
icon = icon.resize((round(icon.width * height / icon.height), height), Image.LANCZOS)
icon.save(out)

# the stem: the middle of the top few rows of the banana
a = np.asarray(icon)[..., 3]
rows = np.where(a.max(axis=1) > 8)[0]
stem_rows = a[rows[0]:rows[0] + 6]
stem_x = np.where(stem_rows.max(axis=0) > 8)[0].mean()
print(f'{out}: {icon.width} x {icon.height}, stem at {stem_x / icon.width:.3f} across, {(rows[0] + 3) / icon.height:.3f} down')
