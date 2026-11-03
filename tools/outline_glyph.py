#!/usr/bin/env python3
"""Extract the brand 'd' and the lockup wordmark from Archivo as outlined SVG paths.

WHY THIS EXISTS
---------------
The mark's "d" was a live <text> element in Archivo. That renders correctly only
where Archivo is installed, which is fine for print and the marketing site and
NOT fine for the firmware: the setup access point has no internet, so the device
cannot fetch a webfont and would draw the brand mark in whatever the browser
falls back to -- forever, and subtly wrong.

Outlining removes the font dependency entirely. The mark becomes pure geometry.

WHY A SCRIPT AND NOT A PASTED BLOB
----------------------------------
The path is ~750 characters of coordinates. Pasted by hand it is unreviewable and
unreproducible -- nobody can tell a correct path from a corrupted one by reading
it, and if the size or weight ever changes there is no way to regenerate it.
This script is the source of truth; the constant in make_brand_assets.py is its
output.

The path is emitted in MARK SPACE with the baseline at y=0 and x=0 at the glyph
origin, NOT pre-positioned. make_brand_assets.py then places it with a transform
built from GLYPH_BASELINE and the advance width. That way moving the glyph stays
a one-line change instead of requiring a re-extraction.

Run:  python3 tools/outline_glyph.py
Then paste the two printed constants into tools/make_brand_assets.py.
"""
import sys

try:
    from fontTools.ttLib import TTFont
    from fontTools.pens.svgPathPen import SVGPathPen
    from fontTools.pens.transformPen import TransformPen
    from fontTools.misc.transform import Transform
except ImportError:
    sys.exit("fontTools is required:  pip install fonttools --break-system-packages")

import subprocess

CHAR = "d"
SIZE = 46.0        # font-size in the mark's 88-unit coordinate space
WEIGHT = "bold"    # font-weight 700 in the SVG

# --- the lockup wordmark ----------------------------------------------------
# The ICON's 'd' above and the LOCKUP's wordmark below are different weights of
# the same family: the icon is 700, the lockup is 600. Do not "unify" them.
#
# The wordmark is taken from the SUBSET COMMITTED TO THIS REPO, not from
# fontconfig. That is deliberate and it is the opposite of the choice made for
# the 'd'. The subset holds exactly the eight glyphs of "drumwise" at weight 600
# and it is version controlled, so this extraction reproduces byte for byte on a
# machine with no fonts installed at all. The 'd' still uses fc-match because the
# icon predates the subset; if the subset ever grows to cover it, move it too.
#
# Emitted in EM SPACE -- 1 unit = 1 em, baseline at y=0, x=0 at the word origin.
# Not at any particular font-size, because the lockup's geometry constants in
# make_brand_assets.py are all in em and the drawing is placed with a scale().
SUBSET = "brand/font/drumwise-subset.woff"
WORD_RUNS = [("drum", "GLYPH_DRUM"), ("wise", "GLYPH_WISE")]
LETTER_SPACING_EM = -0.0203

# The advances these outlines MUST reproduce, as measured when the lockup was
# laid out. This is the check that matters: the tile's right edge sits in a band
# only 0.0438 em wide between the 'm' and the 'w', so a font that is Archivo by
# name but not by metrics would place the edge through a letter. Verifying the
# advance is how we know the file we just opened is the one the geometry came
# from -- before emitting a single coordinate.
EXPECTED_ADVANCE_EM = {"drum": 2.3169, "drumwise": 4.3478}
ADVANCE_TOLERANCE_EM = 0.001


def font_path():
    """Ask fontconfig, so this follows wherever Archivo is actually installed."""
    out = subprocess.run(["fc-match", "-f", "%{file}", f"Archivo:{WEIGHT}"],
                         capture_output=True, text=True).stdout.strip()
    if "Archivo" not in out:
        sys.exit(f"Archivo is not installed -- fc-match returned {out!r}.\n"
                 "Install the TTFs to ~/.local/share/fonts and run fc-cache -f.")
    return out


def wordmark():
    """Emit the lockup's two coloured runs as outlined paths, in em space."""
    import os
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    src = os.path.join(here, SUBSET)
    if not os.path.exists(src):
        sys.exit(f"{SUBSET} is missing -- it is the source of the wordmark outlines.")
    f = TTFont(src)
    upem = f["head"].unitsPerEm
    gs, cmap, hmtx = f.getGlyphSet(), f.getBestCmap(), f["hmtx"]

    missing = [c for c in "drumwise" if ord(c) not in cmap]
    if missing:
        sys.exit(f"{SUBSET} is missing glyphs {missing!r}.")

    def advance(word):
        return sum(hmtx[cmap[ord(c)]][0] / upem + LETTER_SPACING_EM for c in word)

    for word, want in EXPECTED_ADVANCE_EM.items():
        got = advance(word)
        if abs(got - want) > ADVANCE_TOLERANCE_EM:
            sys.exit(f"REFUSING: {word!r} advances {got:.4f} em, but the lockup "
                     f"geometry was measured against {want:.4f} em "
                     f"(off by {got - want:+.4f}). This is not that font.")

    print(f"# source: {SUBSET} (committed), unitsPerEm {upem}, weight "
          f"{f['OS/2'].usWeightClass}")
    print("# em space: baseline y=0, x=0 at the word origin")
    print("# regenerate with: python3 tools/outline_glyph.py\n")
    for word, const in WORD_RUNS:
        pen = SVGPathPen(gs, ntos=lambda v: format(round(v, 4), "g"))
        x = 0.0
        for c in word:
            name = cmap[ord(c)]
            gs[name].draw(TransformPen(pen, Transform(1.0 / upem, 0, 0,
                                                      -1.0 / upem, x, 0)))
            x += hmtx[name][0] / upem + LETTER_SPACING_EM
        print(f'{const} = ("{pen.getCommands()}")\n')


def main():
    src = font_path()
    f = TTFont(src)
    upem = f["head"].unitsPerEm
    name = f.getBestCmap()[ord(CHAR)]
    adv = f["hmtx"][name][0]
    s = SIZE / upem

    # Font space is y-up with the baseline at 0; SVG is y-down. Flip only --
    # no translation, so the caller controls placement.
    pen = SVGPathPen(f.getGlyphSet(), ntos=lambda v: format(round(v, 3), "g"))
    f.getGlyphSet()[name].draw(TransformPen(pen, Transform(s, 0, 0, -s, 0, 0)))
    d = pen.getCommands()

    print(f"# source: {src}")
    print(f"# glyph {name!r} at font-size {SIZE:g}, unitsPerEm {upem}")
    print(f"# regenerate with: python3 tools/outline_glyph.py\n")
    print(f"GLYPH_ADVANCE = {adv * s:.4f}")
    print(f'GLYPH_D = ("{d}")')


if __name__ == "__main__":
    if "--wordmark" in sys.argv:
        wordmark()
    else:
        main()
