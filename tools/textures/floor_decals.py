"""Generate the floor and ceiling decal atlas media/textures/decorations/floor_decals.png (RGBA, 4 x 4 cells of 256 px)
and its normal map floor_decals_n.png beside it (plan floor-ceiling-decals).

    python3 tools/textures/floor_decals.py [out.png]

Seen from above (the floor) or below (the ceiling): the image's top is the back wall's edge. Cell order must match
FLAT_DECAL_DEFS in src/level/decor.h. Only cracks, plants, mold and sand dust, quiet and soft-edged: nothing may read
as an object to take or a trap to avoid (no holes, puddles, plates, stains with a hard outline).
"""

import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import decals
from decals import CELL, GREENS, S, layer, leaf, over, stroke, walk, weather

GRID = 4


def hairline(seed, start, ang, length, width, branch, pull=None):
    """A thin crack, lighter than the wall's: no dark chips, the groove from its core."""
    rng = random.Random(seed)
    paths = walk(rng, start, ang, length, width, branch=branch, wander=0.45, pull=pull)
    shadow, core = layer(), layer()
    ds, dc = ImageDraw.Draw(shadow), ImageDraw.Draw(core)
    for pts, w0, w1 in paths:
        stroke(ds, pts, w0 + 6, w1 + 3, (40, 30, 20, 45))
        stroke(dc, pts, w0, w1, (34, 25, 16, 225))
    decals.relief["h"] = core.copy()
    return over(shadow.filter(ImageFilter.GaussianBlur(3)), core)


def crack():
    return hairline(41, (36, 256), 0.0, 440, 7, 0.05, pull=0.0)


def cracks():
    rng = random.Random(42)
    out = layer()
    heights = layer()
    for k in range(3):
        a = 2 * math.pi * k / 3 + rng.uniform(-0.4, 0.4)
        img = hairline(43 + k, (256, 256), a, rng.uniform(150, 230), 8, 0.15)
        out = Image.alpha_composite(out, img)
        heights = Image.alpha_composite(heights, decals.relief["h"])
    decals.relief["h"] = heights
    return out


def blobs(seed, count, spread, radius, colours, alpha, blur):
    rng = random.Random(seed)
    img = layer()
    d = ImageDraw.Draw(img)
    for _ in range(count):
        cx, cy = 256 + rng.gauss(0, spread[0]), 256 + rng.gauss(0, spread[1])
        for _ in range(30):
            x, y = cx + rng.gauss(0, radius * 2.2), cy + rng.gauss(0, radius * 1.6)
            r = rng.uniform(radius * 0.4, radius)
            c = rng.choice(colours)
            d.ellipse([x - r, y - r, x + r, y + r], fill=c[:3] + (alpha,))
    return img.filter(ImageFilter.GaussianBlur(blur))


def moss():
    img = blobs(51, 11, (75, 62), 13, [(96, 170, 56), (120, 186, 66), (80, 146, 48), (140, 190, 80)], 230, 1.4)
    return weather(img, 51, 0.45, grain=12)


def lichen():
    """Crusty patches, grey-green and rust, flat on the stone: ragged, no round shapes."""
    colours = [(150, 160, 120), (170, 150, 90), (140, 116, 76), (168, 170, 140)]
    img = blobs(52, 12, (80, 65), 9, colours, 185, 0.8)
    return weather(img, 52, 0.6, grain=20)


def tufts(seed, count, flowers):
    """Grass seen from above, tufts along the back edge (the image's top)."""
    rng = random.Random(seed)
    img = layer()
    d = ImageDraw.Draw(img)
    straw = [(104, 168, 60), (88, 150, 52), (132, 180, 70), (170, 170, 80)]
    centres = []
    for _ in range(count):
        cx, cy = rng.uniform(40, S - 40), rng.uniform(40, 170)
        centres.append((cx, cy))
        for _ in range(24):
            a = rng.uniform(0, 2 * math.pi)
            length = rng.uniform(26, 64)
            c = rng.choice(straw)
            end = (cx + math.cos(a) * length, cy + math.sin(a) * length * 0.8)
            stroke(d, [(cx, cy), ((cx + end[0]) / 2, (cy + end[1]) / 2), end], 5, 1.5, c + (230,))
    if flowers:
        for cx, cy in centres:
            for _ in range(rng.randint(1, 3)):
                x, y = cx + rng.uniform(-22, 22), cy + rng.uniform(-16, 16)
                petal = rng.choice([(90, 120, 210), (235, 230, 210), (220, 180, 60)])
                for p in range(5):
                    leaf(d, (x, y), 2 * math.pi * p / 5, 10, 5, petal + (255,))
                d.ellipse([x - 3, y - 3, x + 3, y + 3], fill=(220, 170, 50, 255))
    return img


def grass():
    return tufts(53, 13, False)


def flowers():
    return tufts(54, 10, True)


def mold():
    """Powdery grey-white mold with dark speckles: dull, not the poison drip's glossy green."""
    base = blobs(55, 6, (55, 45), 15, [(206, 210, 200), (180, 186, 176), (150, 158, 148)], 190, 4)
    rng = random.Random(56)
    specks = layer()
    d = ImageDraw.Draw(specks)
    for _ in range(140):
        x, y = 256 + rng.gauss(0, 70), 256 + rng.gauss(0, 55)
        r = rng.uniform(1.5, 4)
        d.ellipse([x - r, y - r, x + r, y + r], fill=(40, 44, 36, 210))
    return weather(over(base, specks.filter(ImageFilter.GaussianBlur(0.8))), 56, 0.4, grain=14)


def sand_dust():
    """A thin, pale dusting with soft edges and loose grains: never as solid as a sand floor."""
    rng = np.random.default_rng(57)
    yy, xx = np.mgrid[0:S, 0:S] / S
    fall = np.clip(1 - np.hypot((xx - 0.5) / 0.48, (yy - 0.5) / 0.4), 0, 1) ** 1.5
    noise = np.asarray(Image.fromarray((rng.random((16, 16)) * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC),
                       dtype=np.float32) / 255
    alpha = np.clip(fall * (0.35 + 0.65 * noise) * 115, 0, 255)
    grains = rng.random((S, S)) < 0.012 * fall
    alpha = np.where(grains, np.maximum(alpha, 140 * fall), alpha)
    rgb = np.empty((S, S, 3), np.float32)
    rgb[...] = (214, 190, 140)
    img = np.concatenate([rgb, alpha[..., None]], -1).astype(np.uint8)
    return Image.fromarray(img, "RGBA").filter(ImageFilter.GaussianBlur(1))


def root_tips():
    """Root ends through the ceiling, seen from below: short knotted stubs and hair roots."""
    rng = random.Random(58)
    img = layer()
    d = ImageDraw.Draw(img)
    for _ in range(11):
        x, y = 256 + rng.gauss(0, 95), 256 + rng.gauss(0, 75)
        a = rng.uniform(0, 2 * math.pi)
        pts = [(x + math.cos(a + 0.35 * math.sin(t)) * t * 9, y + math.sin(a + 0.35 * math.sin(t)) * t * 9) for t in range(10)]
        stroke(d, pts, 17, 4, (70, 48, 28, 255))
        stroke(d, [(px - 2, py - 2) for px, py in pts], 9, 2, (124, 92, 56, 255))
        for _ in range(6):
            px, py = rng.choice(pts)
            b = rng.uniform(0, 2 * math.pi)
            d.line([(px, py), (px + math.cos(b) * 22, py + math.sin(b) * 22)], fill=(96, 68, 40, 190), width=2)
    return img


# Order = atlas cell = FLAT_DECAL_DEFS in src/level/decor.h.
FLAT_DECALS = [crack, cracks, moss, lichen, grass, flowers, mold, sand_dust, root_tips]
# Per decal (as decals.py's RELIEF): the height of its opaque parts in px, minus = sunk; the blur.
GROWTH = (2.5, 2.5)
RELIEF = [decals.CRACK, decals.CRACK, GROWTH, (1.0, 1.5), (3.0, 2.0), (3.0, 2.0), (1.5, 3.0), (1.0, 2.0), (4.0, 2.0)]


def main(path):
    assert len(RELIEF) == len(FLAT_DECALS)
    atlas = Image.new("RGBA", (CELL * GRID, CELL * GRID), (0, 0, 0, 0))
    normals = np.tile(np.array([0.5, 0.5, 1.0], np.float32), (CELL * GRID, CELL * GRID, 1))
    for k, fn in enumerate(FLAT_DECALS):
        decals.relief.clear()
        img = fn()
        x, y = (k % GRID) * CELL, (k // GRID) * CELL
        atlas.paste(img.resize((CELL, CELL), Image.LANCZOS), (x, y))
        normals[y:y + CELL, x:x + CELL] = decals.normal_cell(decals.relief.get("h", img), *RELIEF[k])
    decals.bleed(atlas).save(path)
    print("wrote", path)
    normal_path = os.path.splitext(path)[0] + "_n.png"
    Image.fromarray((np.clip(normals, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB").save(normal_path)
    print("wrote", normal_path)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "media", "textures", "decorations",
                                                             "floor_decals.png"))
