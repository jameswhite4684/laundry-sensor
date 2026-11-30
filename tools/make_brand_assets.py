#!/usr/bin/env python3
"""Generate the drumwise logo set from one palette definition.

WHY THIS EXISTS
---------------
The palette is declared once, here, and every variant is generated from it. Change
a hex value and re-run; nothing has to be re-sampled or hand-edited.

That matters because the artwork originally arrived as two parallel sets in
different colours, and nobody would have noticed until a printed card sat next to
a website. Sampling a PNG to recover a brand colour is not a process that survives
contact with a second designer.

NOTHING HERE DEPENDS ON AN INSTALLED FONT
-----------------------------------------
Both the icon's "d" and the lockup's wordmark are outlined paths, not <text>.
That was once true only of the "d", and the gap cost us: the lockup's wordmark
stayed live text, so it rendered correctly only where Archivo was installed. On
a machine without it the fallback set "drum" wider than the tile was drawn for,
which ran the "m" into the tile edge and collided it with the "w". It shipped
that way in docs/figures/logo.png and in all three build guides.

The tile's right edge has to land in a 0.0438 em band between the "m" and the
"w" (see THE TILE WIDTH IS A CONTRAST CONSTRAINT below). No font-substitution
tolerance exists at that scale, so the mark must not be set at render time at
all. Regenerate the outlines with tools/outline_glyph.py, which refuses to run
against a font whose advances do not match the geometry.

Run:  python3 tools/make_brand_assets.py --out brand/
"""
import argparse
import os

# --- The palette. One definition, everything downstream derives from it. -----
NAVY = "#284561"      # tile on light backgrounds, glyph on inverted tile
CYAN = "#00D2D3"      # glyph on navy tile, tile when inverted
INK = "#1A1D21"       # wordmark on light backgrounds; BRAND.md "ink"
PAPER = "#FFFFFF"     # wordmark on dark backgrounds

# CYAN is not legible as text on white -- 1.9:1 against a 4.5:1 requirement. This
# is the accent darkened until it passes, for that one use only. Never a fill.
CYAN_TEXT = "#0B7A87"  # 4.8:1 on white

# The mark geometry. Arcs are true concentric semicircles centred on the dot at
# radius 10 and 16; the tint is ONE colour at three opacities rather than three
# hex values, which is why an inverted variant costs nothing to generate.
#
# WHY THE DOT SITS AT (52, 28) AND NOT WHERE IT USED TO
# -----------------------------------------------------
# It was at (62, 26) with the glyph baseline at 61 -- the signal parked in the
# corner, visually unrelated to the letter. Pulling it in and raising it makes
# the arcs read as emanating from the "d" instead of floating beside it.
#
# Two constraints were found by measuring, and both are easy to violate by eye:
#
#   1. DO NOT slide the dot left along y=26. The arc endpoints sit level with the
#      dot, and the glyph tops out at y=27.7, so any dot_x below 57 leaves just
#      0.70 units of clearance -- a tangency that looks deliberate at poster size
#      and fills into a blob at favicon size. Raising the arcs as you pull them in
#      is what avoids this; clearance here is 7.70.
#
#   2. DO NOT put the dot on the ascender. A dot atop a vertical stem is how a
#      lowercase "i" is drawn, and the mark stops reading as a "d" at small sizes.
#
# The whole group then sits 9 units lower than the original so the outer arc keeps
# a 12-unit top margin. At the old position it was 3 units off the tile edge and
# would have been clipped by app-icon masking.
#
# Also rejected: a box-with-arc-above "sensor" mark. An arc over a box draws a
# padlock, and that reading beats the intended one every time.
GLYPH_BASELINE = 70   # was 61
GLYPH_CX = 30         # the advance width is centred on this x
DOT_X, DOT_Y = 52, 28  # was 62, 26

# The 'd', outlined. No font dependency: this is pure geometry, which is what
# makes the mark safe for src/web/logo.h -- the device serves its setup pages from
# its own access point with no internet, so a webfont can never load and a live
# <text> element would render a fallback glyph forever.
#
# Emitted in mark space with the baseline at y=0 and x=0 at the glyph origin, so
# GLYPH_BASELINE and GLYPH_CX below still control placement. Do NOT hand-edit
# these coordinates -- regenerate with:  python3 tools/outline_glyph.py
# Verified against the live-text rendering at 600x600: 0.076% of pixels differ,
# all of it antialiasing on curve edges.
GLYPH_ADVANCE = 27.9680
GLYPH_D = ("M11.5 0.552Q8.51 0.552 6.325 -0.805Q4.14 -2.162 2.944 -4.968Q1.748 -7.774 "
           "1.748 -12.144Q1.748 -16.514 2.967 -19.297Q4.186 -22.08 6.325 -23.414Q8.464 "
           "-24.748 11.27 -24.748Q12.834 -24.748 14.191 -24.403Q15.548 -24.058 16.583 "
           "-23.322Q17.618 -22.586 18.354 -21.528H18.63V-33.258H25.024V0H19.78L19.274 "
           "-3.266H18.952Q17.756 -1.334 15.824 -0.391Q13.892 0.552 11.5 0.552ZM13.524 "
           "-4.692Q15.318 -4.692 16.445 -5.52Q17.572 -6.348 18.124 -7.912Q18.676 -9.476 "
           "18.676 -11.638V-12.466Q18.676 -14.076 18.377 -15.41Q18.078 -16.744 17.434 "
           "-17.641Q16.79 -18.538 15.824 -19.021Q14.858 -19.504 13.524 -19.504Q11.592 "
           "-19.504 10.442 -18.745Q9.292 -17.986 8.786 -16.445Q8.28 -14.904 8.28 "
           "-12.604V-11.546Q8.28 -9.246 8.786 -7.728Q9.292 -6.21 10.442 -5.451Q11.592 "
           "-4.692 13.524 -4.692Z")


def mark(fg, tile, size=88):
    gx = GLYPH_CX - GLYPH_ADVANCE / 2.0
    d = (f'<path d="{GLYPH_D}" transform="translate({gx:.4f},{GLYPH_BASELINE})" '
         f'fill="{fg}"/>')
    return (
        f'<rect width="88" height="88" rx="20" fill="{tile}"/>'
        f'{d}'
        f'<circle cx="{DOT_X}" cy="{DOT_Y}" r="3.5" fill="{fg}"/>'
        f'<path d="M {DOT_X} {DOT_Y} m -10,0 a 10,10 0 0 1 20,0" fill="none" '
        f'stroke="{fg}" stroke-width="2" stroke-linecap="round" opacity=".55"/>'
        f'<path d="M {DOT_X} {DOT_Y} m -16,0 a 16,16 0 0 1 32,0" fill="none" '
        f'stroke="{fg}" stroke-width="2" stroke-linecap="round" opacity=".3"/>')


def icon(fg, tile):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="88" height="88" '
            f'viewBox="0 0 88 88">{mark(fg, tile)}</svg>')


# ---------------------------------------------------------------------------
# The lockup. Version 2: the wordmark overflows the tile and the mark's letter IS
# the "d" of "drumwise" -- nothing is drawn twice. "drum" sits on the tile in the
# accent colour, "wise" continues outside it in the text colour, which also splits
# the word on its own meaning (the drum is the part that spins).
#
# Version 1 -- a separate square tile beside a complete wordmark -- is kept in
# brand/archive/ for documentation. It is still the basis of the ICON, where the
# letter has to stand on its own and a container is required.
#
# THE TILE WIDTH IS A CONTRAST CONSTRAINT, NOT A STYLE CHOICE
# ----------------------------------------------------------
# Cyan on white is 1.88:1 against a 4.5:1 requirement, so every cyan letter must
# sit on navy. Ink on navy is 1.70:1, so no ink letter may touch the tile. Between
# the "m" and the "w" there is exactly ONE band where both hold, and it is 0.324
# units wide at a font-size of 7.4. TILE_EDGE_EM is its midpoint, measured from
# the real glyph outlines -- not estimated, and not survivable if the wordmark's
# size, text or letter-spacing changes.
#
# Geometry is expressed in em of the wordmark so this drawing and the business
# card and the device pages are all the same lockup at three different sizes.
# ---------------------------------------------------------------------------
LOCK_TOP_EM   = 1.5130   # tile top    -> baseline
LOCK_BASE_EM  = 0.4059   # baseline    -> tile bottom
LOCK_LEFT_EM  = 0.2432   # tile left   -> word origin
LOCK_EDGE_EM  = 2.2981   # word origin -> tile right edge (the m/w gap midpoint)
LOCK_ARC_X_EM = 0.6630   # 'd' ink left -> arc centre; lands on the 'd' stem
LOCK_ARC_Y_EM = 0.8200   # baseline    -> arc centre
LOCK_ARC_SC   = 0.85     # arc radii, relative to the icon's 10/16 at size 46
LOCK_DRUM_EM  = 2.3169   # advance of "drum" incl. letter-spacing
LOCK_WORD_EM  = 4.3478   # advance of "drumwise"

# The wordmark, OUTLINED. Extracted from the committed Archivo subset by
# tools/outline_glyph.py --wordmark, in em space with the baseline at y=0.
#
# This is what makes the lockup safe. The tile's right edge sits in a band only
# 0.0438 em wide between the "m" and the "w" -- wide enough while Archivo is
# doing the setting, and not wide enough for anything else. As live <text> the
# mark rendered correctly only where Archivo happened to be installed, and where
# it was not the fallback set "drum" wider, ran the m into the tile edge and
# collided it with the "w". That is exactly how docs/figures/logo.png shipped.
#
# Outlined, there is no font to substitute and no way for that to recur.
# Regenerate with: python3 tools/outline_glyph.py --wordmark
GLYPH_DRUM = ("M0.248 0.012Q0.184 0.012 0.137 -0.017Q0.09 -0.046 0.0645 -0.107Q0.039 -0.168 0.039 -0.264Q0.039 -0.359 0.065 -0.4195Q0.091 -0.48 0.137 -0.509Q0.183 -0.538 0.241 -0.538Q0.277 -0.538 0.307 -0.53Q0.337 -0.522 0.36 -0.5055Q0.383 -0.489 0.399 -0.465H0.405V-0.723H0.527V0H0.426L0.416 -0.07H0.409Q0.384 -0.029 0.3415 -0.0085Q0.299 0.012 0.248 0.012ZM0.286 -0.093Q0.328 -0.093 0.354 -0.112Q0.38 -0.131 0.3925 -0.167Q0.405 -0.203 0.405 -0.255V-0.268Q0.405 -0.307 0.398 -0.338Q0.391 -0.369 0.3765 -0.39Q0.362 -0.411 0.3395 -0.422Q0.317 -0.433 0.286 -0.433Q0.241 -0.433 0.2145 -0.4155Q0.188 -0.398 0.1765 -0.3615Q0.165 -0.325 0.165 -0.269V-0.255Q0.165 -0.2 0.1765 -0.164Q0.188 -0.128 0.2145 -0.1105Q0.241 -0.093 0.286 -0.093ZM0.6367 0V-0.526H0.7387L0.7487 -0.443H0.7557Q0.7657 -0.468 0.7802 -0.4895Q0.7947 -0.511 0.8177 -0.5245Q0.8407 -0.538 0.8737 -0.538Q0.8897 -0.538 0.9032 -0.535Q0.9167 -0.532 0.9237 -0.529V-0.414H0.8867Q0.8557 -0.414 0.8317 -0.4055Q0.8077 -0.397 0.7912 -0.379Q0.7747 -0.361 0.7667 -0.334Q0.7587 -0.307 0.7587 -0.271V0ZM1.1454 0.012Q1.0694 0.012 1.0219 -0.0295Q0.9744 -0.071 0.9744 -0.171V-0.526H1.0964V-0.193Q1.0964 -0.165 1.1029 -0.1465Q1.1094 -0.128 1.1219 -0.1165Q1.1344 -0.105 1.1524 -0.1Q1.1704 -0.095 1.1924 -0.095Q1.2254 -0.095 1.2519 -0.111Q1.2784 -0.127 1.2939 -0.1555Q1.3094 -0.184 1.3094 -0.22V-0.526H1.4314V0H1.3304L1.3204 -0.07H1.3134Q1.2954 -0.046 1.2709 -0.0275Q1.2464 -0.009 1.2149 0.0015Q1.1834 0.012 1.1454 0.012ZM1.5411 0V-0.526H1.6431L1.6531 -0.456H1.6601Q1.6771 -0.48 1.6991 -0.4985Q1.7211 -0.517 1.7496 -0.5275Q1.7781 -0.538 1.8121 -0.538Q1.8581 -0.538 1.8941 -0.519Q1.9301 -0.5 1.9501 -0.456H1.9571Q1.9741 -0.48 1.9971 -0.4985Q2.0201 -0.517 2.0501 -0.5275Q2.0801 -0.538 2.1151 -0.538Q2.1621 -0.538 2.1981 -0.521Q2.2341 -0.504 2.2551 -0.465Q2.2761 -0.426 2.2761 -0.361V0H2.1541V-0.336Q2.1541 -0.363 2.1481 -0.3815Q2.1421 -0.4 2.1316 -0.4105Q2.1211 -0.421 2.1056 -0.426Q2.0901 -0.431 2.0721 -0.431Q2.0431 -0.431 2.0201 -0.415Q1.9971 -0.399 1.9836 -0.371Q1.9701 -0.343 1.9701 -0.306V0H1.8481V-0.336Q1.8481 -0.363 1.8421 -0.3815Q1.8361 -0.4 1.8256 -0.4105Q1.8151 -0.421 1.7996 -0.426Q1.7841 -0.431 1.7661 -0.431Q1.7371 -0.431 1.7136 -0.415Q1.6901 -0.399 1.6766 -0.371Q1.6631 -0.343 1.6631 -0.306V0Z")

GLYPH_WISE = ("M0.16 0 0.003 -0.526H0.129L0.202 -0.24Q0.208 -0.218 0.212 -0.1965Q0.216 -0.175 0.219 -0.16Q0.222 -0.145 0.223 -0.142H0.229Q0.233 -0.16 0.237 -0.181Q0.241 -0.202 0.2445 -0.2195Q0.248 -0.237 0.249 -0.243L0.317 -0.526H0.448L0.519 -0.242Q0.523 -0.228 0.5265 -0.2095Q0.53 -0.191 0.534 -0.173Q0.538 -0.155 0.54 -0.142H0.546Q0.548 -0.154 0.5515 -0.171Q0.555 -0.188 0.559 -0.206Q0.563 -0.224 0.566 -0.239L0.638 -0.526H0.755L0.599 0H0.47L0.41 -0.251Q0.406 -0.27 0.4005 -0.294Q0.395 -0.318 0.3905 -0.342Q0.386 -0.366 0.383 -0.383H0.377Q0.377 -0.376 0.374 -0.358Q0.371 -0.34 0.3655 -0.313Q0.36 -0.286 0.351 -0.251L0.289 0ZM0.8027 -0.607V-0.723H0.9247V-0.607ZM0.8027 0V-0.526H0.9247V0ZM1.2394 0.012Q1.1824 0.012 1.1394 -0.0005Q1.0964 -0.013 1.0674 -0.035Q1.0384 -0.057 1.0239 -0.0865Q1.0094 -0.116 1.0094 -0.151Q1.0094 -0.156 1.0099 -0.16Q1.0104 -0.164 1.0104 -0.166H1.1304Q1.1304 -0.164 1.1304 -0.162Q1.1304 -0.16 1.1304 -0.158Q1.1314 -0.131 1.1474 -0.1145Q1.1634 -0.098 1.1894 -0.091Q1.2154 -0.084 1.2444 -0.084Q1.2704 -0.084 1.2939 -0.0895Q1.3174 -0.095 1.3329 -0.1075Q1.3484 -0.12 1.3484 -0.14Q1.3484 -0.166 1.3284 -0.18Q1.3084 -0.194 1.2759 -0.203Q1.2434 -0.212 1.2064 -0.222Q1.1734 -0.231 1.1404 -0.242Q1.1074 -0.253 1.0809 -0.27Q1.0544 -0.287 1.0379 -0.314Q1.0214 -0.341 1.0214 -0.381Q1.0214 -0.42 1.0384 -0.449Q1.0554 -0.478 1.0854 -0.4975Q1.1154 -0.517 1.1564 -0.527Q1.1974 -0.537 1.2454 -0.537Q1.2924 -0.537 1.3309 -0.527Q1.3694 -0.517 1.3979 -0.4985Q1.4264 -0.48 1.4419 -0.4535Q1.4574 -0.427 1.4574 -0.395Q1.4574 -0.388 1.4569 -0.381Q1.4564 -0.374 1.4564 -0.373H1.3374V-0.38Q1.3374 -0.399 1.3259 -0.4125Q1.3144 -0.426 1.2929 -0.434Q1.2714 -0.442 1.2394 -0.442Q1.2154 -0.442 1.1974 -0.438Q1.1794 -0.434 1.1679 -0.427Q1.1564 -0.42 1.1504 -0.411Q1.1444 -0.402 1.1444 -0.391Q1.1444 -0.372 1.1594 -0.361Q1.1744 -0.35 1.1999 -0.342Q1.2254 -0.334 1.2554 -0.325Q1.2914 -0.315 1.3294 -0.3045Q1.3674 -0.294 1.3999 -0.278Q1.4324 -0.262 1.4524 -0.233Q1.4724 -0.204 1.4724 -0.156Q1.4724 -0.11 1.4549 -0.0775Q1.4374 -0.045 1.4059 -0.0255Q1.3744 -0.006 1.3319 0.003Q1.2894 0.012 1.2394 0.012ZM1.7811 0.012Q1.6971 0.012 1.6411 -0.0175Q1.5851 -0.047 1.5571 -0.108Q1.5291 -0.169 1.5291 -0.263Q1.5291 -0.358 1.5571 -0.4185Q1.5851 -0.479 1.6411 -0.5085Q1.6971 -0.538 1.7811 -0.538Q1.8571 -0.538 1.9086 -0.5095Q1.9601 -0.481 1.9861 -0.422Q2.0121 -0.363 2.0121 -0.269V-0.233H1.6541Q1.6561 -0.184 1.6691 -0.1505Q1.6821 -0.117 1.7096 -0.1005Q1.7371 -0.084 1.7821 -0.084Q1.8051 -0.084 1.8251 -0.09Q1.8451 -0.096 1.8601 -0.1085Q1.8751 -0.121 1.8836 -0.14Q1.8921 -0.159 1.8921 -0.184H2.0121Q2.0121 -0.134 1.9946 -0.097Q1.9771 -0.06 1.9456 -0.036Q1.9141 -0.012 1.8721 0Q1.8301 0.012 1.7811 0.012ZM1.6561 -0.319H1.8851Q1.8851 -0.352 1.8776 -0.375Q1.8701 -0.398 1.8566 -0.413Q1.8431 -0.428 1.8241 -0.4345Q1.8051 -0.441 1.7811 -0.441Q1.7421 -0.441 1.7156 -0.428Q1.6891 -0.415 1.6751 -0.388Q1.6611 -0.361 1.6561 -0.319Z")


def lockup(accent, tile, word, size=40):
    """The v2 lockup. `accent` sets "drum" and the arcs, `word` sets "wise"."""
    S = float(size)
    pad = 0.35 * S                          # keep-clear margin around the tile
    tx, ty = pad, pad
    base = ty + LOCK_TOP_EM * S
    # LOCK_EDGE_EM is measured from the WORD ORIGIN, but the tile starts one
    # LOCK_LEFT_EM to the left of it, so the width is the sum. Using the edge
    # figure alone makes the tile 0.243 em too narrow, which puts its right edge
    # through the "m" -- visible only at true aspect ratio, and the kind of thing
    # a squashed preview hides.
    tw, th = (LOCK_LEFT_EM + LOCK_EDGE_EM) * S, (LOCK_TOP_EM + LOCK_BASE_EM) * S
    wx = tx + LOCK_LEFT_EM * S
    ink_l = wx + 0.038 * S                  # the 'd' glyph's left side bearing
    cx, cy = ink_l + LOCK_ARC_X_EM * S, base - LOCK_ARC_Y_EM * S
    r1, r2 = (10 / 46) * S * LOCK_ARC_SC, (16 / 46) * S * LOCK_ARC_SC
    dr, sw = (3.5 / 46) * S * LOCK_ARC_SC, (2 / 46) * S * LOCK_ARC_SC
    W = wx + LOCK_WORD_EM * S + pad
    H = ty + th + pad
    # The two runs are placed, not set: each path is em-space geometry, so the
    # transform is the whole of the positioning. "wise" sits exactly one
    # LOCK_DRUM_EM along from the word origin, which is what keeps "drumwise"
    # reading as one word rather than two words with a gap.
    def run(dx, d, fill):
        return (f'<path transform="translate({wx + dx:.2f},{base:.2f}) '
                f'scale({S:g})" d="{d}" fill="{fill}"/>')
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.1f}" '
        f'height="{H:.1f}" viewBox="0 0 {W:.1f} {H:.1f}">'
        f'<rect x="{tx:.2f}" y="{ty:.2f}" width="{tw:.2f}" height="{th:.2f}" '
        f'rx="{0.4 * S:.2f}" fill="{tile}"/>'
        f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{dr:.2f}" fill="{accent}"/>'
        f'<path d="M {cx:.2f} {cy:.2f} m -{r1:.2f},0 a {r1:.2f},{r1:.2f} 0 0 1 '
        f'{2 * r1:.2f},0" fill="none" stroke="{accent}" stroke-width="{sw:.2f}" '
        f'stroke-linecap="round" opacity=".6"/>'
        f'<path d="M {cx:.2f} {cy:.2f} m -{r2:.2f},0 a {r2:.2f},{r2:.2f} 0 0 1 '
        f'{2 * r2:.2f},0" fill="none" stroke="{accent}" stroke-width="{sw:.2f}" '
        f'stroke-linecap="round" opacity=".35"/>'
        + run(0.0, GLYPH_DRUM, accent)
        + run(LOCK_DRUM_EM * S, GLYPH_WISE, word)
        + '</svg>')


ASSETS = {
    # On light backgrounds: navy tile, cyan mark.
    "drumwise-icon.svg":          lambda: icon(CYAN, NAVY),
    "drumwise-logo-light.svg":    lambda: lockup(CYAN, NAVY, INK),
    # On dark backgrounds the tile inverts. A navy tile on a navy page disappears.
    "drumwise-icon-inverse.svg":  lambda: icon(NAVY, CYAN),
    "drumwise-logo-dark.svg":     lambda: lockup(NAVY, CYAN, PAPER),
}


def contrast(hex1, hex2):
    def lum(h):
        c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
        c = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in c]
        return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
    a, b = sorted([lum(hex1), lum(hex2)], reverse=True)
    return (a + 0.05) / (b + 0.05)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="brand")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    print("  palette")
    for name, val in [("navy", NAVY), ("cyan", CYAN), ("ink", INK),
                      ("cyan-text", CYAN_TEXT)]:
        print(f"    {name:<10} {val}")

    print("\n  contrast checks")
    pairs = [("cyan on navy", CYAN, NAVY, 3.0),
             ("navy on cyan", NAVY, CYAN, 3.0),
             ("cyan on white", CYAN, "#FFFFFF", 4.5),
             ("cyan-text on white", CYAN_TEXT, "#FFFFFF", 4.5),
             ("ink on white", INK, "#FFFFFF", 4.5),
             ("white on navy", "#FFFFFF", NAVY, 4.5)]
    for label, f, b, need in pairs:
        r = contrast(f, b)
        ok = "ok" if r >= need else "FAILS"
        note = "  <- graphic only, never text" if label == "cyan on white" else ""
        print(f"    {label:<20} {r:4.1f}:1  (needs {need})  {ok}{note}")

    print()
    for name, fn in ASSETS.items():
        s = fn()
        open(os.path.join(a.out, name), "w").write(s)
        print(f"  wrote {name:<30} {len(s):>4} bytes")

    print("\n  the 'd' is OUTLINED -- no font dependency.")
    print("  Safe for src/web/logo.h: the device has no webfont to fetch, and this")
    print("  mark no longer needs one. Regenerate with tools/outline_glyph.py.")
