"""Synthesize the hunter's meat sounds (plan hunter-onuris, WorldSound::Eat and Sizzle).

    python3 tools/audio/meat_sounds.py [out_dir]      (default: media/sounds/)

Writes items/meat_eat.wav (meat eaten: a wet tear as the teeth go in, then three soft, squelching chews and a swallow;
not the potion's gulp) and items/meat_sizzle.wav (raw meat put over a flame: fat spitting and crackling over a hiss
that swells, then dies down). Everything is generated (no samples), so this script is the source of the sounds.
Also items/stinger_coat.wav (a stinger used, plan hunter-stingers: a short wet scrape).
Output: 16-bit PCM mono 22050 Hz, like mechanism_sounds.py, whose helpers it uses.
"""

import os
import sys
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mechanism_sounds import REPO, SR, band, env_ad, lowpass, normalize, place, t_axis  # noqa: E402

rng = np.random.default_rng(41)  # fixed seed: the same files on every run


def noise(dur):
    return rng.standard_normal(int(dur * SR))


def chew(dur=0.16):
    """One chew: a muffled, wet squelch with a soft low knock of the jaw."""
    t = t_axis(dur)
    wet = band(noise(dur), 350, 2600) * (0.5 + 0.5 * (rng.random(len(t)) > 0.55))
    wet *= np.sin(np.pi * t / dur) ** 1.5
    jaw = lowpass(noise(dur), 220) * env_ad(t, 0.004, 0.03) * 2.5
    return wet + jaw


def meat_eat():
    out = np.zeros(int(1.05 * SR))
    t = t_axis(0.18)
    tear = band(noise(0.18), 900, 5200) * env_ad(t, 0.01, 0.06)  # the teeth go in and tear
    tear *= 1 + 0.6 * np.sign(np.sin(2 * np.pi * 55 * t))
    place(out, tear, 0.0, 0.9)
    for k, at in enumerate((0.26, 0.46, 0.65)):
        place(out, chew(0.15 + 0.02 * k), at, 0.8 - 0.12 * k)
    t = t_axis(0.16)
    swallow = lowpass(noise(0.16), 400) * np.sin(np.pi * t / 0.16) ** 2  # a soft gulp down
    place(out, swallow, 0.86, 0.7)
    return normalize(out, -6)


def meat_sizzle():
    dur = 1.4
    out = np.zeros(int(dur * SR))
    t = t_axis(dur)
    swell = np.minimum(t / 0.12, 1.0) * np.exp(-np.maximum(t - 0.5, 0) / 0.45)
    hiss = band(noise(dur), 2500, 9000) * swell * 0.35
    out += hiss
    for _ in range(70):  # fat spitting: short clicks, thicker at the start
        at = rng.random() ** 1.6 * (dur - 0.05)
        c = t_axis(0.012)
        click = band(noise(0.012), 1500, 8000) * env_ad(c, 0.0005, 0.003)
        place(out, click, at, 0.4 + 0.8 * rng.random() * float(np.exp(-at / 0.6)))
    return normalize(out, -8)


def stinger_coat():
    """A stinger drawn along a blade (plan hunter-stingers, WorldSound::Coat): a short wet scrape, a rub that rises and
    falls twice, with a few sticky clicks as the venom smears."""
    dur = 0.55
    out = np.zeros(int(dur * SR))
    t = t_axis(dur)
    rub = np.abs(np.sin(np.pi * t / dur * 2.0)) ** 1.2 * np.minimum(t / 0.03, 1.0)
    scrape = band(noise(dur), 700, 4200) * rub * (0.6 + 0.4 * (rng.random(len(t)) > 0.5))
    out += scrape
    out += lowpass(noise(dur), 300) * env_ad(t, 0.01, 0.2) * 0.8  # the weight of the stinger on the steel
    for at in (0.05, 0.19, 0.3, 0.42):  # sticky, wet clicks
        c = t_axis(0.02)
        click = band(noise(0.02), 900, 3800) * env_ad(c, 0.001, 0.008)
        place(out, click, at, 0.5 + 0.3 * rng.random())
    return normalize(out, -8)


SOUNDS = {"items/meat_eat": meat_eat, "items/meat_sizzle": meat_sizzle, "items/stinger_coat": stinger_coat}


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "media", "sounds")
    for name, fn in SOUNDS.items():
        pcm = (fn() * 32767).astype("<i2")
        path = os.path.join(out_dir, name + ".wav")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with wave.open(path, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes(pcm.tobytes())
        print("wrote {} ({:.2f} s)".format(path, len(pcm) / SR))


if __name__ == "__main__":
    main()
