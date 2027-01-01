#!/usr/bin/env python3
# AI-generated (Claude Code). Start of AI-generated text.
"""Make the provisional Mix Two brand images from res/images/mixtwo_logo_light.svg.

The images are PROVISIONAL: a plain word mark and a simple square icon, made
from the Mix Two About logo, until the owner supplies final art. They replace
the Mixxx logo in the installers, the program file and the Linux menu.

Usage: python tools/mixtwo_brand_images.py   (needs Pillow)

Writes:
  res/images/icons/scalable/apps/mixtwo.svg       square icon (vector)
  res/images/icons/<N>x<N>/apps/mixtwo.png         square icon, N = 32..512
  res/images/icons/ic_mixtwo.ico                   program and installer icon
  res/images/mixtwo_install_logo.bmp               CPack package icon
  packaging/wix/images/mixtwo_banner.bmp           WiX banner, 493 x 58
  packaging/wix/images/mixtwo_dialog.bmp           WiX dialog, 493 x 312
"""

import os
import re
import sys

from PIL import Image, ImageChops, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "res", "images", "mixtwo_logo_light.svg")
LIGHT = (0xE6, 0xEE, 0xF0)
DARK = (0x1D, 0x20, 0x24)
WHITE = (0xFF, 0xFF, 0xFF)
SUPERSAMPLE = 4
CURVE_STEPS = 12
# Path units: the round emblem is left of this x, the letters are right of it.
EMBLEM_MAX_X = 340.0


def read_logo():
    text = open(SOURCE, encoding="utf-8").read()
    m = re.search(r'transform="translate\(([-\d.]+) ([-\d.]+)\) scale\(([-\d.]+)\)"', text)
    d = re.search(r'\sd="([^"]+)"', text).group(1)
    return text, (float(m.group(1)), float(m.group(2)), float(m.group(3))), d


def subpaths(d):
    """Absolute M/L/H/V/C/Z only (what the logo uses). Returns point lists."""
    tokens = re.findall(r"[A-Za-z]|-?\d*\.?\d+(?:e-?\d+)?", d)
    paths, cur, i, cmd = [], [], 0, None
    x = y = 0.0

    def num():
        nonlocal i
        v = float(tokens[i])
        i += 1
        return v

    while i < len(tokens):
        if tokens[i].isalpha():
            cmd = tokens[i]
            i += 1
            if cmd in "Zz":
                if cur:
                    paths.append(cur)
                cur = []
                continue
        if cmd == "M":
            if cur:
                paths.append(cur)
            x, y = num(), num()
            cur = [(x, y)]
            cmd = "L"
        elif cmd == "L":
            x, y = num(), num()
            cur.append((x, y))
        elif cmd == "H":
            x = num()
            cur.append((x, y))
        elif cmd == "V":
            y = num()
            cur.append((x, y))
        elif cmd == "C":
            x1, y1, x2, y2, x3, y3 = (num() for _ in range(6))
            for s in range(1, CURVE_STEPS + 1):
                t = s / CURVE_STEPS
                u = 1 - t
                cur.append((
                    u**3 * x + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t**3 * x3,
                    u**3 * y + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t**3 * y3))
            x, y = x3, y3
        else:
            sys.exit("unsupported path command %r" % cmd)
    if cur:
        paths.append(cur)
    return paths


def bbox(points):
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return min(xs), min(ys), max(xs), max(ys)


def render(paths, box, size, color, background):
    """Draws the paths (path units) so that `box` fills `size`, even-odd fill."""
    w, h = size
    x0, y0, x1, y1 = box
    sx = w * SUPERSAMPLE / (x1 - x0)
    sy = h * SUPERSAMPLE / (y1 - y0)
    mask = Image.new("1", (w * SUPERSAMPLE, h * SUPERSAMPLE), 0)
    for path in paths:
        layer = Image.new("1", mask.size, 0)
        ImageDraw.Draw(layer).polygon([((px - x0) * sx, (py - y0) * sy) for px, py in path], fill=1)
        mask = ImageChops.logical_xor(mask, layer)
    alpha = mask.convert("L").resize((w, h), Image.LANCZOS)
    image = Image.new("RGB", (w, h), background)
    image.paste(Image.new("RGB", (w, h), color), (0, 0), alpha)
    return image


def fit(box, width, height, margin):
    """Box of aspect width:height around `box`, with a margin (share of size)."""
    x0, y0, x1, y1 = box
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    bw, bh = (x1 - x0) * (1 + 2 * margin), (y1 - y0) * (1 + 2 * margin)
    if bw / bh < width / height:
        bw = bh * width / height
    else:
        bh = bw * height / width
    return cx - bw / 2, cy - bh / 2, cx + bw / 2, cy + bh / 2


def rounded_icon(paths, emblem_box, n):
    icon = render(paths, fit(emblem_box, 1, 1, 0.12), (n, n), LIGHT, DARK).convert("RGBA")
    corner = Image.new("L", (n * SUPERSAMPLE, n * SUPERSAMPLE), 0)
    ImageDraw.Draw(corner).rounded_rectangle(
        (0, 0, n * SUPERSAMPLE - 1, n * SUPERSAMPLE - 1), radius=n * SUPERSAMPLE // 6, fill=255)
    icon.putalpha(corner.resize((n, n), Image.LANCZOS))
    return icon


def out(*parts):
    path = os.path.join(ROOT, *parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    return path


def main():
    _, (tx, ty, scale), d = read_logo()
    paths = subpaths(d)
    emblem = [p for p in paths if max(q[0] for q in p) < EMBLEM_MAX_X]
    emblem_box = bbox([q for p in emblem for q in p])
    word_box = bbox([q for p in paths for q in p])
    # The emblem alone, as path data (the letters would show at the edge).
    emblem_d = "".join(part for part in re.split(r"(?=M)", d)
                       if part and max(q[0] for p in subpaths(part) for q in p) < EMBLEM_MAX_X)
    d = emblem_d

    # Square icon, vector: the logo path, cropped to the emblem.
    ex0, ey0, ex1, ey1 = fit(emblem_box, 1, 1, 0.12)
    vx, vy = tx + ex0 * scale, ty + ey0 * scale
    vs = (ex1 - ex0) * scale
    svg = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" '
        'viewBox="{vx:.3f} {vy:.3f} {vs:.3f} {vs:.3f}"><title>Mix Two (provisional icon)</title>'
        '<rect x="{vx:.3f}" y="{vy:.3f}" width="{vs:.3f}" height="{vs:.3f}" rx="{r:.3f}" fill="#1d2024"/>'
        '<path transform="translate({tx} {ty}) scale({scale})" fill="#e6eef0" fill-rule="evenodd" '
        'd="{d}"/></svg>\n').format(vx=vx, vy=vy, vs=vs, r=vs / 6, tx=tx, ty=ty, scale=scale, d=d)
    with open(out("res", "images", "icons", "scalable", "apps", "mixtwo.svg"), "w",
              encoding="utf-8", newline="\n") as f:
        f.write(svg)

    for n in (32, 64, 128, 256, 512):
        rounded_icon(emblem, emblem_box, n).save(out("res", "images", "icons", "%dx%d" % (n, n), "apps", "mixtwo.png"))
    rounded_icon(emblem, emblem_box, 256).save(
        out("res", "images", "icons", "ic_mixtwo.ico"),
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])

    # Plain word mark: the whole logo, dark on white.
    render(paths, fit(word_box, 150, 57, 0.08), (150, 57), DARK, WHITE).save(
        out("res", "images", "mixtwo_install_logo.bmp"))
    banner = Image.new("RGB", (493, 58), WHITE)
    banner.paste(render(paths, fit(word_box, 130, 50, 0.04), (130, 50), DARK, WHITE), (493 - 130 - 8, 4))
    banner.save(out("packaging", "wix", "images", "mixtwo_banner.bmp"))
    dialog = Image.new("RGB", (493, 312), WHITE)
    dialog.paste(Image.new("RGB", (164, 312), DARK), (0, 0))
    dialog.paste(render(paths, fit(word_box, 140, 56, 0.04), (140, 56), LIGHT, DARK), (12, 128))
    dialog.save(out("packaging", "wix", "images", "mixtwo_dialog.bmp"))
    print("emblem box", emblem_box, "word box", word_box)


if __name__ == "__main__":
    main()
# End of AI-generated text.
