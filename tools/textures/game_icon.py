"""Generate the game icon media/textures/ui/icon.png (plan game-icon): RGBA 128 x 128, set on the window by
Window::open (src/game/window.cpp).

    python3 tools/textures/game_icon.py [out.png]

A gold ankh with an ink outline on a lapis tile (the menu's lapis buttons, docs/ui.md: LAPIS to LAPIS_DARK, a GOLD
frame, a GOLD_DIM inner line), a warm torch glow behind the ankh. Drawn at 4x and downsampled; the shapes are bold so
it still reads at 32 px in a task bar.
"""

import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

SIZE = 128
K = 4  # drawing scale
S = SIZE * K


def rgb(c):
    """docs/ui.md colours (0..1 floats, src/render/ui_draw.h) to 0..255."""
    return tuple(round(v * 255) for v in c)


GOLD = rgb((0.95, 0.76, 0.38))
GOLD_DIM = rgb((0.62, 0.47, 0.22))
GOLD_DEEP = (176, 118, 34)
LAPIS = rgb((0.12, 0.27, 0.58))
LAPIS_DARK = rgb((0.05, 0.12, 0.30))
INK = (40, 28, 18)
GLOW = (255, 170, 70)

MARGIN = 4 * K  # transparent edge round the tile
RADIUS = 22 * K  # the tile's corners
FRAME = 6 * K  # gold frame width
OUTLINE = 3 * K  # ink round the ankh


def tile_mask():
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).rounded_rectangle([MARGIN, MARGIN, S - 1 - MARGIN, S - 1 - MARGIN], RADIUS, fill=255)
    return m


def gradient(top, bottom):
    """A vertical gradient, top colour to bottom colour."""
    col = Image.new("RGB", (1, S))
    for y in range(S):
        t = y / (S - 1)
        col.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)))
    return col.resize((S, S))


def ankh_mask():
    """The ankh's shape: an oval loop on a cross bar over a flared stem."""
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    cx = S // 2
    # The loop: an outer oval with the inner one cut out.
    lw = 9 * K
    top, bottom, half = 12 * K, 58 * K, 19 * K
    d.ellipse([cx - half, top, cx + half, bottom], fill=255)
    d.ellipse([cx - half + lw, top + lw, cx + half - lw, bottom - lw], fill=0)
    # The cross bar, its ends flared.
    bar_y0, bar_y1 = 55 * K, 65 * K
    d.polygon([(cx - 36 * K, bar_y0 - 4 * K), (cx + 36 * K, bar_y0 - 4 * K), (cx + 36 * K, bar_y1 + 4 * K),
               (cx - 36 * K, bar_y1 + 4 * K)], fill=0)
    d.polygon([(cx - 36 * K, bar_y0 - 3 * K), (cx - 18 * K, bar_y0), (cx + 18 * K, bar_y0), (cx + 36 * K, bar_y0 - 3 * K),
               (cx + 36 * K, bar_y1 + 3 * K), (cx + 18 * K, bar_y1), (cx - 18 * K, bar_y1), (cx - 36 * K, bar_y1 + 3 * K)],
              fill=255)
    # The stem, flaring down.
    d.polygon([(cx - 6 * K, bar_y1 - 2 * K), (cx + 6 * K, bar_y1 - 2 * K), (cx + 13 * K, 114 * K),
               (cx - 13 * K, 114 * K)], fill=255)
    return m


def icon():
    mask = tile_mask()
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    img.paste(gradient(LAPIS, LAPIS_DARK), (0, 0), mask)

    # A warm torch glow behind the ankh.
    glow = Image.new("L", (S, S), 0)
    ImageDraw.Draw(glow).ellipse([S * 0.18, S * 0.12, S * 0.82, S * 0.88], fill=150)
    glow = ImageChops.multiply(glow.filter(ImageFilter.GaussianBlur(14 * K)), mask)
    img.paste(Image.new("RGBA", (S, S), GLOW + (255,)), (0, 0), glow)

    # The gold frame and the dim inner line.
    d = ImageDraw.Draw(img)
    box = [MARGIN + FRAME // 2, MARGIN + FRAME // 2, S - 1 - MARGIN - FRAME // 2, S - 1 - MARGIN - FRAME // 2]
    d.rounded_rectangle(box, RADIUS - FRAME // 2, outline=GOLD + (255,), width=FRAME)
    inner = FRAME + 3 * K
    d.rounded_rectangle([MARGIN + inner, MARGIN + inner, S - 1 - MARGIN - inner, S - 1 - MARGIN - inner],
                        RADIUS - inner, outline=GOLD_DIM + (255,), width=K)

    # The ankh: an ink outline, then gold shaded from light (top left) to deep (bottom right).
    ankh = ankh_mask()
    ink = ankh.filter(ImageFilter.MaxFilter(2 * OUTLINE + 1)).filter(ImageFilter.GaussianBlur(K / 2))
    img.paste(Image.new("RGBA", (S, S), INK + (255,)), (0, 0), ink)
    shade = Image.linear_gradient("L").rotate(45, expand=False).resize((S, S))
    gold = Image.composite(Image.new("RGB", (S, S), GOLD_DEEP), Image.new("RGB", (S, S), GOLD), shade)
    img.paste(gold, (0, 0), ankh)

    return img.resize((SIZE, SIZE), Image.LANCZOS)


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "media", "textures", "ui", "icon.png")
    icon().save(out)
    print(out)


if __name__ == "__main__":
    main()
