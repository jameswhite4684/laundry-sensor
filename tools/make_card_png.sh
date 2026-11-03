#!/usr/bin/env bash
# Rasterise the business card to print-resolution PNG.
#
# WHY THIS IS NOT ONE LINE OF IMAGEMAGICK
# ---------------------------------------
# ImageMagick's internal MSVG renderer SILENTLY DROPS elliptical-arc path
# commands ("a rx,ry ..."). The drumwise mark is a dot with two concentric
# signal arcs, so `convert` produced a card with the arcs simply absent --
# no warning, no error, correct file size, correct palette. Three rounds of
# PNGs shipped that way before anyone looked at the tile closely.
#
# LibreOffice renders the arcs correctly. It is slower and clumsier to drive,
# and that is the price. Do NOT "simplify" this back to `convert`.
#
# Archivo must be installed or the type silently falls back. Check with:
#   fc-match Archivo        -> must report an Archivo-*.ttf, not DejaVu
#
# Usage: bash tools/make_card_png.sh
set -eu
cd "$(dirname "$0")/.."
SVG=brand/drumwise-business-card.svg
OUT=brand/drumwise-business-card

case "$(fc-match Archivo)" in
  *Archivo*) ;;
  *) echo "REFUSING: Archivo is not installed -- fc-match gives $(fc-match Archivo)"
     echo "Install the TTFs to ~/.local/share/fonts and run fc-cache -f."; exit 1 ;;
esac

# Parse the SVG before handing it to LibreOffice. A malformed file makes soffice
# exit non-zero with NO message and NO output file, which reads as a mysterious
# build failure. The way in is easy: XML comments may not contain a double hyphen,
# so writing "--" as a dash inside a <!-- --> block silently breaks the document.
python3 - "$SVG" <<'CHECK' || exit 1
import sys, xml.etree.ElementTree as ET
try:
    ET.parse(sys.argv[1])
except ET.ParseError as e:
    sys.exit("  MALFORMED SVG: %s\n  (a '--' inside an XML comment will do this)" % e)
CHECK

TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
cp "$SVG" "$TMP/card.svg"
render() {  # $1=width $2=height $3=dest
  mkdir -p "$TMP/o$1"
  (cd "$TMP" && soffice --headless \
     --convert-to "png:draw_png_Export:{\"PixelWidth\":{\"type\":\"long\",\"value\":$1},\"PixelHeight\":{\"type\":\"long\",\"value\":$2}}" \
     --outdir "$TMP/o$1" card.svg >/dev/null 2>&1)
  python3 -c "
from PIL import Image
im = Image.open('$TMP/o$1/card.png')
if im.mode in ('RGBA','LA','P'):
    im = im.convert('RGBA'); bg = Image.new('RGB', im.size, 'white')
    bg.paste(im, mask=im.split()[-1]); im = bg
else: im = im.convert('RGB')
im.save('$3')"
}
# One raster only: 600 dpi, 94.9 x 56.8 mm, including the 3 mm bleed.
#
# There were once 300 dpi and bleed-trimmed variants too. They were dropped
# because 600 dpi is a strict superset -- any printer can downsample, and every
# shop's 300 dpi minimum is satisfied -- while three near-identical files invite
# someone sending the wrong one to press. If a no-bleed version is ever needed,
# crop 3 mm off each edge rather than keeping a second file in sync.
render 2243 1343 "$OUT-600dpi.png"

python3 - <<'PY'
import math
from PIL import Image
im = Image.open("brand/drumwise-business-card-600dpi.png").convert("RGB")
w,h = im.size; px = im.load()

# --- Are the logo arcs actually rendered? ------------------------------------
# This is the check the whole script exists for. ImageMagick silently drops
# elliptical-arc path commands, and the failure is invisible: right file size,
# right palette, every other assertion green, arcs simply absent.
#
# It traces both arcs analytically, pushing the mark's own coordinates through
# the <g> transform in the card SVG, and confirms ink actually sits on the path.
#
# The previous version counted cyan pixels inside a fixed box. That stopped being
# a real test the moment the mark moved: the box had been catching a sliver of the
# 'd' ascender, so it would have kept passing on the letter alone with every arc
# gone. A threshold that passes for the wrong reason is worse than no threshold.
#
# The card lockup draws the arcs directly in millimetres -- they are NOT inside the
# icon tile's scaled <g> any more. Keep these matching the <circle>/<path> in the
# card SVG. (The icon tile in make_brand_assets.py keeps its own 88-unit geometry;
# the two are deliberately separate marks now.)
DOT_X, DOT_Y = 15.188, 11.528          # mm
ARC_R = (1.3674, 2.1877)               # mm
def to_px(mx, my):
    return int(round(mx/94.9*w)), int(round(my/56.8*h))
def arcish(p):
    r, g, b = p          # cyan at .55/.3 opacity over navy -> (18,147,160)/(28,111,131)
    return g >= 90 and b >= 110 and r <= 70
arc_min = 100.0
for r in ARC_R:
    hits = tot = 0
    for i in range(0, 181, 3):
        th = math.pi*i/180.0
        X, Y = to_px(DOT_X + r*math.cos(th), DOT_Y - r*math.sin(th))
        tot += 1
        hits += any(arcish(px[X+dx, Y+dy])
                    for dx in range(-3,4) for dy in range(-3,4)
                    if 0 <= X+dx < w and 0 <= Y+dy < h)
    pct = 100.0*hits/tot
    arc_min = min(arc_min, pct)
    assert pct >= 90.0, ("arc r=%.3f only %.0f%% on ink -- the renderer dropped the "
                         "arc paths (ImageMagick does this silently)" % (r, pct))

# --- The signal mark must not touch the letters ------------------------------
# The binding element is the DOT, not the arcs: the arc ends stop at y=11.665 mm
# but the dot's bottom reaches 12.007 mm, and the letters begin at 12.561 mm.
# So the real clear band is 12.05 to 12.52 mm and the true clearance is 0.55 mm.
# (Measured from the render. An analytic estimate off the font metrics said the
# ascender topped out at 12.250 mm, which disagrees with what LibreOffice draws
# by 0.3 mm -- the raster is the authority here, not the font maths.)
#
# Both the mark and the letters are cyan, so closeness cannot be judged by colour.
# Assert instead that a band of pure navy still separates them.
gy0, gy1 = int(12.10/56.8*h), int(12.45/56.8*h)
gx0, gx1 = int(12.80/94.9*w), int(17.58/94.9*w)
touch = sum(1 for y in range(gy0, gy1) for x in range(gx0, gx1)
            if px[x,y][1] > 150 and px[x,y][2] > 150 and px[x,y][0] < 110)
assert touch == 0, ("arcs have closed on the 'd' ascender (%d px in the gap) -- "
                    "raise the dot or shrink the radii" % touch)

# --- Every cyan letter must sit on navy --------------------------------------
# Cyan on white is 1.88:1 where text needs 4.5:1. "drum" is set in cyan and runs
# past the point most people would guess the tile ends, so a wordmark tweak can
# push its tail onto white where it goes pale. Nothing else on the card would
# notice: the safe-area and gutter checks would all still pass.
cyan = [(x, y) for y in range(int(6.0/56.8*h), int(22.0/56.8*h)) for x in range(w)
        if px[x,y][1] > 150 and px[x,y][2] > 150 and px[x,y][0] < 110]
navy = [(x, y) for y in range(int(6.0/56.8*h), int(22.0/56.8*h)) for x in range(w)
        if abs(px[x,y][0]-0x28) < 26 and abs(px[x,y][1]-0x45) < 26 and abs(px[x,y][2]-0x61) < 26]
if cyan and navy:
    TL, TR = min(q[0] for q in navy), max(q[0] for q in navy)
    TT, TB = min(q[1] for q in navy), max(q[1] for q in navy)
    stray = [q for q in cyan if not (TL <= q[0] <= TR and TT <= q[1] <= TB)]
    assert not stray, ("%d cyan px outside the navy tile (from x=%.2f mm) -- cyan on "
                       "white is 1.88:1; widen the tile"
                       % (len(stray), min(q[0] for q in stray)/w*94.9))
ink = lambda x,y: sum(px[x,y]) < 600
y0 = int(5.6/56.8*h)
rows = [y for y in range(y0,h) if any(ink(x,y) for x in range(w))]
cols = [x for x in range(w) if any(ink(x,y) for y in range(y0,h))]
bot, rt = max(rows)/h*56.8, max(cols)/w*94.9
assert bot <= 50.8, "ink at %.2f mm is past the 50.8 mm safe line" % bot
assert rt  <= 88.9, "ink at %.2f mm is past the 88.9 mm safe line" % rt

# A 2 mm gutter immediately left of the QR box must stay clear.
#
# The safe-area checks above cannot catch this: they measure the OUTER ink box,
# which the QR itself dominates, so a text line growing rightwards into the QR
# passes them silently. Both the descriptor line and the contact block sit inside
# the QR's vertical range (26.4-49.2 mm), so a longer descriptor, a longer job
# title or a longer name is a real collision risk -- and on a card the result is
# an unscannable QR, which is worse than ugly.
gx0, gx1 = int(62.5/94.9*w), int(64.5/94.9*w)
gy0, gy1 = int(26.4/56.8*h), int(49.2/56.8*h)
enc = sum(1 for y in range(gy0, gy1) for x in range(gx0, gx1) if ink(x, y))
assert enc == 0, "text encroaching the 2 mm QR gutter (%d px) -- shorten it" % enc

print("  arcs traced (%.0f%% of path on ink) | lowest ink %.2f mm | rightmost %.2f mm"
      " | QR gutter clear | all inside safe area" % (arc_min, bot, rt))
PY
