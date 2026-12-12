#!/usr/bin/env python3
"""Redraws Amarok 1.4's small analyzer textures at higher resolution from the
shapes measured in the originals (data/amarok/ball.png, grid.png, dot.png):
nothing is upscaled, so the edges stay sharp. Writes ball-hd.png (128 px),
grid-hd.png (256 px) and dot-hd.png (128 px) next to them.

usage: make-amarok-textures.py
"""
import os
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), "..", "data", "amarok")


def coords(size):
    # Pixel centres, in units of the original's half-width (r = 1 at the edge).
    c = (np.arange(size) + 0.5) / size * 2 - 1
    return np.meshgrid(c, c)


def ball(size=128):
    # A white disc (radius 0.94 of the 32 px original's half-width) shaded
    # 1 - 0.6 r^2 from the middle, with an antialiased edge.
    x, y = coords(size)
    r = np.hypot(x, y)
    lum = np.clip(1 - 0.6 * r ** 2, 0, 1)
    edge = 1.0 / (size / 2)  # one output pixel
    alpha = np.clip((0.94 - r) / edge + 0.5, 0, 1)
    rgba = np.dstack([lum, lum, lum, alpha])
    return Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA")


def grid(size=256):
    # White, with alpha lines on every 16th pixel boundary of the 64 px
    # original: full within half a pixel of the boundary, half a pixel
    # further out, gone two pixels away (a 1 px ramp, as in the original).
    px = (np.arange(size) + 0.5) / size * 64  # in original pixels
    d = np.abs(((px + 8) % 16) - 8)  # distance to the nearest boundary
    line = np.clip(2 - d, 0, 1)
    a = np.maximum(line[None, :], line[:, None])
    rgba = np.dstack([np.ones_like(a)] * 3 + [a])
    return Image.fromarray((rgba * 255 + 0.5).astype(np.uint8), "RGBA")


def dot(size=128):
    # A Gaussian glow: 172/255 at the centre, sigma 0.394 of the half-width.
    x, y = coords(size)
    v = 172 / 255 * np.exp(-(x ** 2 + y ** 2) / (2 * 0.394 ** 2))
    return Image.fromarray((v * 255 + 0.5).astype(np.uint8), "L").convert("RGB")


if __name__ == "__main__":
    ball().save(os.path.join(OUT, "ball-hd.png"), optimize=True)
    grid().save(os.path.join(OUT, "grid-hd.png"), optimize=True)
    dot().save(os.path.join(OUT, "dot-hd.png"), optimize=True)
