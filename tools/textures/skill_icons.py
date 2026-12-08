"""Generate the skill icon atlas media/textures/ui/skill_icons.png (RGBA, 4 cells of 128 px a row, as many rows as
needed: SKILL_ICON_ROWS).

    python3 tools/textures/skill_icons.py [out.png]

The look of the HUD icons (hud_icons.py): flat glyphs with an ink outline, drawn at 4x and downsampled. Cell 0 is the
heka mark (the ka arms: the Heka screen's tab, its points, the HUD's waiting point); from cell 1 on the skills in
SkillId order (src/level/rules/skills.h, SKILL_ICON_FIRST).
"""

import math
import os
import sys

from PIL import Image, ImageDraw

from decals import bleed
from hud_icons import (BONE, BRONZE, CARNELIAN, CELL, DARK, FAIENCE, GOLD, INK, LAPIS, LINE, METAL, S, TURQUOISE, WHITE,
                       WOOD, bes_face, lioness, outlined)

GRID = 4
WATER = (60, 130, 200, 255)
FOAM = (170, 215, 240, 255)
VENOM = (110, 200, 60, 255)
PAPYRUS = (226, 204, 150, 255)


def canvas():
    img = Image.new("RGBA", (S, S))
    return img, ImageDraw.Draw(img)


def stroke(d, pts, colour, width):
    """A line in colour with an ink edge."""
    d.line(pts, fill=INK, width=width + 2 * LINE, joint="curve")
    d.line(pts, fill=colour, width=width, joint="curve")


def arc(cx, cy, r, a0, a1, n=24):
    """Points on a circle, angles in degrees, image y down."""
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * t / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * t / n)))
            for t in range(n + 1)]


def star(d, cx, cy, r, colour, points=5):
    pts = []
    for k in range(points * 2):
        rr = r if k % 2 == 0 else r * 0.45
        a = math.pi * k / points - math.pi / 2
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    d.polygon(pts, fill=colour, outline=INK, width=LINE)


def heka():
    """The ka: two arms raised from the shoulders, gold, a lapis bar where they meet."""
    img, d = canvas()
    for side in (-1, 1):
        arm = [(256 + side * 40, 400), (256 + side * 150, 390), (256 + side * 170, 300), (256 + side * 160, 110)]
        stroke(d, arm, GOLD, 56)
        d.ellipse([256 + side * 160 - 42, 70, 256 + side * 160 + 42, 130], fill=GOLD, outline=INK, width=LINE)
    d.rectangle([186, 380, 326, 440], fill=LAPIS, outline=INK, width=LINE)
    return img


def thoth():
    """An unrolled papyrus with three lines of glyphs, Thoth's reed pen across it."""
    img, d = canvas()
    d.rectangle([110, 120, 402, 392], fill=PAPYRUS, outline=INK, width=LINE)
    for y in (110, 402):
        d.rounded_rectangle([86, y - 28, 426, y + 28], radius=28, fill=PAPYRUS, outline=INK, width=LINE)
    for row, y in enumerate((170, 240, 310)):
        for k in range(4):
            x = 150 + 60 * k + 12 * row
            shape = (row + k) % 3
            if shape == 0:
                d.ellipse([x, y, x + 34, y + 34], fill=LAPIS)
            elif shape == 1:
                d.polygon([(x, y + 34), (x + 17, y), (x + 34, y + 34)], fill=CARNELIAN)
            else:
                d.rectangle([x + 4, y + 6, x + 30, y + 30], fill=INK)
    stroke(d, [(330, 460), (470, 70)], WOOD, 26)
    return img


def dodge():
    """An arrow passing by a dodging body: the arrow, speed lines and the body's curved lean."""
    img, d = canvas()
    stroke(d, arc(330, 260, 150, 120, 240, 20), BONE, 70)
    d.ellipse([140, 60, 230, 150], fill=BONE, outline=INK, width=LINE)
    for y, x0 in ((180, 300), (250, 340), (320, 300)):
        d.line([(x0, y), (x0 + 120, y)], fill=INK, width=18)
    stroke(d, [(70, 420), (460, 420)], WOOD, 22)
    d.polygon([(470, 420), (400, 380), (410, 420), (400, 460)], fill=METAL, outline=INK, width=LINE)
    d.polygon([(70, 420), (40, 385), (110, 400), (110, 440), (40, 455)], fill=CARNELIAN, outline=INK, width=LINE)
    return img


def power_hit():
    """A fist on a carnelian burst."""
    img, d = canvas()
    burst = []
    for k in range(24):
        r = 230 if k % 2 == 0 else 140
        a = math.pi * k / 12
        burst.append((256 + r * math.cos(a), 256 + r * math.sin(a)))
    d.polygon(burst, fill=CARNELIAN, outline=INK, width=LINE)
    d.rounded_rectangle([150, 180, 362, 360], radius=50, fill=BONE, outline=INK, width=LINE)
    for k in range(3):
        x = 203 + 53 * k
        d.line([(x, 180), (x, 260)], fill=INK, width=LINE)
    d.rounded_rectangle([130, 270, 250, 340], radius=30, fill=BONE, outline=INK, width=LINE)  # the thumb
    d.rectangle([190, 360, 322, 440], fill=BRONZE, outline=INK, width=LINE)  # the bracer
    return img


def eye_of_horus():
    """The eye of Horus with an arrow flying out to the right."""
    img, d = canvas()
    stroke(d, [(200, 330), (180, 450)], LAPIS, 30)
    spiral = [(270 + (10 + 5 * t) * math.cos(t / 2.4), 400 + (10 + 5 * t) * math.sin(t / 2.4)) for t in range(14, -1, -1)]
    stroke(d, [(250, 330)] + spiral, LAPIS, 30)
    d.polygon([(70, 250), (170, 180), (300, 180), (370, 250), (280, 320), (150, 320)], fill=WHITE, outline=INK,
              width=LINE)
    d.ellipse([175, 190, 285, 300], fill=LAPIS, outline=INK, width=LINE)
    stroke(d, [(60, 140), (360, 140)], LAPIS, 28)
    stroke(d, [(330, 250), (470, 250)], WOOD, 18)
    d.polygon([(490, 250), (440, 220), (450, 250), (440, 280)], fill=METAL, outline=INK, width=LINE)
    return img


def hapi():
    """Three waves of the Nile with a papyrus umbel growing out of them."""
    img, d = canvas()
    stroke(d, [(256, 300), (256, 120)], FAIENCE, 30)
    fan = [(256, 130)] + arc(256, 130, 110, 200, 340, 12)
    d.polygon(fan, fill=FAIENCE, outline=INK, width=LINE)
    for k, y in enumerate((300, 360, 420)):
        wave = [(60 + 6 * t, y + 26 * math.sin(t / 8 + k)) for t in range(66)]
        stroke(d, wave, WATER if k % 2 == 0 else FOAM, 34)
    return img


def serket():
    """A scorpion's tail curled over a venom drop that is crossed out."""
    img, d = canvas()
    d.polygon([(330, 190), (276, 320), (384, 320)], fill=VENOM)
    d.ellipse([272, 270, 388, 400], fill=VENOM, outline=INK, width=LINE)
    d.line([(330, 190), (274, 324)], fill=INK, width=LINE)
    d.line([(330, 190), (386, 324)], fill=INK, width=LINE)
    d.polygon([(330, 200), (282, 318), (378, 318)], fill=VENOM)
    tail = [(90, 440), (110, 340), (150, 250), (210, 170), (290, 120), (360, 120)]
    for k, (x, y) in enumerate(tail):
        r = 44 - 4 * k
        d.ellipse([x - r, y - r, x + r, y + r], fill=GOLD, outline=INK, width=LINE)
    d.polygon([(390, 110), (450, 150), (400, 160)], fill=CARNELIAN, outline=INK, width=LINE)
    stroke(d, [(250, 430), (420, 230)], CARNELIAN, 26)
    return img


def isis():
    """Isis's spread wings in lapis and turquoise round a gold sun."""
    img, d = canvas()
    for side in (-1, 1):
        for k, colour in enumerate((LAPIS, TURQUOISE, LAPIS)):
            y = 230 + 50 * k
            reach = 220 - 30 * k
            feather = [(256 + side * 50, y - 20), (256 + side * reach, y - 70 + 20 * k), (256 + side * (reach - 20), y + 30),
                       (256 + side * 50, y + 40)]
            d.polygon(feather, fill=colour, outline=INK, width=LINE)
    d.ellipse([196, 150, 316, 270], fill=GOLD, outline=INK, width=LINE)
    d.rectangle([226, 260, 286, 420], fill=DARK, outline=INK, width=LINE)
    return img


def flaming_arrows():
    """An arrow flying right with a flame on its tip."""
    img, d = canvas()
    flame = [(300, 270), (320, 190), (380, 110), (370, 200), (430, 150), (440, 260), (470, 330), (400, 380), (330, 360)]
    d.polygon(flame, fill=CARNELIAN, outline=INK, width=LINE)
    inner = [(340, 300), (370, 250), (410, 230), (420, 300), (390, 340), (350, 335)]
    d.polygon(inner, fill=GOLD, outline=INK, width=LINE)
    stroke(d, [(50, 330), (400, 330)], WOOD, 22)
    d.polygon([(470, 330), (390, 285), (405, 330), (390, 375)], fill=METAL, outline=INK, width=LINE)
    d.polygon([(50, 330), (20, 290), (95, 305), (95, 355), (20, 370)], fill=BONE, outline=INK, width=LINE)
    return img


def ka_of_osiris():
    """An ankh in faience over a carnelian heart: life, more of it."""
    img, d = canvas()
    d.ellipse([140, 300, 372, 470], fill=CARNELIAN, outline=INK, width=LINE)
    d.ellipse([176, 50, 336, 230], fill=None, outline=INK, width=50 + 2 * LINE)
    d.ellipse([176, 50, 336, 230], fill=None, outline=FAIENCE, width=50)
    d.rectangle([90, 220, 422, 280], fill=FAIENCE, outline=INK, width=LINE)
    d.rectangle([226, 220, 286, 470], fill=FAIENCE, outline=INK, width=LINE)
    return img


def strength_of_montu():
    """Montu's khopesh, the sickle sword of war, under his sun disc with two plumes."""
    img, d = canvas()
    for side in (-1, 1):
        d.polygon([(256 + side * 20, 120), (256 + side * 70, 20), (256 + side * 90, 120)], fill=WHITE, outline=INK,
                  width=LINE)
    d.ellipse([196, 90, 316, 210], fill=GOLD, outline=INK, width=LINE)
    stroke(d, arc(300, 300, 110, 190, 360, 20), METAL, 54)
    stroke(d, [(190, 300), (80, 460)], WOOD, 40)
    d.rectangle([170, 280, 210, 320], fill=BRONZE, outline=INK, width=LINE)
    return img


def djed_of_ptah():
    """Ptah's djed pillar, the backbone of Osiris: a column under four bars."""
    img, d = canvas()
    d.rectangle([206, 150, 306, 470], fill=GOLD, outline=INK, width=LINE)
    for k in range(4):
        y = 60 + 50 * k
        d.rectangle([126, y, 386, y + 34], fill=LAPIS if k % 2 == 0 else TURQUOISE, outline=INK, width=LINE)
    d.rectangle([150, 450, 362, 490], fill=BRONZE, outline=INK, width=LINE)
    return img


def breath_of_shu():
    """Shu's ostrich feather in the wind."""
    img, d = canvas()
    for y, x0 in ((150, 330), (250, 370), (350, 330)):
        stroke(d, [(x0, y), (x0 + 80, y - 10), (x0 + 130, y + 10)], FOAM, 16)
    vane = [(150, 470), (110, 360), (110, 220), (150, 90), (210, 40), (250, 120), (260, 260), (230, 380), (170, 470)]
    d.polygon(vane, fill=WHITE, outline=INK, width=LINE)
    stroke(d, [(160, 480), (180, 300), (215, 80)], BONE, 12)
    return img


def speed_of_mafdet():
    """A sandal on the run: Mafdet's cheetah spots on the strap, speed lines behind it."""
    img, d = canvas()
    for y, x0 in ((230, 30), (300, 60), (370, 30)):
        d.line([(x0, y), (x0 + 120, y)], fill=INK, width=18)
    d.rounded_rectangle([170, 330, 480, 410], radius=40, fill=WOOD, outline=INK, width=LINE)
    d.polygon([(220, 340), (290, 160), (390, 170), (420, 340)], fill=GOLD, outline=INK, width=LINE)
    for x, y in ((290, 230), (350, 220), (320, 290), (380, 290)):
        d.ellipse([x - 16, y - 14, x + 16, y + 14], fill=DARK)
    return img


def wisdom_of_seshat():
    """Seshat's emblem: a seven-pointed star on a stalk under an arch."""
    img, d = canvas()
    stroke(d, arc(256, 170, 150, 200, 340, 20), DARK, 30)
    stroke(d, [(256, 280), (256, 480)], DARK, 24)
    star(d, 256, 250, 120, TURQUOISE, points=7)
    d.ellipse([226, 220, 286, 280], fill=GOLD, outline=INK, width=LINE)
    return img


def disarm_trap():
    """A chest whose red trap thread a knife has cut."""
    img, d = canvas()
    d.rectangle([90, 250, 422, 450], fill=WOOD, outline=INK, width=LINE)
    d.rounded_rectangle([80, 170, 432, 260], radius=30, fill=WOOD, outline=INK, width=LINE)
    d.rectangle([230, 230, 282, 300], fill=BRONZE, outline=INK, width=LINE)
    stroke(d, [(60, 120), (200, 200)], CARNELIAN, 14)
    stroke(d, [(300, 200), (450, 120)], CARNELIAN, 14)
    stroke(d, [(250, 60), (250, 170)], METAL, 34)
    stroke(d, [(250, 20), (250, 60)], BRONZE, 30)
    return img


def quiver_of_neith():
    """Neith's sign: a quiver with two crossed arrows."""
    img, d = canvas()
    stroke(d, [(130, 90), (380, 330)], WOOD, 16)
    stroke(d, [(382, 90), (132, 330)], WOOD, 16)
    for tip, tail in (((380, 330), (130, 90)), ((132, 330), (382, 90))):
        d.ellipse([tip[0] - 22, tip[1] - 22, tip[0] + 22, tip[1] + 22], fill=METAL, outline=INK, width=LINE)
        d.ellipse([tail[0] - 20, tail[1] - 20, tail[0] + 20, tail[1] + 20], fill=TURQUOISE, outline=INK, width=LINE)
    d.polygon([(170, 250), (342, 250), (320, 480), (192, 480)], fill=BRONZE, outline=INK, width=LINE)
    d.rectangle([160, 230, 352, 270], fill=GOLD, outline=INK, width=LINE)
    return img


def bleed_skill():
    """A curved blade with three drops of blood falling from its edge."""
    img, d = canvas()
    d.polygon([(110, 60), (330, 150), (400, 300), (330, 290), (250, 180), (110, 110)], fill=METAL, outline=INK, width=LINE)
    d.rectangle([330, 280, 440, 330], fill=GOLD, outline=INK, width=LINE)
    d.rounded_rectangle([385, 320, 425, 470], radius=14, fill=WOOD, outline=INK, width=LINE)
    for x, y, r in ((170, 260, 34), (250, 360, 26), (130, 400, 20)):
        d.polygon([(x, y - r * 1.8), (x - r, y), (x + r, y)], fill=CARNELIAN, outline=INK, width=LINE)
        d.ellipse([x - r, y - r, x + r, y + r], fill=CARNELIAN, outline=INK, width=LINE)
        d.polygon([(x - r + 3, y - 2), (x + r - 3, y - 2), (x, y - r * 1.7)], fill=CARNELIAN)
    return img


def sharp_arrows():
    """An arrow flying right with a big keen head and a slash mark across it."""
    img, d = canvas()
    stroke(d, [(40, 300), (340, 300)], WOOD, 22)
    d.polygon([(480, 300), (330, 215), (360, 300), (330, 385)], fill=METAL, outline=INK, width=LINE)
    d.polygon([(40, 300), (10, 260), (85, 275), (85, 325), (10, 340)], fill=BONE, outline=INK, width=LINE)
    stroke(d, [(180, 120), (300, 200)], CARNELIAN, 20)
    stroke(d, [(220, 90), (340, 170)], CARNELIAN, 14)
    return img


def poison_arrows():
    """An arrow flying right with a green tip and a drop of venom falling from it."""
    img, d = canvas()
    stroke(d, [(40, 250), (340, 250)], WOOD, 22)
    d.polygon([(480, 250), (330, 175), (360, 250), (330, 325)], fill=VENOM, outline=INK, width=LINE)
    d.polygon([(40, 250), (10, 210), (85, 225), (85, 275), (10, 290)], fill=BONE, outline=INK, width=LINE)
    for x, y, r in ((400, 360, 34), (350, 450, 22)):
        d.polygon([(x, y - r * 1.8), (x - r, y), (x + r, y)], fill=VENOM, outline=INK, width=LINE)
        d.ellipse([x - r, y - r, x + r, y + r], fill=VENOM, outline=INK, width=LINE)
        d.polygon([(x - r + 3, y - 2), (x + r - 3, y - 2), (x, y - r * 1.7)], fill=VENOM)
    return img


def poison_blade():
    """A curved blade with three drops of venom on its edge."""
    img, d = canvas()
    d.polygon([(110, 60), (330, 150), (400, 300), (330, 290), (250, 180), (110, 110)], fill=METAL, outline=INK, width=LINE)
    d.rectangle([330, 280, 440, 330], fill=GOLD, outline=INK, width=LINE)
    d.rounded_rectangle([385, 320, 425, 470], radius=14, fill=WOOD, outline=INK, width=LINE)
    for x, y, r in ((170, 260, 34), (250, 360, 26), (130, 400, 20)):
        d.polygon([(x, y - r * 1.8), (x - r, y), (x + r, y)], fill=VENOM, outline=INK, width=LINE)
        d.ellipse([x - r, y - r, x + r, y + r], fill=VENOM, outline=INK, width=LINE)
        d.polygon([(x - r + 3, y - 2), (x + r - 3, y - 2), (x, y - r * 1.7)], fill=VENOM)
    return img


def touch_of_imhotep():
    """An open hand in bone, a carnelian heart in its palm, and a faience ankh above it: the healing touch."""
    img, d = canvas()
    d.rounded_rectangle([130, 250, 382, 470], radius=50, fill=BONE, outline=INK, width=LINE)
    for x in (150, 205, 260, 315):
        d.rounded_rectangle([x, 130, x + 48, 290], radius=22, fill=BONE, outline=INK, width=LINE)
    d.rounded_rectangle([60, 290, 140, 410], radius=34, fill=BONE, outline=INK, width=LINE)
    d.ellipse([186, 300, 326, 420], fill=CARNELIAN, outline=INK, width=LINE)
    d.polygon([(186, 350), (326, 350), (256, 450)], fill=CARNELIAN, outline=INK, width=LINE)
    d.ellipse([186, 330, 326, 420], fill=CARNELIAN)
    d.ellipse([226, 20, 286, 100], fill=None, outline=INK, width=22 + 2 * LINE)
    d.ellipse([226, 20, 286, 100], fill=None, outline=FAIENCE, width=22)
    return img


def wrath_of_sekhmet():
    """The guard's own (plan unique-skills): Sekhmet's head under the sun disc, three claw marks across it."""
    img, d = canvas()
    lioness(d, 256, 300)
    for k in range(3):
        x = 300 + 50 * k
        stroke(d, [(x, 250), (x - 120, 480)], CARNELIAN, 18)
    return img


def charm_of_bes():
    """The guide's own (plan unique-skills): Bes's face, a scorpion asleep at his chin."""
    img, d = canvas()
    bes_face(d, 256, 270)
    for k in range(3):  # the scorpion's curled tail, at rest
        d.ellipse([330 + 22 * k, 440 - 16 * k, 372 + 22 * k, 482 - 16 * k], fill=BRONZE, outline=INK, width=LINE)
    d.ellipse([140, 440, 340, 500], fill=BRONZE, outline=INK, width=LINE)
    return img


MEAT = (180, 52, 44, 255)
FAT = (236, 222, 200, 255)


def hunt_of_onuris():
    """The hunter's own (plan hunter-onuris): Onuris's crown of four tall plumes, his spear across a joint of meat."""
    img, d = canvas()
    for k in range(4):  # the four plumes, fanned a little
        x = 150 + 50 * k
        tilt = (k - 1.5) * 14
        d.polygon([(x - 18, 200), (x + 18, 200), (x + 16 + tilt, 40), (x - 10 + tilt, 30)], fill=WHITE, outline=INK,
                  width=LINE)
    d.rectangle([128, 190, 384, 226], fill=GOLD, outline=INK, width=LINE)  # the headband
    stroke(d, [(250, 380), (430, 470)], BONE, 30)  # the joint's bone and knuckle
    d.ellipse([410, 440, 470, 500], fill=BONE, outline=INK, width=LINE)
    d.ellipse([70, 280, 320, 470], fill=MEAT, outline=INK, width=LINE)
    d.chord([90, 290, 300, 400], 190, 350, fill=FAT, outline=INK, width=LINE)
    stroke(d, [(60, 500), (440, 250)], WOOD, 20)  # the spear through
    d.polygon([(500, 210), (420, 230), (440, 252), (452, 278)], fill=METAL, outline=INK, width=LINE)
    return img


def horns_of_khnum():
    """Plans skill-stun, skill-knockback (one skill): Khnum's ram head from the front, a bronze horn curled at each side: the butt that knocks
    a foe back."""
    img, d = canvas()
    for side in (-1, 1):  # from the crown up and over, out and down, curling in
        cx, cy = 256 + side * 130, 230
        pts = []
        for t in range(0, 41):
            a = math.radians(210 + 8.5 * t)
            r = 100 - 1.9 * t
            pts.append((cx + side * r * math.cos(a), cy + r * math.sin(a)))
        stroke(d, pts, BRONZE, 40)
    d.polygon([(176, 150), (336, 150), (312, 360), (256, 470), (200, 360)], fill=BONE, outline=INK, width=LINE)
    d.polygon([(224, 410), (288, 410), (256, 478)], fill=DARK, outline=INK, width=LINE)  # the muzzle
    for x in (214, 298):
        d.ellipse([x - 18, 240, x + 18, 276], fill=GOLD, outline=INK, width=LINE)  # the eyes
    stroke(d, [(256, 160), (256, 220)], FAIENCE, 14)  # the blaze on the brow
    return img


def hands_of_ptah():
    """Plan skill-crafting: Ptah's potter's wheel in faience, two bone hands shaping a gold ring above it."""
    img, d = canvas()
    d.ellipse([86, 380, 426, 470], fill=FAIENCE, outline=INK, width=LINE)  # the wheel
    d.rectangle([236, 300, 276, 400], fill=WOOD, outline=INK, width=LINE)  # its spindle
    d.ellipse([176, 120, 336, 280], fill=None, outline=INK, width=44 + 2 * LINE)
    d.ellipse([176, 120, 336, 280], fill=None, outline=GOLD, width=44)  # the ring
    for side in (-1, 1):  # the hands, fingers towards the ring
        x0 = 256 + side * 190
        d.rounded_rectangle([min(x0, x0 - side * 90), 150, max(x0, x0 - side * 90), 330], radius=36, fill=BONE,
                            outline=INK, width=LINE)
        for k in range(3):
            y = 160 + 52 * k
            x1 = x0 - side * 90
            d.rounded_rectangle([min(x1, x1 - side * 60), y, max(x1, x1 - side * 60), y + 42], radius=18, fill=BONE,
                                outline=INK, width=LINE)
    return img


# Order = atlas cell: the heka mark, then SkillId order.
ICONS = [heka, horns_of_khnum, thoth, dodge, power_hit, eye_of_horus, hapi, serket, isis, flaming_arrows, ka_of_osiris,
         strength_of_montu, djed_of_ptah, breath_of_shu, speed_of_mafdet, wisdom_of_seshat, disarm_trap,
         quiver_of_neith, bleed_skill, sharp_arrows, poison_arrows, poison_blade, touch_of_imhotep, wrath_of_sekhmet,
         charm_of_bes, hunt_of_onuris, hands_of_ptah]
ROWS = (len(ICONS) + GRID - 1) // GRID


def main(path):
    atlas = Image.new("RGBA", (CELL * GRID, CELL * ROWS), (0, 0, 0, 0))
    for k, fn in enumerate(ICONS):
        cell = outlined(fn()).resize((CELL, CELL), Image.LANCZOS)
        atlas.paste(cell, ((k % GRID) * CELL, (k // GRID) * CELL))
    bleed(atlas).save(path)
    print("wrote", path)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "media", "textures", "ui", "skill_icons.png"))
