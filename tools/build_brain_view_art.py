"""
build_brain_view_art.py - makes the HUD brain view pictures from our real boss brain.

Runs the boss brain (same sim as the game, brainsim.py) with smell and with a swatter
coming at it, records which neurons fire, and draws them where they really are in the
fly's head (front view). Same size and spot in every picture, so they stack in WBP_HUD.

Usage (repo root):  python3 tools/build_brain_view_art.py
Makes SourceArt/UI/BrainView/:
    T_BrainBase.png     dark panel + the whole brain as dim dots (always on)
    T_BrainSmell.png    glow: neurons that fire when it smells the banana
    T_BrainDanger.png   glow: neurons that fire when a swatter comes at it
    T_BrainMove.png     glow: the movement neurons that fire (chase + escape)
and Content/Brains/brain_view.bin: recordings of the boss brain for the HUD to play back
until the real brain runs in the game. Layout (little-endian):
    char[4]   magic "FLYV"
    uint32    version (1)
    uint32    W, H        size of the glow picture in dots (each dot = 2x2 pixels on T_BrainBase)
    uint32    N           number of neurons
    uint32    C           number of clips
    uint32[N] pixel       where each neuron is drawn: y * W + x  (0xFFFFFFFF = no position, skip it)
    then C clips, each:
        char[16]  name        "SNIFF", "CHASE" or "ESCAPE" (rest of the 16 bytes are zeros)
        uint32    length_ms   how long the clip is (it loops)
        uint32    S           number of spikes
        S x { uint32 time_ms, uint32 neuron }   sorted by time
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import brainsim as bs

OUT = ROOT / "SourceArt/UI/BrainView"
W, H, PAD, ZOOM = 320, 170, 10, 2          # dot grid, then each dot becomes 2x2 pixels -> 640 x 340
PANEL, EDGE, DOT = (0x24, 0x19, 0x12, 235), (0x1C, 0x12, 0x0C, 255), (0x5A, 0x48, 0x3A)
GLOW = (255, 222, 120)

def positions(path):
    import struct
    raw = open(path, "rb").read()
    _, n, _ = struct.unpack_from("<III", raw, 4)
    return np.frombuffer(raw, "<f4", n * 3, 16 + 8 * n).reshape(n, 3)

brain_file = ROOT / "Content/Brains/boss.bin"
brain = bs.load_brain(brain_file)
pos = positions(brain_file)
names = bs.load_names(ROOT / "Source/fruit_fly_game/FlyNeuronIDs.h")
movement = (brain["flags"] & 1).astype(bool)

def fired(inputs, ms):
    total, _ = bs.simulate(brain, inputs, ms, window_ms=100, seed=0)
    return total > 0

print("running the boss brain: smell...")
smell = fired([(bs.slots(brain, names, "SMELL_FRUIT_LEFT", "SMELL_FRUIT_RIGHT"), 50, s, s + 100)
               for s in range(0, 3000, 500)], 3000)
print("running the boss brain: swatter coming...")
danger = fired([(bs.slots(brain, names, "LOOM_LC4_LEFT", "LOOM_LPLC2_LEFT",
                          "LOOM_LC4_RIGHT", "LOOM_LPLC2_RIGHT"), 60, 0, 800)], 1000)

# front view: x = left/right, y = up/down (FlyWire y points down). fit the brain in the grid
known = np.abs(pos).sum(1) > 0
lo, hi = pos[known][:, :2].min(0), pos[known][:, :2].max(0)
scale = min((W - 2 * PAD) / (hi[0] - lo[0]), (H - 2 * PAD) / (hi[1] - lo[1]))
off = (np.array([W, H]) - (hi - lo) * scale) / 2
px = np.clip(((pos[:, :2] - lo) * scale + off).astype(int), 0, [W - 1, H - 1])

def dots(mask):
    grid = np.zeros((H, W), np.float32)
    sel = mask & known
    np.add.at(grid, (px[sel, 1], px[sel, 0]), 1.0)
    return grid

def big(img):
    return img.resize((W * ZOOM, H * ZOOM), Image.NEAREST)

OUT.mkdir(parents=True, exist_ok=True)

# base: rounded dark panel + every neuron as a dim dot
base = Image.new("RGBA", (W * ZOOM, H * ZOOM), (0, 0, 0, 0))
ImageDraw.Draw(base).rounded_rectangle((1, 1, W * ZOOM - 2, H * ZOOM - 2), radius=18, fill=PANEL, outline=EDGE, width=4)
all_dots = dots(known) > 0
layer = np.zeros((H, W, 4), np.uint8)
layer[all_dots] = (*DOT, 255)
base.alpha_composite(big(Image.fromarray(layer, "RGBA")))
base.save(OUT / "T_BrainBase.png")

# glows: bright dots + a soft halo, transparent everywhere else
def glow(mask, name, strength):
    d = np.minimum(dots(mask) * strength, 1.0)
    core = big(Image.fromarray((d * 255).astype(np.uint8)))
    halo = core.filter(ImageFilter.GaussianBlur(6)).point(lambda v: min(255, int(v * 2.2)))
    alpha = Image.fromarray(np.maximum(np.asarray(core), np.asarray(halo) * 0.7).astype(np.uint8))
    img = Image.new("RGBA", alpha.size, GLOW + (0,))
    img.putalpha(alpha)
    img.save(OUT / f"{name}.png")
    print(f"{name}: {int((mask & known).sum())} neurons")

glow(smell & ~movement, "T_BrainSmell", 1.0)
glow(danger & ~movement, "T_BrainDanger", 1.0)
glow((smell | danger) & movement, "T_BrainMove", 3.0)
print("done ->", OUT)

# --- recordings for the HUD: one clip per scripted fly mood ---
import struct

def record(name, inputs, length_ms, seed):
    _, win = bs.simulate(brain, inputs, length_ms, window_ms=1, seed=seed)   # 1 ms windows = spike times to the ms
    t, i = np.nonzero(win)
    order = np.argsort(t, kind="stable")
    spikes = np.stack([t[order], i[order]], axis=1).astype("<u4")
    print(f"clip {name}: {length_ms} ms, {len(spikes)} spikes")
    return name, length_ms, spikes

smell_in = bs.slots(brain, names, "SMELL_FRUIT_LEFT", "SMELL_FRUIT_RIGHT")
loom_in = bs.slots(brain, names, "LOOM_LC4_LEFT", "LOOM_LPLC2_LEFT")
print("recording clips (takes a minute)...")
clips = [
    record("SNIFF", [(smell_in, 30, s, s + 100) for s in range(0, 3000, 750)], 3000, 1),    # faint whiffs
    record("CHASE", [(smell_in, 50, s, s + 100) for s in range(0, 3000, 300)], 3000, 2),    # strong, close
    record("ESCAPE", [(loom_in, 60, 0, 700)], 2000, 3),                                      # swatter from the left
]

pixel = np.where(known, px[:, 1] * W + px[:, 0], 0xFFFFFFFF).astype("<u4")
bin_out = ROOT / "Content/Brains/brain_view.bin"
with open(bin_out, "wb") as f:
    f.write(b"FLYV")
    f.write(struct.pack("<IIIII", 1, W, H, len(pixel), len(clips)))
    f.write(pixel.tobytes())
    for name, length_ms, spikes in clips:
        f.write(name.encode().ljust(16, b"\0"))
        f.write(struct.pack("<II", length_ms, len(spikes)))
        f.write(spikes.tobytes())
print(f"recordings -> {bin_out} ({bin_out.stat().st_size / 1e6:.1f} MB)")
