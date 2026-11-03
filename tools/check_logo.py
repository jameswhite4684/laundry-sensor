#!/usr/bin/env python3
"""Verify the lockup SVGs actually draw what the geometry promises.

WHY THIS EXISTS
---------------
tools/make_card_png.sh has asserted for a long time that no cyan letter escapes
the navy tile, because cyan on white is 1.88:1 against a 4.5:1 requirement. That
check guarded the business card and nothing else. Meanwhile the same lockup was
being rendered into docs/figures/logo.png by a step with no such check, and it
shipped broken into all three build guides: "drum" set wider than the tile it
was drawn for, the "m" run into the tile edge, the "m" and the "w" overlapping
by 3.4% of the tile width. Nobody noticed for a week because a logo looks like a
logo at thumbnail size.

So this is the card's assertion, moved to where the lockup itself lives.

TWO KINDS OF CHECK, AND THE CHEAP ONE MATTERS MORE
--------------------------------------------------
1. STATIC. The lockup must contain no <text> element. This is the invariant that
   actually prevents the original bug: live text means the renderer chooses the
   font, and the tile's right edge has to land in a band 0.0438 em wide between
   the "m" and the "w". No font substitution survives that. Outlined, the
   question cannot arise. This check needs no renderer and cannot flake.

2. RENDERED. Ink must sit where the geometry says. This catches a different
   class of fault -- a bad edit to the constants, or a renderer silently
   dropping path commands, which is not hypothetical: ImageMagick discards
   elliptical-arc commands without a word, and the mark is built from arcs.
   That is why this renders through LibreOffice, exactly as make_card_png.sh
   does. Do NOT "simplify" it to `convert`.

Run:  python3 tools/check_logo.py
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

NAVY = (0x28, 0x45, 0x61)
CYAN = (0x00, 0xD2, 0xD3)
INK = (0x1A, 0x1D, 0x21)
PAPER = (0xFF, 0xFF, 0xFF)

# (file, tile colour, accent colour = the run that must stay on the tile, word
# colour or None).
#
# The dark lockup's word run is white, and it is drawn for a dark page but
# rasterised here on a white one, so its letters are invisible to a pixel test.
# The gap check is skipped there rather than faked: the two variants come from
# one call to lockup() with different colours, so the light variant's geometry
# IS the dark variant's geometry. Measuring it once is enough; pretending to
# measure it twice would only add a check that cannot fail.
VARIANTS = [
    ("brand/drumwise-logo-light.svg", NAVY, CYAN, INK),
    ("brand/drumwise-logo-dark.svg", CYAN, NAVY, None),
]

# Expected clear band between the accent run and the word run, as a fraction of
# tile width.
#
# The geometry says 1.72%: the "m" ink ends at 2.2761 em, the "w" ink begins at
# 2.3199 em, and the tile is (LOCK_LEFT_EM + LOCK_EDGE_EM) = 2.5413 em wide, so
# 0.0438 / 2.5413. But a threshold classifier does not measure the geometry --
# it ignores every partially covered edge pixel, which drops about one pixel at
# each end of the gap. At 640 px that is 0.33% of tile width per pixel, so the
# number this script actually reads is ~0.66% high. Measured: 2.30-2.63% across
# thresholds from 10 to 20, against 1.72% + 0.66% = 2.38% predicted.
#
# So the constant below is the OBSERVABLE, with the derivation written out
# rather than the derived figure with a tolerance stretched until it passed.
GAP_FRACTION = 0.0238      # = 1.72% geometry + 0.66% raster threshold bias
GAP_TOLERANCE = 0.0080

WIDTH, HEIGHT = 640, 317


def near(px, target, tol=12):
    """Match a flat fill.

    The tolerance is deliberately tight. These are flat-filled vector renders,
    so every interior pixel is the exact fill colour and only edges deviate --
    12 is already generous. An earlier version used 26 and silently classified
    the antialiased edge of the black wordmark, (66, 69, 72), as navy tile:
    |66-40| = 26, |69-69| = 0, |72-97| = 25, all inside. That inflated the
    measured tile from 305 px to 509 px, which would have let accent ink escape
    the real tile and still land inside the bounding box this script tests
    against. The check would have passed on a broken mark.
    """
    return all(abs(a - b) <= tol for a, b in zip(px[:3], target))


def render(svg, dest_dir):
    """Rasterise via LibreOffice. ImageMagick drops the arcs; see the docstring."""
    tmp = os.path.join(dest_dir, "logo.svg")
    with open(os.path.join(ROOT, svg), "rb") as fh:
        open(tmp, "wb").write(fh.read())
    subprocess.run(
        ["soffice", "--headless", "--convert-to",
         'png:draw_png_Export:{"PixelWidth":{"type":"long","value":%d},'
         '"PixelHeight":{"type":"long","value":%d}}' % (WIDTH, HEIGHT),
         "--outdir", dest_dir, tmp],
        cwd=dest_dir, capture_output=True, timeout=180)
    out = os.path.join(dest_dir, "logo.png")
    if not os.path.exists(out):
        sys.exit(f"  {svg}: LibreOffice produced no output. A malformed SVG exits "
                 "soffice non-zero with no message.")
    return out


def check(svg, tile_rgb, accent_rgb, word_rgb):
    problems = []
    raw = open(os.path.join(ROOT, svg), encoding="utf-8").read()

    # --- static -------------------------------------------------------------
    n_text = raw.count("<text")
    if n_text:
        problems.append(
            f"{n_text} <text> element(s): the wordmark is being SET at render "
            "time, so the tile edge depends on which font the renderer finds. "
            "Regenerate with tools/outline_glyph.py --wordmark.")

    # --- rendered -----------------------------------------------------------
    with tempfile.TemporaryDirectory() as td:
        im = Image.open(render(svg, td)).convert("RGB")
    px = im.load()
    tile, accent, word = [], [], []
    for y in range(im.size[1]):
        for x in range(im.size[0]):
            p = px[x, y]
            if near(p, tile_rgb):
                tile.append((x, y))
            elif near(p, accent_rgb):
                accent.append((x, y))
            elif word_rgb is not None and near(p, word_rgb):
                word.append((x, y))
    if not tile or not accent:
        return problems + [f"{svg}: found no tile or no accent ink at all."]

    tl, tr = min(q[0] for q in tile), max(q[0] for q in tile)
    tt, tb = min(q[1] for q in tile), max(q[1] for q in tile)
    tile_w = tr - tl + 1

    # Every accent pixel on the tile. This is the card's assertion.
    stray = [q for q in accent if not (tl <= q[0] <= tr and tt <= q[1] <= tb)]
    if stray:
        problems.append(
            f"{len(stray)} accent px outside the tile (from x={min(q[0] for q in stray)}"
            f" of {tile_w}) -- accent on the page ground is 1.88:1 where text "
            "needs 4.5:1.")

    # The clear band between the two runs.
    if word:
        gap = min(q[0] for q in word) - max(q[0] for q in accent)
        frac = gap / tile_w
        if abs(frac - GAP_FRACTION) > GAP_TOLERANCE:
            problems.append(
                f"accent/word gap is {gap}px = {frac * 100:.2f}% of tile width, "
                f"expected {GAP_FRACTION * 100:.2f}% "
                f"(+/-{GAP_TOLERANCE * 100:.2f}). Negative means the runs "
                "overlap and the word is colliding with itself.")
        else:
            print(f"  {svg}: gap {gap}px = {frac * 100:.2f}% of tile "
                  f"| {len(accent)} accent px, all on tile | no <text>")
    else:
        print(f"  {svg}: {len(accent)} accent px, all on tile | no <text>")
    return problems


if __name__ == "__main__":
    failures = []
    for svg, tile_rgb, accent_rgb, word_rgb in VARIANTS:
        failures += check(svg, tile_rgb, accent_rgb, word_rgb)
    if failures:
        print("\nFAIL")
        for f in failures:
            print("  - " + f)
        sys.exit(1)
    print("\nlockups OK")
