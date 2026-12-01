"""Generate the HUD and inventory tab icon atlas media/textures/ui/hud_icons.png (RGBA, 8 x 7 cells of 128 px).

    python3 tools/textures/hud_icons.py [out.png]

Flat glyphs with an ink outline, drawn at 4x and downsampled. Cell order must match PlayerHud::Icon in
src/level/ui/hud_icon.h: the potion, amulet, ring, daze, the Isis ward, the status drop, the flame and Montu's blessing, then from cell 8 on the real weapons only (club .. spear, the ranged ones; the test weapons borrow a cell, weaponIcon), then from cell
21 on the amulets by AmuletType, from cell 37 on the curses by Curse (src/level/rules/curses.h), then the blessings of
Ptah, Amun and Serket, then a monster's terrain moods (an arrow up, an arrow down), Sekhmet's wrath (a lioness) and the
Charm of Bes (his face), then the hunter's meat (plan hunter-onuris) and stinger (plan hunter-stingers), then the lector
priest's was-sceptre (plan lector-priest), the last cell. The weapons lie diagonally, the grip bottom left. The flask is white: the HUD tints it with the
potion colour.
"""

import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

from decals import bleed

CELL = 128
S = CELL * 4  # drawing resolution per cell
GRID_X, GRID_Y = 8, 7
OUTLINE = 18  # ink round the whole glyph, in drawing pixels
LINE = 6  # ink between the parts

INK = (40, 28, 18, 255)
WOOD = (150, 98, 52, 255)
LEATHER = (110, 62, 34, 255)
METAL = (222, 216, 196, 255)
GOLD = (214, 160, 52, 255)
GLASS = (200, 200, 200, 255)
WHITE = (255, 255, 255, 255)
STRING = (236, 226, 196, 255)
LAPIS = (40, 78, 170, 255)

ANGLE = -math.pi / 4  # the weapon axis, up to the right (image y points down)


def to_image(pts):
    """Weapon frame (x along the weapon, centred; y across) to image pixels."""
    c, s = math.cos(ANGLE), math.sin(ANGLE)
    return [(S / 2 + x * c - y * s, S / 2 + x * s + y * c) for x, y in pts]


def box(x0, x1, half):
    return [(x0, -half), (x1, -half), (x1, half), (x0, half)]


def part(d, pts, colour):
    d.polygon(to_image(pts), fill=colour, outline=INK, width=LINE)

def disc(d, x, y, r, colour):
    (cx, cy), = to_image([(x, y)])
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=colour, outline=INK, width=LINE)

def outlined(img):
    """Ink round the glyph: its alpha grown by OUTLINE, under the glyph."""
    grown = img.getchannel("A").filter(ImageFilter.MaxFilter(2 * OUTLINE + 1)).filter(ImageFilter.GaussianBlur(1.5))
    ink = Image.new("RGBA", img.size, INK)
    ink.putalpha(grown)
    return Image.alpha_composite(ink, img)

def club():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-270, -130, 17), LEATHER)
    part(d, [(-130, -20), (190, -58), (250, -46), (272, 0), (250, 46), (190, 58), (-130, 20)], WOOD)
    part(d, box(-150, -120, 26), GOLD)
    for x, y in ((90, -22), (150, 26), (210, -18)):
        disc(d, x, y, 16, GOLD)
    return img

def sword():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, [(-165, -34), (200, -30), (285, 0), (200, 30), (-165, 34)], METAL)
    d.line(to_image([(-150, 0), (215, 0)]), fill=INK, width=LINE)
    part(d, box(-262, -185, 15), LEATHER)
    part(d, box(-192, -160, 78), GOLD)
    disc(d, -275, 0, 26, GOLD)
    return img

def spear():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-295, 150, 16), WOOD)
    part(d, box(-305, -270, 21), GOLD)
    head = [(150, -20), (195, -60), (300, 0), (195, 60), (150, 20)]
    part(d, head, METAL)
    d.line(to_image([(165, 0), (275, 0)]), fill=INK, width=LINE)
    part(d, box(130, 165, 24), GOLD)
    return img

def bow():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    tip, bulge = 250, 120
    d.line(to_image([(-tip, 0), (tip, 0)]), fill=INK, width=22)
    d.line(to_image([(-tip, 0), (tip, 0)]), fill=STRING, width=10)
    n = 24
    spine = [(tip * (2 * i / n - 1), -bulge * (1 - (2 * i / n - 1) ** 2)) for i in range(n + 1)]
    left, right = [], []
    for i, (x, y) in enumerate(spine):
        t = 2 * i / n - 1
        slope = 2 * bulge * t / tip  # dy/dx of the spine
        nx, ny = -slope / math.hypot(1, slope), 1 / math.hypot(1, slope)
        half = 11 + 15 * (1 - t * t)
        left.append((x + nx * half, y + ny * half))
        right.append((x - nx * half, y - ny * half))
    part(d, left + right[::-1], WOOD)
    part(d, [(x, y - bulge) for x, y in box(-34, 34, 25)], LEATHER)
    for s in (-1, 1):
        disc(d, s * tip, 0, 14, GOLD)
    return img

HORN = (60, 40, 28, 255)
BARK = (232, 218, 180, 255)
REDWOOD = (138, 52, 30, 255)
STONE = (150, 146, 138, 255)
RED = (176, 40, 30, 255)


def composite_bow():
    """Like the bow, with the grip set back between two humps, horn tips and bark bands."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    tip, bulge = 250, 120
    d.line(to_image([(-tip, 0), (tip, 0)]), fill=INK, width=22)
    d.line(to_image([(-tip, 0), (tip, 0)]), fill=STRING, width=10)
    n = 32

    def depth(t):
        hump = 0.5 + 0.5 * (1 - math.exp(-(t / 0.32) ** 2))
        return bulge * (1 - t * t) * hump * 1.25

    spine = [(tip * (2 * i / n - 1), -depth(2 * i / n - 1)) for i in range(n + 1)]
    left, right = [], []
    for i, (x, y) in enumerate(spine):
        t = 2 * i / n - 1
        j0, j1 = max(i - 1, 0), min(i + 1, n)
        slope = (spine[j1][1] - spine[j0][1]) / (spine[j1][0] - spine[j0][0])
        nx, ny = -slope / math.hypot(1, slope), 1 / math.hypot(1, slope)
        half = 11 + 13 * (1 - t * t)
        left.append((x + nx * half, y + ny * half))
        right.append((x - nx * half, y - ny * half))
    part(d, left + right[::-1], REDWOOD)
    for t in (-0.43, 0.43):
        x, y = spine[round((t + 1) / 2 * n)]
        part(d, [(px + x, py + y) for px, py in box(-18, 18, 26)], BARK)
    part(d, [(x, y - depth(0)) for x, y in box(-30, 30, 24)], LEATHER)
    for s in (-1, 1):
        disc(d, s * tip, 0, 16, HORN)
    return img


def sling():
    """The finger loop bottom left, two cords up to a leather pouch with a stone."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    for s in (-1, 1):
        cord = to_image([(-250, 0), (-60, s * 14), (150, s * 34)])
        d.line(cord, fill=INK, width=24, joint="curve")
        d.line(cord, fill=STRING, width=10, joint="curve")
    (lx, ly), = to_image([(-262, 0)])
    d.ellipse([lx - 34, ly - 34, lx + 34, ly + 34], outline=INK, width=24)
    d.ellipse([lx - 34, ly - 34, lx + 34, ly + 34], outline=STRING, width=10)
    part(d, [(130, -62), (230, -70), (282, 0), (230, 70), (130, 62)], LEATHER)
    disc(d, 205, 0, 52, STONE)
    return img


def throwing_stick():
    """A flat bent stick: leather grip, red and blue bands, a gold tip."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)

    def pt(t, off):
        x = -235 + 470 * t
        y = -110 * math.sin(math.pi * t) + 50
        return (x, y + off)

    n = 24
    outline = [pt(i / n, -24) for i in range(n + 1)] + [pt(i / n, 24) for i in range(n, -1, -1)]
    part(d, outline, WOOD)
    for t0, t1, col in ((0.0, 0.14, LEATHER), (0.44, 0.51, RED), (0.51, 0.58, LAPIS), (0.58, 0.65, RED), (0.92, 1.0, GOLD)):
        seg = [pt(t0 + (t1 - t0) * k / 4, -24) for k in range(5)] + [pt(t0 + (t1 - t0) * k / 4, 24) for k in range(4, -1, -1)]
        part(d, seg, col)
    return img


def javelin():
    """Thinner and shorter than the spear, a long head, a cord grip in the middle."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-280, 120, 12), WOOD)
    part(d, box(-60, 20, 17), STRING)
    part(d, box(-292, -270, 15), GOLD)
    head = [(110, -16), (150, -44), (305, 0), (150, 44), (110, 16)]
    part(d, head, METAL)
    d.line(to_image([(125, 0), (285, 0)]), fill=INK, width=LINE)
    return img


BRONZE = (196, 132, 58, 255)
DARK = (60, 50, 40, 255)


def dagger():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, [(-60, -30), (170, -20), (245, 0), (170, 20), (-60, 30)], METAL)
    d.line(to_image([(-50, 0), (190, 0)]), fill=INK, width=LINE)
    part(d, box(-180, -80, 15), LEATHER)
    part(d, box(-90, -60, 62), GOLD)
    disc(d, -200, 0, 34, GOLD)
    return img


def khopesh():
    """Grip bottom left, a straight shank, the hooked blade curving out and back."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-280, -150, 17), (40, 34, 30, 255))
    for x in (-260, -215, -170):
        part(d, box(x, x + 14, 19), GOLD)
    outer = [(-150, -16), (0, -18), (80, -40), (170, -95), (240, -110), (280, -80), (270, -40)]
    inner = [(240, -60), (200, -60), (130, -25), (60, 6), (0, 14), (-150, 16)]
    part(d, [(0.8 * x - 30, 0.8 * y) for x, y in outer + inner], BRONZE)
    return img


def axe_haft(d, length=240):
    part(d, box(-280, length, 15), WOOD)
    part(d, box(-280, -170, 18), LEATHER)


def epsilon_axe():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    axe_haft(d)
    cx, r = 120, 105
    for x in (50, 120, 190):  # the tangs, from the haft to the blade
        part(d, [(x - 12, -14), (x + 12, -14), (x + 12, -60), (x - 12, -60)], BRONZE)
    arc_o = [(cx + r * math.cos(a), -60 - 80 * math.sin(a)) for a in [math.pi * k / 16 for k in range(17)]]
    arc_i = [(cx + (r - 30) * math.cos(a), -60 - 50 * math.sin(a)) for a in [math.pi * k / 16 for k in range(16, -1, -1)]]
    part(d, arc_o + arc_i, BRONZE)
    for x in (50, 120, 190):
        part(d, box(x - 10, x + 10, 19), STRING)
    return img


def duckbill_axe():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    axe_haft(d, 200)
    part(d, [(95, -16), (190, -16), (180, -110), (110, -100)], BRONZE)
    for x0 in (115, 148):
        part(d, [(x0, -38), (x0 + 20, -38), (x0 + 20, -88), (x0, -86)], DARK)
    for x in (105, 175):
        part(d, box(x - 10, x + 10, 19), STRING)
    return img


def mace():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-280, 120, 16), WOOD)
    for x in (-260, -230, -200, -170):
        part(d, box(x, x + 14, 19), STRING)
    head = [(110 + 105 * math.cos(a) * (1.25 if math.cos(a) > 0 else 0.9), 85 * math.sin(a)) for a in [2 * math.pi * k / 32 for k in range(32)]]
    part(d, head, STONE)
    d.line(to_image([(120, -82), (210, 0), (120, 82)]), fill=LEATHER, width=16)
    d.line(to_image([(80, -80), (80, 80)]), fill=LEATHER, width=16)
    return img


def potion():
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    cx, cy, r = S / 2, 330, 140
    d.rectangle([cx - 44, 120, cx + 44, 220], fill=GLASS, outline=INK, width=LINE)
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=GLASS, outline=INK, width=LINE)
    d.chord([cx - r + LINE, cy - r + LINE, cx + r - LINE, cy + r - LINE], 5, 175, fill=WHITE)  # the liquid
    d.line([(cx - r * 0.99, cy + 12), (cx + r * 0.99, cy + 12)], fill=INK, width=LINE)
    d.rectangle([cx - 66, 100, cx + 66, 132], fill=GLASS, outline=INK, width=LINE)
    d.rectangle([cx - 36, 44, cx + 36, 104], fill=WHITE, outline=INK, width=LINE)  # the cork
    return img

def amulet():
    """A cord hanging in a loop with a gold pendant: a lapis stone in a drop-shaped setting."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    cord = [(S / 2 + 150 * math.sin(a), 230 - 150 * math.cos(a)) for a in [math.pi * (i / 24 - 0.5) * 1.6 for i in range(25)]]
    d.line(cord, fill=INK, width=26, joint="curve")
    d.line(cord, fill=LEATHER, width=12, joint="curve")
    cx, cy = S / 2, 330
    drop = [(cx + 120 * math.sin(a) * (1 - 0.35 * math.cos(a)), cy + 120 * math.cos(a) * 0.95 - 20)
            for a in [2 * math.pi * i / 48 for i in range(48)]]
    d.polygon(drop, fill=GOLD, outline=INK, width=LINE)
    d.ellipse([cx - 52, cy - 52, cx + 52, cy + 52], fill=LAPIS, outline=INK, width=LINE)
    d.rectangle([cx - 26, cy - 160, cx + 26, cy - 110], fill=GOLD, outline=INK, width=LINE)  # the bail
    return img

def ring():
    """A gold band seen from a little above, a lapis stone on top."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    cx, cy, rx, ry, band = S / 2, 300, 170, 140, 44
    d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=GOLD, outline=INK, width=LINE)
    d.ellipse([cx - rx + band, cy - ry + band, cx + rx - band, cy + ry - band], fill=(0, 0, 0, 0), outline=INK,
              width=LINE)
    d.polygon([(cx - 70, 170), (cx + 70, 170), (cx + 46, 90), (cx - 46, 90)], fill=GOLD, outline=INK, width=LINE)
    d.ellipse([cx - 62, 30, cx + 62, 130], fill=LAPIS, outline=INK, width=LINE)
    return img

# ---- the amulets, one per AmuletType: the cord of amulet(), a pendant of its own (tools/blender/models/amulets.py) ----
BONE = (238, 228, 200, 255)
BRONZE = (176, 120, 58, 255)
CARNELIAN = (190, 52, 34, 255)
TURQUOISE = (52, 168, 150, 255)
FAIENCE = (70, 170, 110, 255)
RED_JASPER = (160, 40, 40, 255)


def pendant(draw):
    """The cord loop, then draw(d, cx, cy): the pendant hanging at (cx, cy)."""
    def fn():
        img = Image.new("RGBA", (S, S))
        d = ImageDraw.Draw(img)
        cord = [(S / 2 + 150 * math.sin(a), 210 - 150 * math.cos(a))
                for a in [math.pi * (i / 24 - 0.5) * 1.6 for i in range(25)]]
        d.line(cord, fill=INK, width=26, joint="curve")
        d.line(cord, fill=LEATHER, width=12, joint="curve")
        draw(d, S / 2, 340)
        return img
    fn.__name__ = draw.__name__
    return fn


def tooth(d, cx, cy):
    """A jackal's fang, point down, a gold cap at the root."""
    pts = [(cx - 50, cy - 110), (cx + 50, cy - 110)]
    pts += [(cx + 50 - 60 * (t / 10) ** 1.4 + 25 * math.sin(math.pi * t / 10), cy - 110 + 26 * t) for t in range(1, 11)]
    pts += [(cx - 50 + 70 * (t / 10) ** 2.2, cy - 110 + 26 * t) for t in range(10, 0, -1)]
    d.polygon(pts, fill=BONE, outline=INK, width=LINE)
    d.rectangle([cx - 58, cy - 140, cx + 58, cy - 100], fill=GOLD, outline=INK, width=LINE)


def scarab(d, cx, cy):
    """A bronze scarab seen from above: head, thorax, the wing cases split down the middle."""
    d.ellipse([cx - 95, cy - 70, cx + 95, cy + 140], fill=BRONZE, outline=INK, width=LINE)
    d.ellipse([cx - 80, cy - 110, cx + 80, cy - 20], fill=BRONZE, outline=INK, width=LINE)
    d.ellipse([cx - 45, cy - 150, cx + 45, cy - 95], fill=BRONZE, outline=INK, width=LINE)
    d.line([(cx, cy - 20), (cx, cy + 138)], fill=INK, width=LINE)
    for side in (-1, 1):
        d.line([(cx + side * 70, cy - 60), (cx + side * 130, cy - 90)], fill=INK, width=14)
        d.line([(cx + side * 85, cy + 30), (cx + side * 140, cy + 40)], fill=INK, width=14)


def heart(d, cx, cy):
    """The ib heart amulet: a carnelian jar with two lugs and a neck."""
    d.ellipse([cx - 100, cy - 70, cx + 100, cy + 130], fill=CARNELIAN, outline=INK, width=LINE)
    for side in (-1, 1):
        d.ellipse([cx + side * 100 - 34, cy - 64, cx + side * 100 + 34, cy - 4], fill=CARNELIAN, outline=INK,
                  width=LINE)
    d.rectangle([cx - 48, cy - 130, cx + 48, cy - 64], fill=CARNELIAN, outline=INK, width=LINE)
    d.rectangle([cx - 62, cy - 150, cx + 62, cy - 124], fill=GOLD, outline=INK, width=LINE)


def scorpion(d, cx, cy):
    """Serket's scorpion in gold, head up: claws forward, legs, the tail curled to one side."""
    cy -= 40
    for side in (-1, 1):
        for k in range(3):
            y = cy + 10 + 30 * k
            d.line([(cx + side * 30, y), (cx + side * 105, y + 25)], fill=INK, width=12)
        arm = [(cx + side * 30, cy - 20), (cx + side * 95, cy - 70), (cx + side * 75, cy - 115)]
        d.line(arm, fill=INK, width=30)
        d.line(arm, fill=GOLD, width=16)
    tail = [(cx + 10, cy + 120), (cx + 50, cy + 150), (cx + 95, cy + 145), (cx + 120, cy + 110)]
    for k, (x, y) in enumerate(tail):
        r = 26 - 3 * k
        d.ellipse([x - r, y - r, x + r, y + r], fill=GOLD, outline=INK, width=LINE)
    d.polygon([(cx + 108, cy + 92), (cx + 140, cy + 70), (cx + 132, cy + 105)], fill=CARNELIAN, outline=INK,
              width=LINE)
    d.ellipse([cx - 45, cy - 50, cx + 45, cy + 125], fill=GOLD, outline=INK, width=LINE)


def wedjat(d, cx, cy):
    """The eye of Horus: lapis brow, the eye with its pupil, the falcon's cheek mark and spiral below."""
    for path in ([(cx - 30, cy), (cx - 50, cy + 140)],
                 [(cx + 40, cy)] + [(cx + 85 + (8 + 4 * t) * math.cos(t / 2.6), cy + 95 + (8 + 4 * t) * math.sin(t / 2.6))
                                    for t in range(14, -1, -1)]):
        d.line(path, fill=INK, width=30, joint="curve")
        d.line(path, fill=LAPIS, width=16, joint="curve")
    d.polygon([(cx - 140, cy - 40), (cx - 40, cy - 90), (cx + 80, cy - 80), (cx + 140, cy - 40), (cx + 60, cy + 20),
               (cx - 60, cy + 20)], fill=WHITE, outline=INK, width=LINE)
    d.ellipse([cx - 45, cy - 80, cx + 45, cy + 10], fill=LAPIS, outline=INK, width=LINE)
    d.line([(cx - 150, cy - 110), (cx + 140, cy - 110)], fill=INK, width=30)
    d.line([(cx - 150, cy - 110), (cx + 140, cy - 110)], fill=LAPIS, width=16)


def djed(d, cx, cy):
    """The djed pillar of Osiris in turquoise: a column with four bands at the top."""
    d.rectangle([cx - 40, cy - 60, cx + 40, cy + 150], fill=TURQUOISE, outline=INK, width=LINE)
    d.rectangle([cx - 70, cy + 130, cx + 70, cy + 160], fill=TURQUOISE, outline=INK, width=LINE)
    for k in range(4):
        y = cy - 140 + 30 * k
        d.rectangle([cx - 90, y, cx + 90, y + 22], fill=TURQUOISE, outline=INK, width=LINE)


def tyet(d, cx, cy):
    """The knot of Isis in red jasper: a loop on top, arms hanging down, a long tied sash."""
    d.ellipse([cx - 50, cy - 160, cx + 50, cy - 60], fill=RED_JASPER, outline=INK, width=LINE)
    d.ellipse([cx - 20, cy - 130, cx + 20, cy - 90], fill=(0, 0, 0, 0), outline=INK, width=LINE)
    for side in (-1, 1):
        d.polygon([(cx, cy - 60), (cx + side * 120, cy - 30), (cx + side * 110, cy + 20), (cx + side * 30, cy - 10)],
                  fill=RED_JASPER, outline=INK, width=LINE)
    d.polygon([(cx - 30, cy - 50), (cx + 30, cy - 50), (cx + 60, cy + 160), (cx - 60, cy + 160)], fill=RED_JASPER,
              outline=INK, width=LINE)


def shen(d, cx, cy):
    """The shen ring of eternity in gold: a rope circle tied to a bar below."""
    d.ellipse([cx - 110, cy - 130, cx + 110, cy + 90], fill=GOLD, outline=INK, width=LINE)
    d.ellipse([cx - 64, cy - 84, cx + 64, cy + 44], fill=CARNELIAN, outline=INK, width=LINE)
    d.rectangle([cx - 130, cy + 90, cx + 130, cy + 130], fill=GOLD, outline=INK, width=LINE)


def lotus(d, cx, cy):
    """A green faience lotus: a fan of petals on a short stalk."""
    for k in range(5):
        a = math.radians(-60 + 30 * k)
        tip = (cx + 150 * math.sin(a), cy - 20 - 150 * math.cos(a))
        side = (math.cos(a) * 38, math.sin(a) * 38)
        d.polygon([(cx - side[0], cy + 40 - side[1]), tip, (cx + side[0], cy + 40 + side[1])], fill=FAIENCE,
                  outline=INK, width=LINE)
    d.ellipse([cx - 60, cy + 10, cx + 60, cy + 80], fill=FAIENCE, outline=INK, width=LINE)
    d.rectangle([cx - 14, cy + 70, cx + 14, cy + 160], fill=FAIENCE, outline=INK, width=LINE)


def uraeus(d, cx, cy):
    """Wadjet's rearing cobra in gold, from the front: the flared hood with a carnelian inlay and lapis bands, the head
    on top, the tail coiled below."""
    tail = [(cx - 10, cy + 130), (cx + 75, cy + 140), (cx + 50, cy + 168), (cx - 40, cy + 170), (cx - 75, cy + 150)]
    d.line(tail, fill=INK, width=44, joint="curve")
    d.line(tail, fill=GOLD, width=28, joint="curve")
    # The model's outline (items.py build_amulet_venom), x and depth in mm.
    shape = [(0, 11), (11, 14), (18, 22), (17.5, 31), (11, 43), (2.5, 53), (-2.5, 53), (-11, 43), (-17.5, 31),
             (-18, 22), (-11, 14)]
    hood = [(cx + 6 * x, cy - 165 + 6 * z) for x, z in shape]
    d.polygon(hood, fill=GOLD, outline=INK, width=LINE)
    inlay = [(cx + (x - cx) * 0.62, cy + 15 + (y - cy - 15) * 0.7) for x, y in hood]
    d.polygon(inlay, fill=CARNELIAN, outline=INK, width=LINE)
    for k in range(3):
        y = cy - 15 + 32 * k
        d.line([(cx - 34 + 7 * k, y), (cx + 34 - 7 * k, y)], fill=LAPIS, width=14)
    d.ellipse([cx - 42, cy - 178, cx + 42, cy - 100], fill=GOLD, outline=INK, width=LINE)  # the head
    for side in (-1, 1):
        d.ellipse([cx + side * 18 - 8, cy - 148, cx + side * 18 + 8, cy - 132], fill=INK)


def sun_disc(d, cx, cy):
    """Ra's sun disc in carnelian with a gold rim, cradled in gold cow horns, a small uraeus in front (items.py
    build_amulet_fire)."""
    for side in (-1, 1):  # half an ellipse round the disc's lower half, the tips turned in
        horn = [(cx + side * 135 * math.sin(a), cy + 10 + 140 * math.cos(a))
                for a in [math.radians(t) for t in range(0, 141, 10)]]
        d.line(horn, fill=INK, width=44, joint="curve")
        d.line(horn, fill=GOLD, width=24, joint="curve")
    d.ellipse([cx - 100, cy - 120, cx + 100, cy + 80], fill=GOLD, outline=INK, width=LINE)
    d.ellipse([cx - 80, cy - 100, cx + 80, cy + 60], fill=CARNELIAN, outline=INK, width=LINE)
    d.ellipse([cx - 18, cy - 5, cx + 18, cy + 55], fill=GOLD, outline=INK, width=LINE)  # the uraeus
    d.ellipse([cx - 13, cy - 30, cx + 13, cy + 2], fill=GOLD, outline=INK, width=LINE)


def mace_head(d, cx, cy):
    """Seth's mace head: a pear of stone with bronze studs, a gold socket at the top (items.py build_amulet_crushing)."""
    d.rectangle([cx - 30, cy - 150, cx + 30, cy - 90], fill=GOLD, outline=INK, width=LINE)
    head = [(cx + 105 * math.sin(a) * (0.55 + 0.45 * (1 - math.cos(a)) / 2), cy - 100 + 130 * (1 - math.cos(a)))
            for a in [2 * math.pi * i / 40 for i in range(40)]]
    d.polygon(head, fill=STONE, outline=INK, width=LINE)
    for x, y in ((-45, 30), (45, 30), (0, 70), (-58, 85), (58, 85), (0, 20)):
        d.ellipse([cx + x - 17, cy + y - 17, cx + x + 17, cy + y + 17], fill=BRONZE, outline=INK, width=LINE)


def khopesh_blade(d, cx, cy):
    """Montu's khopesh hanging point down: the gold grip on top, the hooked blade sweeping out and back."""
    d.rectangle([cx - 26, cy - 160, cx + 26, cy - 70], fill=GOLD, outline=INK, width=LINE)
    outer = [(cx - 40, cy - 70), (cx - 50, cy - 10), (cx - 30, cy + 70), (cx + 30, cy + 130), (cx + 100, cy + 150),
             (cx + 120, cy + 120), (cx + 100, cy + 85)]
    inner = [(cx + 64, cy + 90), (cx + 30, cy + 60), (cx + 8, cy + 10), (cx + 14, cy - 70)]
    d.polygon(outer + inner, fill=METAL, outline=INK, width=LINE)
    d.line([(cx - 20, cy - 60), (cx - 24, cy + 10), (cx - 4, cy + 80), (cx + 40, cy + 120)], fill=INK, width=LINE)


def arrowhead(d, cx, cy):
    """Neith's arrowhead point down: a flint leaf with a gold tang and a cord binding."""
    d.rectangle([cx - 16, cy - 160, cx + 16, cy - 80], fill=GOLD, outline=INK, width=LINE)
    leaf = [(cx - 16, cy - 90), (cx - 80, cy - 50), (cx - 62, cy + 40), (cx, cy + 175), (cx + 62, cy + 40),
            (cx + 80, cy - 50), (cx + 16, cy - 90)]
    d.polygon(leaf, fill=STONE, outline=INK, width=LINE)
    d.line([(cx, cy - 80), (cx, cy + 140)], fill=INK, width=LINE)
    for y in (-130, -110, -90):
        d.line([(cx - 20, cy + y), (cx + 20, cy + y)], fill=STRING, width=10)


def quiver(d, cx, cy):
    """Satet's quiver, tilted: a leather tube with gold bands, three fletched arrows out of its mouth (items.py
    build_amulet_shots)."""
    def turned(pts, a=math.radians(18)):
        return [(cx + x * math.cos(a) - y * math.sin(a), cy + x * math.sin(a) + y * math.cos(a)) for x, y in pts]
    for dx in (-38, 0, 38):  # the shafts, then the fletching above the mouth
        d.line(turned([(dx * 0.6, -60), (dx, -150)]), fill=INK, width=18)
        d.line(turned([(dx * 0.6, -60), (dx, -150)]), fill=WOOD, width=8)
        d.polygon(turned([(dx - 20, -175), (dx + 20, -175), (dx + 14, -120), (dx - 14, -120)]), fill=RED, outline=INK,
                  width=LINE)
    d.polygon(turned([(-62, -95), (62, -95), (52, 170), (-52, 170)]), fill=LEATHER, outline=INK, width=LINE)
    for y, h in ((-95, 26), (40, 20), (140, 20)):
        d.polygon(turned([(-64, y), (64, y), (62, y + h), (-62, y + h)]), fill=GOLD, outline=INK, width=LINE)


def cat(d, cx, cy):
    """Bastet's cat sitting up, from the front: pricked ears, gold eyes, its tail round its paws on a gold plinth
    (items.py build_amulet_quick_shots)."""
    cy -= 25  # the plinth inside the cell
    for side in (-1, 1):
        d.polygon([(cx + side * 20, cy - 110), (cx + side * 62, cy - 175), (cx + side * 68, cy - 95)], fill=BRONZE,
                  outline=INK, width=LINE)
    d.ellipse([cx - 80, cy - 40, cx + 80, cy + 160], fill=BRONZE, outline=INK, width=LINE)  # the body
    d.ellipse([cx - 68, cy - 150, cx + 68, cy - 20], fill=BRONZE, outline=INK, width=LINE)  # the head
    for side in (-1, 1):
        d.ellipse([cx + side * 30 - 13, cy - 100, cx + side * 30 + 13, cy - 78], fill=GOLD, outline=INK, width=LINE)
        d.line([(cx + side * 26, cy + 10), (cx + side * 26, cy + 150)], fill=INK, width=LINE)  # the forelegs
    d.line([(cx + 75, cy + 120), (cx + 40, cy + 160), (cx - 50, cy + 160)], fill=INK, width=22, joint="curve")
    d.line([(cx + 75, cy + 120), (cx + 40, cy + 160), (cx - 50, cy + 160)], fill=BRONZE, width=10, joint="curve")
    d.rectangle([cx - 100, cy + 160, cx + 100, cy + 190], fill=GOLD, outline=INK, width=LINE)


# By AmuletType (src/level/rules/items.h).
AMULET_ICONS = [pendant(f) for f in (tooth, scarab, heart, scorpion, wedjat, djed, tyet, shen, lotus, uraeus,
                                     sun_disc, mace_head, khopesh_blade, arrowhead, quiver, cat)]

# ---- the curses, one per Curse (src/level/rules/curses.h): what the curse takes from the player, with a purple taint ----
CURSE = (128, 58, 160, 255)
SICK = (120, 170, 60, 255)
GREY = (205, 198, 184, 255)
AMBER = (232, 170, 50, 255)


def weakness():
    """A stick snapped in two, the halves sagging."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.polygon([(70, 300), (236, 238), (250, 262), (228, 300), (258, 318), (84, 352)], fill=WOOD, outline=INK, width=LINE)
    d.polygon([(442, 300), (276, 238), (268, 270), (292, 290), (256, 318), (428, 352)], fill=WOOD, outline=INK,
              width=LINE)
    for x in (140, 372):
        d.line([(x, 150), (x, 230)], fill=CURSE, width=22)
        d.polygon([(x - 30, 222), (x + 30, 222), (x, 262)], fill=CURSE)
    return img


def clumsiness():
    """A sword falling point first, tumbling lines round it."""
    img = sword().rotate(180)
    d = ImageDraw.Draw(img)
    for k, (x, y) in enumerate(((120, 120), (400, 380), (110, 400))):
        d.arc([x - 60, y - 60, x + 60, y + 60], 200 + 60 * k, 340 + 60 * k, fill=CURSE, width=22)
    return img


def vulnerability():
    """A bronze shield split by a crack."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    shield = [(256, 50), (430, 110), (410, 300), (256, 462), (102, 300), (82, 110)]
    d.polygon(shield, fill=BRONZE, outline=INK, width=LINE)
    crack = [(270, 56), (220, 160), (300, 230), (230, 320), (270, 452)]
    d.line(crack, fill=INK, width=30, joint="curve")
    d.line(crack, fill=CURSE, width=12, joint="curve")
    return img


def fatigue():
    """The stamina bolt, grey and broken, an amber spark left at its foot."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.polygon([(300, 40), (150, 260), (240, 260), (220, 300), (130, 300)], fill=GREY, outline=INK, width=LINE)
    d.polygon([(250, 330), (330, 330), (210, 480), (240, 380), (200, 380)], fill=GREY, outline=INK, width=LINE)
    d.line([(150, 316), (360, 296)], fill=CURSE, width=20)
    d.ellipse([340, 400, 400, 460], fill=AMBER, outline=INK, width=LINE)
    return img


def disease():
    """A heart jar blotched with sickness."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    heart(d, S / 2, 260)
    for x, y, r in ((210, 250, 30), (300, 300, 36), (240, 340, 22), (320, 220, 18)):
        d.ellipse([x - r, y - r, x + r, y + r], fill=SICK, outline=INK, width=LINE)
    return img


def slowness():
    """A snail: a purple spiral shell on a grey body."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.polygon([(60, 400), (420, 400), (470, 330), (440, 300), (400, 340), (90, 360)], fill=GREY, outline=INK,
              width=LINE)
    for side in (0, 1):
        d.line([(430 + 20 * side, 320), (420 + 40 * side, 230)], fill=INK, width=14)
    d.ellipse([110, 140, 370, 400], fill=CURSE, outline=INK, width=LINE)
    spiral = [(240 + 9 * t * math.cos(t), 270 + 9 * t * math.sin(t)) for t in [i * 0.25 for i in range(52)]]
    d.line(spiral, fill=INK, width=12, joint="curve")
    return img


def palsy():
    """The bow, shaking: echoes of its curve."""
    img = bow()
    d = ImageDraw.Draw(img)
    for r in (395, 440):
        d.arc([400 - r, 400 - r, 400 + r, 400 + r], 200, 250, fill=CURSE, width=18)
    return img


def insanity():
    """An eye with a spiral for a pupil."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    eye = [(40, 256), (140, 150), (256, 120), (372, 150), (472, 256), (372, 362), (256, 392), (140, 362)]
    d.polygon(eye, fill=BONE, outline=INK, width=LINE)
    d.ellipse([156, 156, 356, 356], fill=CURSE, outline=INK, width=LINE)
    spiral = [(256 + 6.5 * t * math.cos(t), 256 + 6.5 * t * math.sin(t)) for t in [i * 0.25 for i in range(56)]]
    d.line(spiral, fill=INK, width=12, joint="curve")
    return img


def star(d, cx, cy, r):
    """A five-pointed gold star of Nut, point up."""
    pts = [(cx + (r if k % 2 == 0 else r * 0.45) * math.sin(math.pi * k / 5),
            cy - (r if k % 2 == 0 else r * 0.45) * math.cos(math.pi * k / 5)) for k in range(10)]
    d.polygon(pts, fill=GOLD, outline=INK, width=LINE)


def daze():
    """A screech's daze (plan screech-bite): gold stars of Nut circling on a tilted ring, the near one biggest."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.ellipse([30, 150, 482, 360], outline=INK, width=30)
    d.ellipse([30, 150, 482, 360], outline=STRING, width=14)
    star(d, 90, 190, 80)
    star(d, 420, 180, 90)
    star(d, 256, 350, 140)
    return img


def isis_ward():
    """The Protection of Isis (plan shrine-of-isis): her throne sign (Gardiner Q1), the seat with its high back, in
    lapis with gold edges, the small square of the seat's frame at its foot. Drawn on the HUD's yellow card."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.polygon([(130, 70), (250, 70), (250, 280), (400, 280), (400, 440), (130, 440)], fill=LAPIS, outline=INK, width=LINE)
    d.rectangle([130, 280, 400, 300], fill=GOLD, outline=INK, width=LINE)  # the seat's edge
    d.rectangle([300, 360, 370, 420], fill=GOLD, outline=INK, width=LINE)  # the frame's square
    d.rectangle([110, 440, 420, 470], fill=GOLD, outline=INK, width=LINE)  # the base
    return img


RED = (190, 48, 30, 255)
GREEN = (60, 150, 80, 255)
BLUE = (50, 90, 190, 255)
AMBER = (200, 120, 30, 255)


def montu_blessing():
    """The Fury of Montu (plan shrines-of-the-gods): his khopesh, blade up, under a red sun disc with two plumes."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    for x in (196, 316):  # the plumes
        d.polygon([(x - 26, 150), (x + 26, 150), (x + 14, 20), (x - 14, 20)], fill=GOLD, outline=INK, width=LINE)
    d.ellipse([176, 90, 336, 250], fill=RED, outline=INK, width=LINE)  # the sun disc
    blade = [(150, 470), (190, 470), (250, 300), (310, 260), (380, 270), (420, 320), (380, 300), (320, 300), (260, 350)]
    d.polygon(blade, fill=METAL, outline=INK, width=LINE)
    d.rectangle([110, 440, 200, 490], fill=WOOD, outline=INK, width=LINE)  # the grip
    return img


def ptah_blessing():
    """The Shield of Ptah (plan shrines-of-the-gods): his djed pillar, four bars over a tapering shaft, green and
    gold."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.polygon([(200, 200), (312, 200), (300, 450), (212, 450)], fill=GREEN, outline=INK, width=LINE)  # the shaft
    d.rectangle([180, 440, 332, 480], fill=GOLD, outline=INK, width=LINE)  # its foot
    for k in range(4):
        y = 40 + 42 * k
        d.rectangle([140, y, 372, y + 30], fill=GOLD if k % 2 == 0 else GREEN, outline=INK, width=LINE)
    d.rectangle([210, 30, 302, 200], outline=INK, width=LINE)
    return img


def amun_blessing():
    """The Grace of Amun (plan shrines-of-the-gods): his ram's head in profile, blue, a curled gold horn, under the two
    tall plumes."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    for x in (230, 300):  # the plumes
        d.polygon([(x - 28, 170), (x + 28, 170), (x + 14, 20), (x - 14, 20)], fill=RED if x < 260 else BLUE, outline=INK,
                  width=LINE)
    head = [(150, 200), (330, 180), (400, 260), (430, 380), (390, 420), (330, 400), (260, 450), (180, 400), (140, 300)]
    d.polygon(head, fill=BLUE, outline=INK, width=LINE)
    d.ellipse([150, 230, 310, 390], fill=GOLD, outline=INK, width=LINE)  # the horn's curl
    d.ellipse([190, 270, 270, 350], fill=BLUE, outline=INK, width=LINE)
    d.ellipse([320, 250, 350, 280], fill=INK)  # the eye
    return img


def serket_blessing():
    """The Shelter of Serket (plan shrines-of-the-gods): her scorpion seen from above, amber, its tail curled up over
    its back."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    for sx in (-1, 1):
        for k in range(4):  # the legs
            y = 250 + 40 * k
            d.line([(256 + sx * 50, y), (256 + sx * 140, y - 20 + 10 * k), (256 + sx * 170, y + 30 + 10 * k)], fill=INK,
                   width=12)
        d.line([(256 + sx * 50, 230), (256 + sx * 130, 150), (256 + sx * 110, 80)], fill=INK, width=16)  # the arm
        d.ellipse([256 + sx * 110 - 50, 40, 256 + sx * 110 + 50, 120], fill=AMBER, outline=INK, width=LINE)  # its claw
    d.ellipse([186, 190, 326, 420], fill=AMBER, outline=INK, width=LINE)  # the body
    for k in range(4):  # the tail, segments down to the sting
        d.ellipse([226, 400 + 22 * k, 286, 450 + 22 * k], fill=AMBER, outline=INK, width=LINE)
    d.polygon([(240, 480), (272, 480), (256, 506)], fill=INK)
    return img


def drop_icon():
    """A status drop (plan curse-blessing-cards): white, the HUD tints it per effect (poison tier, resistance, Hapi)."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    d.ellipse([110, 190, 402, 482], fill=WHITE, outline=INK, width=LINE)
    d.polygon([(256, 30), (136, 270), (376, 270)], fill=WHITE)
    d.line([(256, 30), (140, 262)], fill=INK, width=LINE)
    d.line([(256, 30), (372, 262)], fill=INK, width=LINE)
    d.ellipse([112, 192, 400, 480], outline=INK, width=LINE)
    d.polygon([(256, 40), (150, 266), (370, 266)], fill=WHITE)
    d.ellipse([160, 290, 220, 400], fill=(215, 215, 215, 255))  # a shade, then the glint
    d.ellipse([170, 300, 205, 360], fill=WHITE)
    return img


def burning():
    """The player burning (plan fire-damage): a flame, red with orange and yellow tongues inside."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    outer = [(256, 20), (330, 130), (400, 200), (420, 320), (370, 430), (256, 490), (142, 430), (92, 320), (120, 230),
             (170, 270), (190, 150)]
    d.polygon(outer, fill=(214, 60, 24, 255), outline=INK, width=LINE)
    mid = [(260, 150), (330, 260), (350, 350), (300, 440), (256, 460), (190, 420), (160, 340), (200, 290), (230, 230)]
    d.polygon(mid, fill=(246, 150, 36, 255))
    core = [(256, 290), (306, 370), (290, 430), (256, 450), (216, 420), (212, 360)]
    d.polygon(core, fill=(255, 226, 110, 255))
    return img


def terrain_arrow(up):
    """A monster's terrain mood (plan monster-status-icons): a broad arrow, up and green on its home ground (drawn on
    the gold blessing card), down and red on the ground it hates (on the grey condition card)."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    pts = [(256, 40), (460, 260), (340, 260), (340, 470), (172, 470), (172, 260), (52, 260)]
    if not up:
        pts = [(x, S - y) for x, y in pts]
    d.polygon(pts, fill=GREEN if up else RED, outline=INK, width=LINE)
    return img


def terrain_native():
    return terrain_arrow(True)


def terrain_hostile():
    return terrain_arrow(False)


LION = (214, 150, 60, 255)
LION_DARK = (150, 92, 36, 255)


def lioness(d, cx, cy, sun=True):
    """Sekhmet's head from the front (plan unique-skills): a tawny lioness, round ears, a pale muzzle, a red sun disc
    over her brow."""
    if sun:
        d.ellipse([cx - 90, cy - 250, cx + 90, cy - 70], fill=RED, outline=INK, width=LINE)
    for side in (-1, 1):  # the ears
        d.ellipse([cx + side * 120 - 50, cy - 150, cx + side * 120 + 50, cy - 50], fill=LION, outline=INK, width=LINE)
        d.ellipse([cx + side * 120 - 24, cy - 124, cx + side * 120 + 24, cy - 76], fill=LION_DARK)
    d.ellipse([cx - 170, cy - 130, cx + 170, cy + 200], fill=LION, outline=INK, width=LINE)  # the head
    d.ellipse([cx - 90, cy + 40, cx + 90, cy + 190], fill=BONE, outline=INK, width=LINE)  # the muzzle
    d.polygon([(cx - 40, cy + 50), (cx + 40, cy + 50), (cx, cy + 95)], fill=INK)  # the nose
    d.line([(cx, cy + 95), (cx, cy + 130), (cx - 40, cy + 150)], fill=INK, width=LINE)
    d.line([(cx, cy + 130), (cx + 40, cy + 150)], fill=INK, width=LINE)
    for side in (-1, 1):  # the eyes, narrowed in anger
        d.polygon([(cx + side * 30, cy - 10), (cx + side * 110, cy - 40), (cx + side * 100, cy + 10)], fill=AMBER,
                  outline=INK, width=LINE)
        d.line([(cx + side * 20, cy - 40), (cx + side * 120, cy - 75)], fill=INK, width=14)  # the brow


def sekhmet_wrath():
    """The Wrath of Sekhmet lit (plan unique-skills): her head under the sun disc."""
    img = Image.new("RGBA", (S, S))
    lioness(ImageDraw.Draw(img), 256, 300)
    return img


def bes_face(d, cx, cy):
    """Bes from the front (plan unique-skills): a broad bearded face with a lion's mane, a crown of tall plumes, his
    tongue out."""
    for k in range(5):  # the plumes
        x = cx + (k - 2) * 52
        d.polygon([(x - 26, cy - 90), (x + 26, cy - 90), (x + 18, cy - 250), (x - 18, cy - 250)],
                  fill=FAIENCE if k % 2 == 0 else GOLD, outline=INK, width=LINE)
    d.ellipse([cx - 190, cy - 120, cx + 190, cy + 220], fill=LION_DARK, outline=INK, width=LINE)  # the mane, the beard
    d.rectangle([cx - 140, cy - 110, cx + 140, cy - 80], fill=GOLD, outline=INK, width=LINE)  # the band
    d.ellipse([cx - 130, cy - 90, cx + 130, cy + 150], fill=LION, outline=INK, width=LINE)  # the face
    for side in (-1, 1):
        d.ellipse([cx + side * 55 - 32, cy - 30, cx + side * 55 + 32, cy + 20], fill=WHITE, outline=INK, width=LINE)
        d.ellipse([cx + side * 55 - 12, cy - 16, cx + side * 55 + 12, cy + 8], fill=INK)
    d.ellipse([cx - 36, cy + 20, cx + 36, cy + 70], fill=LION_DARK, outline=INK, width=LINE)  # the nose
    d.chord([cx - 70, cy + 70, cx + 70, cy + 150], 0, 180, fill=INK)  # the grin
    d.polygon([(cx - 26, cy + 105), (cx + 26, cy + 105), (cx + 20, cy + 175), (cx - 20, cy + 175)], fill=RED,
              outline=INK, width=LINE)  # the tongue


def bes_charm():
    """A monster calmed by the Charm of Bes (plan unique-skills): his face."""
    img = Image.new("RGBA", (S, S))
    bes_face(ImageDraw.Draw(img), 256, 290)
    return img


def meat():
    """A joint of meat (plan hunter-onuris): the muscle low left, the shank bone up to the right with its knuckle. White
    and light grey: the HUD tints it with the meat's colour, raw or cooked, as the potions'."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    bone = [(250, 262), (392, 120)]
    d.line(bone, fill=INK, width=56)
    d.line(bone, fill=GLASS, width=56 - 2 * LINE)
    for cx, cy in ((378, 92), (420, 134)):
        d.ellipse([cx - 40, cy - 40, cx + 40, cy + 40], fill=GLASS, outline=INK, width=LINE)
    body = Image.new("RGBA", (S, S))
    b = ImageDraw.Draw(body)
    b.ellipse([56, 150, 376, 380], fill=WHITE, outline=INK, width=LINE)
    b.chord([90, 168, 356, 300], 200, 340, fill=GLASS)  # the fat cap on top
    b.arc([90, 168, 356, 300], 200, 340, fill=INK, width=LINE)
    body = body.rotate(38, resample=Image.BICUBIC, center=(216, 265))
    img.alpha_composite(body)
    return img


def stinger():
    """A scorpion's stinger (plan hunter-stingers): a plump bulb with a barb curving up and over to the left, a drop
    of venom at the tip. White and light grey: the HUD tints it with the venom's colour."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    p0, p1, p2 = (330, 340), (400, 130), (120, 110)  # a quadratic curve: base, bend, tip
    pts = []
    for k in range(25):
        t = k / 24
        x = (1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0]
        y = (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]
        dx = 2 * (1 - t) * (p1[0] - p0[0]) + 2 * t * (p2[0] - p1[0])
        dy = 2 * (1 - t) * (p1[1] - p0[1]) + 2 * t * (p2[1] - p1[1])
        n = math.hypot(dx, dy)
        pts.append((x, y, -dy / n, dx / n, 6 + 54 * (1 - t) ** 0.8))
    left = [(x + nx * w, y + ny * w) for x, y, nx, ny, w in pts]
    right = [(x - nx * w, y - ny * w) for x, y, nx, ny, w in pts]
    poly = left + right[::-1]
    d.polygon(poly, fill=INK)  # ink round, then the white inside
    inner = [(x + nx * (w - LINE), y + ny * (w - LINE)) for x, y, nx, ny, w in pts]
    inner2 = [(x - nx * (w - LINE), y - ny * (w - LINE)) for x, y, nx, ny, w in pts]
    d.polygon(inner + inner2[::-1], fill=WHITE)
    d.ellipse([330 - 92, 340 - 40, 330 + 92, 340 + 120], fill=WHITE, outline=INK, width=LINE)  # the bulb
    d.arc([330 - 60, 340 - 10, 330 + 60, 340 + 90], 200, 340, fill=GLASS, width=14)  # a sheen
    tx, ty = p2
    d.ellipse([tx - 22, ty + 22, tx + 22, ty + 76], fill=GLASS, outline=INK, width=LINE)  # a drop at the tip
    return img


def was_sceptre():
    """The lector priest's was-sceptre (plan lector-priest): a straight dark staff, the forked foot low left, at the top
    the slanted head of the Seth animal, its long snout bent to the right, its square ears up, gold bands."""
    img = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(img)
    part(d, box(-235, 165, 15), WOOD)
    for prong in (1, -1):  # the fork
        part(d, [(-225, -14 * prong), (-285, -58 * prong), (-268, -72 * prong), (-205, -16 * prong)], GOLD)
    part(d, box(-240, -205, 22), GOLD)
    head = [(150, -22), (205, -30), (232, -10), (285, 40), (268, 58), (215, 26), (150, 22)]
    part(d, head, GOLD)
    for x0 in (172, 202):  # the ears, up from the back of the head
        part(d, [(x0, -20), (x0 + 6, -78), (x0 + 24, -78), (x0 + 22, -24)], GOLD)
    disc(d, 212, -6, 7, INK)
    part(d, box(128, 152, 22), LAPIS)
    return img


CURSE_ICONS = [weakness, clumsiness, vulnerability, fatigue, disease, slowness, palsy, insanity]

# Order = atlas cell = PlayerHud::Icon; None: an empty cell. The amulets from cell 21 on (Icon::FirstAmulet), the
# curses from cell 37 on (Icon::FirstCurse), the blessings of Ptah, Amun and Serket after them (Icon::PtahBlessing),
# a monster's terrain moods, Sekhmet's wrath and a monster charmed by Bes (plan unique-skills), the meat (plan
# hunter-onuris).
ICONS = [potion, amulet, ring, daze, isis_ward, drop_icon, burning, montu_blessing,
         club, dagger, sword, khopesh, epsilon_axe, duckbill_axe, mace, spear,
         bow, composite_bow, sling, throwing_stick, javelin] + AMULET_ICONS + CURSE_ICONS + [
         ptah_blessing, amun_blessing, serket_blessing, terrain_native, terrain_hostile, sekhmet_wrath, bes_charm,
         meat, stinger, was_sceptre]

def main(path):
    atlas = Image.new("RGBA", (CELL * GRID_X, CELL * GRID_Y), (0, 0, 0, 0))
    for k, fn in enumerate(ICONS):
        if fn is None:
            continue
        cell = outlined(fn()).resize((CELL, CELL), Image.LANCZOS)
        atlas.paste(cell, ((k % GRID_X) * CELL, (k // GRID_X) * CELL))
    bleed(atlas).save(path)
    print("wrote", path)

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "media", "textures", "ui", "hud_icons.png"))
