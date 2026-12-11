#!/usr/bin/env python3
"""Redraws Amarok 1.4's swirl textures (wirl1.png, wirl2.png) at high
resolution, the way they look to have been made: many painted streaks
radiating from the centre, then a whirl that turns them into spiral arms.
Nothing is upscaled; the originals only set the palette, the overall
brightness by radius and the alpha falloff.

usage: make-swirls.py <size> <out_dir>
"""
import sys
import numpy as np
from PIL import Image

PALETTES = {
    # (colour, weight): the streak colours picked from the originals.
    "wirl1": [((255, 168, 0), 4), ((255, 214, 30), 3), ((240, 120, 0), 1.5),
              ((205, 205, 205), 3), ((150, 150, 150), 2), ((255, 255, 255), 1),
              ((110, 60, 30), 0.8), ((70, 70, 70), 1.5), ((0, 0, 0), 2.2)],
    "wirl2": [((0, 230, 140), 4), ((40, 240, 230), 3), ((0, 160, 90), 1.5),
              ((205, 210, 210), 3), ((150, 155, 155), 2), ((255, 255, 255), 1),
              ((20, 80, 60), 0.8), ((70, 75, 75), 1.5), ((0, 0, 0), 2.2)],
}

def radial_profile(orig, n=64):
    """Mean alpha and brightness of the original by radius (0..1)."""
    a = np.asarray(Image.open(orig).convert("RGBA")).astype(np.float32) / 255
    h, w = a.shape[:2]
    y, x = np.mgrid[:h, :w]
    r = np.hypot(x - (w - 1) / 2, y - (h - 1) / 2) / (w / 2)
    bins = np.minimum((r * n).astype(int), int(n * 1.5))
    al = np.bincount(bins.ravel(), a[..., 3].ravel()) / np.maximum(np.bincount(bins.ravel()), 1)
    return al

def make(name, size, seed, orig):
    rng = np.random.default_rng(seed)
    cols = np.array([c for c, _ in PALETTES[name]], np.float32) / 255
    wts = np.array([w for _, w in PALETTES[name]], np.float32); wts /= wts.sum()

    half = size / 2
    y, x = np.mgrid[:size, :size].astype(np.float32)
    u, v = (x - half + 0.5) / half, (y - half + 0.5) / half
    r = np.hypot(u, v)
    th = np.arctan2(v, u)
    # The whirl (as GIMP's "Whirl and Pinch"): turn by more nearer the middle.
    whirl = np.radians(170) * np.clip(1 - r / 1.3, 0, 1) ** 1.6
    ths = th + whirl

    acc = np.zeros((size, size, 3), np.float32)
    cover = np.zeros((size, size), np.float32)
    # Streaks: broad soft ones first, then finer and brighter strands, which
    # the 128 px originals could only hint at.
    layers = [(26, 0.42, 0.18, 0.9), (70, 0.13, 0.05, 1.0), (120, 0.035, 0.012, 1.0), (40, 0.010, 0.004, 0.7)]
    for count, wmax, wmin, gain in layers:
        for _ in range(count):
            a0 = rng.uniform(-np.pi, np.pi)
            wd = rng.uniform(wmin, wmax)
            r0 = rng.uniform(0.0, 0.6) ** 2.5; r1 = min(1.3, r0 + rng.uniform(0.3, 1.0))
            col = cols[rng.choice(len(cols), p=wts)]
            bright = rng.uniform(0.55, 1.0) * gain
            bend = rng.uniform(-0.9, 0.9) * min(1.0, wd / 0.05)
            wob = rng.uniform(0, 0.25) * np.sin(r * rng.uniform(3, 9) + rng.uniform(0, 6.28))
            # Each stroke runs along a line that misses the centre by `off`,
            # so they don't all meet in one point.
            off = rng.uniform(-0.16, 0.16)
            tang = np.arcsin(np.clip(off / np.maximum(r, 1e-3), -1, 1))
            d = np.angle(np.exp(1j * (ths - a0 - tang - bend * r - wob)))  # wrapped angular distance
            d = np.where(r > abs(off), d, np.pi)
            # Narrower towards the middle so arms don't smear at the centre.
            wr = wd * (0.7 + 0.3 * np.clip(r, 0, 1))
            m = np.abs(d) < 3 * wr
            if not m.any():
                continue
            rr = r[m]
            wm = wr[m]
            across = np.exp(-(d[m] / wm) ** 2)
            along = np.clip((rr - r0) / 0.12, 0, 1) * np.clip((r1 - rr) / 0.2, 0, 1)
            # Brush texture along the stroke.
            ph = rng.uniform(0, 6.28, 3)
            tex = 0.75 + 0.25 * np.sin(rr * 23 + ph[0]) * np.sin(rr * 57 + ph[1])
            k = across * along * tex * bright
            # A lighter core: the metallic sheen of the originals.
            core = np.exp(-(d[m] / (wm * 0.3)) ** 2) * along * 0.35 * bright
            c = acc[m]
            k = np.clip(k * 1.4, 0, 1)
            c = c * (1 - k[:, None]) + col[None, :] * k[:, None] + core[:, None] * col[None, :] ** 0.3
            acc[m] = c
            cover[m] = np.maximum(cover[m], k)

    # Darker towards the rim, as in the originals.
    acc *= np.clip(1.25 - 0.35 * r, 0, 1)[..., None]
    rgb = np.clip(acc, 0, 1)

    prof = radial_profile(orig)
    n = 64
    ri = np.clip(r * n, 0, len(prof) - 1.001)
    i0 = ri.astype(int)
    alpha = prof[i0] * (1 - (ri - i0)) + prof[np.minimum(i0 + 1, len(prof) - 1)] * (ri - i0)
    alpha = np.clip(alpha * (0.75 + 0.35 * np.clip(cover, 0, 1)), 0, 1)

    out = np.dstack([rgb, alpha])
    return Image.fromarray((out * 255 + 0.5).astype(np.uint8), "RGBA")

if __name__ == "__main__":
    size, out = int(sys.argv[1]), sys.argv[2]
    import os
    src = os.path.join(os.path.dirname(__file__), "..", "data", "amarok")
    for name, seed in (("wirl1", 14), ("wirl2", 22)):
        make(name, size, seed, os.path.join(src, name + ".png")).save(
            os.path.join(out, f"{name}-redrawn.png"), optimize=True)
