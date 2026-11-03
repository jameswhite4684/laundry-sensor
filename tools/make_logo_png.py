#!/usr/bin/env python3
"""Rasterise both lockups to transparent PNGs.

WHY THIS EXISTS
---------------
The SVGs are already transparent -- the only <rect> in them is the tile itself,
so they drop onto any background. Rasters are the problem: every PNG in this
project is flattened RGB, because that is what LibreOffice does unless asked
otherwise, and a white-backed logo on a dark slide shows as a white box.

WHY NOT IMAGEMAGICK, AGAIN
--------------------------
`convert -background none` would be one line and would silently destroy the
mark. ImageMagick's internal MSVG renderer discards elliptical-arc path
commands without warning, and the drumwise mark is a dot with two concentric
arcs -- you get a correct-looking file with the signal arcs simply absent. This
is documented at length in tools/make_card_png.sh, which exists for the same
reason. Do NOT "simplify" this to ImageMagick.

THE TRANSLUCENT FLAG IS THE WHOLE POINT, SO IT IS ASSERTED
----------------------------------------------------------
LibreOffice's PNG export flattens onto white unless Translucent is set, and it
does not complain if you leave it out -- you just get an opaque file. A silent
flatten is also uniquely bad for the DARK variant, whose wordmark is white: on
a white flatten the word does not merely look wrong, it disappears entirely.
So both facts are checked after every render: some pixels must be fully
transparent, and the dark variant's white wordmark must still be there.

Geometry is not re-checked here -- tools/check_logo.py owns that. Run it first.

Run:  python3 tools/make_logo_png.py
"""
import os
import subprocess
import sys
import tempfile

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is required:  pip install pillow --break-system-packages")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

ASPECT = 104.8 / 211.6          # the lockup viewBox; height is always derived


def size(width):
    """Height follows the viewBox exactly. Never round it independently."""
    return width, round(width * ASPECT)


# (svg, png, width, does this variant have a white wordmark to check for?)
#
# 1280 px is 6x the viewBox: enough for a 2x slide or hero image without becoming
# a file nobody wants to open. 640 is what the build guides place at 2.3 inches.
#
# docs/figures/logo.png IS THE BUILD GUIDES' LOGO, and it is generated here on
# purpose. It used to be a hand-made file with no generator at all, which is how
# it came to be rasterised without Archivo and shipped a broken mark into all
# three guides. A figure nothing can regenerate is a figure nobody can fix.
#
# It is the LIGHT variant and it is transparent, which is a deliberate trade.
# Transparent means it stops being a white slab when the guide is read on a dark
# screen. Light means "wise" stays ink, so it is correct the moment the guide is
# printed or exported to PDF on white -- at the cost of "wise" going quiet in a
# dark reader. Print correctness wins because that is what these guides are for.
# The dark lockup is NOT used here: its wordmark is white and would vanish on
# paper, which is the same class of bug as the one this figure already shipped.
OUTPUTS = [
    ("brand/drumwise-logo-light.svg", "brand/drumwise-logo-light.png", 1280, False),
    ("brand/drumwise-logo-dark.svg", "brand/drumwise-logo-dark.png", 1280, True),
    ("brand/drumwise-logo-light.svg", "docs/figures/logo.png", 640, False),
]

EXPORT = ('png:draw_png_Export:{'
          '"PixelWidth":{"type":"long","value":%d},'
          '"PixelHeight":{"type":"long","value":%d},'
          '"Translucent":{"type":"long","value":1}}')


def render(svg, dest, width):
    w, h = size(width)
    with tempfile.TemporaryDirectory() as td:
        tmp = os.path.join(td, "logo.svg")
        with open(os.path.join(ROOT, svg), "rb") as fh:
            open(tmp, "wb").write(fh.read())
        subprocess.run(["soffice", "--headless", "--convert-to", EXPORT % (w, h),
                        "--outdir", td, tmp],
                       cwd=td, capture_output=True, timeout=240)
        out = os.path.join(td, "logo.png")
        if not os.path.exists(out):
            sys.exit(f"  {svg}: LibreOffice produced no output.")
        im = Image.open(out).convert("RGBA")

    if im.size != (w, h):
        sys.exit(f"  {svg}: got {im.size}, expected {(w, h)}.")

    alpha = im.getchannel("A")
    clear = sum(1 for v in alpha.get_flattened_data() if v == 0)
    if not clear:
        sys.exit(f"  {svg}: no fully transparent pixel -- the export flattened "
                 "onto white. The Translucent flag was dropped.")

    im.save(os.path.join(ROOT, dest))
    return im, clear


def white_wordmark(im):
    """Count opaque near-white pixels: the dark variant's 'wise' run."""
    px = im.load()
    return sum(1 for y in range(im.size[1]) for x in range(im.size[0])
               if px[x, y][3] > 200 and all(c > 240 for c in px[x, y][:3]))


if __name__ == "__main__":
    for svg, png, width, expect_white in OUTPUTS:
        im, clear = render(svg, png, width)
        pct = 100.0 * clear / (im.size[0] * im.size[1])
        note = ""
        if expect_white:
            n = white_wordmark(im)
            if n < 1000:
                sys.exit(f"  {png}: only {n} opaque white px -- the white "
                         "wordmark is missing, which is what a flatten onto "
                         "white looks like.")
            note = f" | white wordmark {n} px"
        print(f"  wrote {png:<34} {im.size[0]}x{im.size[1]}  "
              f"{pct:.1f}% transparent{note}")
    print("\n  transparent PNGs OK -- geometry is tools/check_logo.py's job.")
