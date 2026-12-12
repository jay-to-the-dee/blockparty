#!/usr/bin/env python3
"""Draws the Blockparty icon: Clementine's block analyzer on a dark,
macOS-style rounded square. Writes icons/blockparty.png (1024 px),
icons/blockparty-256.png, -32.png and the macOS .iconset PNGs (CMake
turns the iconset into an .icns with iconutil).

    python3 tools/make-icon.py          (needs Pillow)
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "icons"
SS = 2  # supersampling factor for smooth edges

BG_TOP = (0x1D, 0x3F, 0x63)
BG_BOTTOM = (0x0B, 0x1A, 0x2B)
TOPPER = (0x6C, 0xC4, 0xFF)
LIT_TOP = (0x3A, 0x9B, 0xE0)
LIT_BOTTOM = (0x1E, 0x6A, 0xA8)
UNLIT = (255, 255, 255, 16)
FADE = [(0x6C, 0xC4, 0xFF, 120), (0x6C, 0xC4, 0xFF, 60)]  # peaks falling away


def lerp(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def body(size, margin, radius, shadow=True):
    """The rounded square with its gradient (and a soft drop shadow)."""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    box = (margin, margin, size - margin, size - margin)
    if shadow:
        sh = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        off = size // 64
        ImageDraw.Draw(sh).rounded_rectangle(
            (box[0], box[1] + off, box[2], box[3] + off), radius, fill=(0, 0, 0, 110))
        img = Image.alpha_composite(img, sh.filter(ImageFilter.GaussianBlur(size / 80)))
    grad = Image.new("RGBA", (size, size))
    gd = ImageDraw.Draw(grad)
    for y in range(size):
        t = min(max((y - box[1]) / (box[3] - box[1]), 0), 1)
        gd.line([(0, y), (size, y)], fill=lerp(BG_TOP, BG_BOTTOM, t) + (255,))
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius, fill=255)
    img.paste(grad, (0, 0), mask)
    # A thin lighter rim along the top edge, as on Apple's own icons.
    rim = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle(box, radius, outline=(255, 255, 255, 40),
                                          width=max(1, size // 256))
    return Image.alpha_composite(img, rim), box


def blocks(img, box, heights, rows, fades, pad_frac=0.14, gap_frac=0.16):
    """Columns of 2:1 blocks, lit from the bottom up to each height."""
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    x0, y0, x1, y1 = box
    w = x1 - x0
    pad = w * pad_frac
    cols = len(heights)
    area_w = w - 2 * pad
    col_w = area_w / (cols - (cols - 1) * 0 + (cols - 1) * gap_frac)
    gap = col_w * gap_frac
    block_h = col_w / 2
    row_h = block_h + gap
    area_h = rows * row_h - gap
    top = y0 + (y1 - y0 - area_h) / 2
    for c, hgt in enumerate(heights):
        x = x0 + pad + c * (col_w + gap)
        for r in range(rows):  # r = 0 is the bottom row
            y = top + (rows - 1 - r) * row_h
            rect = (round(x), round(y), round(x + col_w), round(y + block_h))
            if r < hgt - 1:
                fill = lerp(LIT_BOTTOM, LIT_TOP, r / max(rows - 1, 1)) + (255,)
            elif r == hgt - 1:
                fill = TOPPER + (255,)
            elif c in fades and r - hgt < len(FADE) and r >= fades[c]:
                fill = FADE[min(r - fades[c], len(FADE) - 1)]
            else:
                fill = UNLIT
            d.rectangle(rect, fill=fill)
    return Image.alpha_composite(img, layer)


def full(px):
    s = px * SS
    img, box = body(s, round(s * 100 / 1024), round(s * 185 / 1024))
    heights = [7, 10, 12, 9, 6, 8, 5, 3]
    # Column -> the row its falling peak block sits on (above the bar).
    fades = {0: 8, 3: 10, 5: 9, 7: 4}
    img = blocks(img, box, heights, 12, fades)
    return img.resize((px, px), Image.LANCZOS)


def small(px):
    """Fewer, bigger blocks so the 16 and 32 px icons stay legible."""
    s = 256
    img, box = body(s, round(s * 0.06), round(s * 0.2), shadow=False)
    img = blocks(img, box, [3, 5, 4, 2], 6, {}, pad_frac=0.13, gap_frac=0.2)
    return img.resize((px, px), Image.LANCZOS)


def main():
    OUT.mkdir(exist_ok=True)
    iconset = OUT / "Blockparty.iconset"
    iconset.mkdir(exist_ok=True)
    cache = {}

    def get(px):
        if px not in cache:
            cache[px] = small(px) if px <= 32 else full(px)
        return cache[px]

    for base in (16, 32, 128, 256, 512):
        get(base).save(iconset / f"icon_{base}x{base}.png")
        get(base * 2).save(iconset / f"icon_{base}x{base}@2x.png")
    get(1024).save(OUT / "blockparty.png")
    get(256).save(OUT / "blockparty-256.png")
    get(32).save(OUT / "blockparty-32.png")
    # Windows: one .ico with every size Explorer and the taskbar ask for.
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    get(256).save(OUT / "blockparty.ico", sizes=[(n, n) for n in sizes],
                  append_images=[get(n) for n in sizes[:-1]])


if __name__ == "__main__":
    main()
