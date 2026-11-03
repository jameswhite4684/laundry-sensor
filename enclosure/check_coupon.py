#!/usr/bin/env python3
"""Verify gauges.scad's layout arithmetic and draw a plan view of it.

WHY THIS EXISTS
---------------
There is no OpenSCAD, FreeCAD, cadquery, trimesh or numpy-stl available in the
environment where gauges.scad was written, so the mesh was never rendered and
never inspected. That is a real gap and this script does not close it: it cannot
tell you the solid is manifold, or that a boss prints cleanly, or that the part
looks right.

What it CAN do is the part that actually goes wrong in practice. Nearly every
defect in a plate like this is arithmetic -- two features that overlap, a label
sitting on the pocket it names, a feature off the edge of the plate, a wall left
thinner than the nozzle. Those are checkable without a mesh, and this checks
them, then draws a plan view so the layout can be looked at rather than trusted.

The constants are PARSED OUT OF gauges.scad rather than copied. A copy would
drift the first time a dimension changed, and then this script would be
cheerfully verifying a part nobody is printing.

    python3 check_coupon.py            # assert only
    python3 check_coupon.py --svg      # also write coupon-plan.svg
"""

import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCAD = HERE / "gauges.scad"  # all gauges in one file; see its header note

# Minimum printable wall, for a 0.4 mm nozzle at two perimeters plus a margin.
MIN_WALL = 1.0
# Required air gap between unrelated features, so a slicer does not merge them.
MIN_GAP = 0.8

# Liberation Sans metrics, deliberately pessimistic: overestimating the width of
# a label means a marginal collision is reported rather than printed.
CHAR_ADVANCE = 0.62   # of em
CAP_HEIGHT = 0.73     # of em


# --------------------------------------------------------------------------
# parse
# --------------------------------------------------------------------------

def parse_scad(path):
    """Pull top-level `name = number;` and `name = [a, b, c];` assignments.

    Statements are split on the semicolon, not the newline: gauges.scad puts
    pairs like `pin_cx = 50; pin_cy = 55;` on one line, and a line-anchored
    regex silently drops the second one -- which is worse than failing, because
    the checker would then verify a layout using a default it invented.

    Only the text above the first `module` is considered, so loop variables
    inside the geometry cannot be mistaken for constants.
    """
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"//[^\n]*", "", text)
    head = text.split("\nmodule ", 1)[0]
    vals = {}
    for stmt in head.split(";"):
        m = re.match(r"\s*(\w+)\s*=\s*(.+)\s*$", stmt, re.S)
        if not m:
            continue
        name, raw = m.group(1), m.group(2).strip()
        if raw.startswith("["):
            try:
                vals[name] = [float(v) for v in raw.strip("[]").split(",")]
            except ValueError:
                pass
        else:
            try:
                vals[name] = float(raw)
            except ValueError:
                pass
    return vals


V = parse_scad(SCAD)

REQUIRED = [
    "feather_pcb_x", "feather_pcb_y", "feather_hole_dx", "feather_hole_dy",
    "feather_hole_d", "lis3dh_x", "lis3dh_y", "lis3dh_z", "magnet_w",
    "magnet_t", "base1_t", "base2_t", "coupon_boss_h", "coupon_boss_od", "boss_pilots",
    "pin_d", "pin_h", "mag_clearances", "mag_pocket_len", "mag_floor_t",
    "lis3dh_clearance", "lis3dh_pocket_d", "ladder_holes", "ladder_pitch",
    "ref_x", "ref_y", "ref_z", "p1_x", "p1_y", "pin_cx", "pin_cy", "boss_cx",
    "boss_cy", "ruler_y", "ruler_x0", "ruler_x1", "ruler_tick_h",
    "ruler_tick_w", "p2_x", "p2_y", "mag_x0", "mag_cys", "lis_x0", "lis_y0",
    "ladder_x0", "ladder_y", "ref_x0", "ref_y0",
]
missing = [k for k in REQUIRED if k not in V]
if missing:
    sys.exit(f"FAIL: gauges.scad is missing constants: {', '.join(missing)}")

g = V.__getitem__

problems = []
notes = []


def bad(msg):
    problems.append(msg)


# --------------------------------------------------------------------------
# feature model: everything is an axis-aligned box in plan
# --------------------------------------------------------------------------

class Feat:
    def __init__(self, plate, kind, name, x0, y0, x1, y1):
        self.plate, self.kind, self.name = plate, kind, name
        self.x0, self.y0, self.x1, self.y1 = x0, y0, x1, y1

    def gap_to(self, o):
        dx = max(self.x0 - o.x1, o.x0 - self.x1)
        dy = max(self.y0 - o.y1, o.y0 - self.y1)
        if dx >= 0 or dy >= 0:
            return max(dx, dy)
        return -min(-dx, -dy)      # negative == overlap depth


def circle(plate, kind, name, cx, cy, d):
    r = d / 2
    return Feat(plate, kind, name, cx - r, cy - r, cx + r, cy + r)


def rect(plate, kind, name, x, y, w, h):
    return Feat(plate, kind, name, x, y, x + w, y + h)


def label(plate, name, x, y, size, text):
    w = len(text) * size * CHAR_ADVANCE
    return Feat(plate, "label", f"label {name!r}", x, y, x + w, y + size * CAP_HEIGHT)


feats = []

# ---- plate 1 ----
for sx in (-1, 1):
    for sy in (-1, 1):
        cx = g("pin_cx") + sx * g("feather_hole_dx") / 2
        cy = g("pin_cy") + sy * g("feather_hole_dy") / 2
        feats.append(circle(1, "pin", f"pin({sx:+d},{sy:+d})", cx, cy, g("pin_d")))

BOSS_SIGNS = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
for i, (sx, sy) in enumerate(BOSS_SIGNS):
    cx = g("boss_cx") + sx * g("feather_hole_dx") / 2
    cy = g("boss_cy") + sy * g("feather_hole_dy") / 2
    feats.append(circle(1, "boss", f"boss{i} pilot {g('boss_pilots')[i]}",
                        cx, cy, g("coupon_boss_od")))
    feats.append(label(1, f"pilot{i}", cx + 4, cy - 1.5, 3.5,
                       str(g("boss_pilots")[i])))

feats.append(rect(1, "ruler", "ruler",
                  g("ruler_x0") - g("ruler_tick_w") / 2, g("ruler_y") - 1.0,
                  g("ruler_x1") - g("ruler_x0") + g("ruler_tick_w"),
                  g("ruler_tick_h") + 1.0))

feats.append(rect(1, "outline", "PCB outline",
                  g("pin_cx") - g("feather_pcb_x") / 2,
                  g("pin_cy") - g("feather_pcb_y") / 2,
                  g("feather_pcb_x"), g("feather_pcb_y")))

feats.append(label(1, "title1", 4, g("p1_y") - 6, 4.0, "1 PIN GAUGE"))
feats.append(label(1, "title2", 4, 33.0, 4.0, "2 BOSS 10mm"))

# ---- plate 2 ----
for i, cy in enumerate(g("mag_cys")):
    w = g("magnet_w") + g("mag_clearances")[i]
    feats.append(rect(2, "pocket", f"magnet pocket +{g('mag_clearances')[i]}",
                      g("mag_x0"), cy - w / 2, g("mag_pocket_len"), w))
    feats.append(label(2, f"mag{i}", g("mag_x0") + g("mag_pocket_len") + 1.5,
                       cy - 1.5, 3.5, f"+{g('mag_clearances')[i]}"))

feats.append(rect(2, "pocket", "LIS3DH pocket", g("lis_x0"), g("lis_y0"),
                  g("lis3dh_x") + g("lis3dh_clearance"),
                  g("lis3dh_y") + g("lis3dh_clearance")))

for i, d in enumerate(g("ladder_holes")):
    feats.append(circle(2, "hole", f"ladder {d}",
                        g("ladder_x0") + i * g("ladder_pitch"), g("ladder_y"), d))

feats.append(rect(2, "ref", "reference block", g("ref_x0"), g("ref_y0"),
                  g("ref_x"), g("ref_y")))

feats.append(label(2, "title3", 4, 1.5, 3.5, "3 MAGNET FIT"))
feats.append(label(2, "title4", g("lis_x0"), g("lis_y0") - 4.0, 3.5, "4 LIS3DH"))
feats.append(label(2, "title5", 14.0, 5.0, 3.5, "5 LADDER"))


# --------------------------------------------------------------------------
# checks
# --------------------------------------------------------------------------

# 1. everything on the plate
for f in feats:
    px, py = (g("p1_x"), g("p1_y")) if f.plate == 1 else (g("p2_x"), g("p2_y"))
    if f.x0 < 0 or f.y0 < 0 or f.x1 > px or f.y1 > py:
        bad(f"plate {f.plate}: {f.name} runs off the plate "
            f"[{f.x0:.2f},{f.y0:.2f}]-[{f.x1:.2f},{f.y1:.2f}] vs {px}x{py}")

# 2. nothing collides. The PCB outline is a witness line drawn AROUND the pin
#    cluster, so it is expected to enclose the pins and is exempt from them --
#    but not from anything else, since an outline crossing a label is still a
#    defect.
EXEMPT = {("outline", "pin")}
for i in range(len(feats)):
    for j in range(i + 1, len(feats)):
        a, b = feats[i], feats[j]
        if a.plate != b.plate:
            continue
        if (a.kind, b.kind) in EXEMPT or (b.kind, a.kind) in EXEMPT:
            continue
        gap = a.gap_to(b)
        if gap < MIN_GAP:
            verb = "overlaps" if gap < 0 else f"is only {gap:.2f} mm from"
            bad(f"plate {a.plate}: {a.name} {verb} {b.name} "
                f"(need {MIN_GAP} mm)")

# 3. boss wall thickness at the largest pilot
thinnest = (g("coupon_boss_od") - max(g("boss_pilots"))) / 2
if thinnest < MIN_WALL:
    bad(f"boss wall is {thinnest:.2f} mm at the {max(g('boss_pilots'))} mm "
        f"pilot, below the {MIN_WALL} mm minimum")
else:
    notes.append(f"boss wall at largest pilot: {thinnest:.2f} mm")

# 4. walls between adjacent magnet pockets
cys, cls = g("mag_cys"), g("mag_clearances")
order = sorted(range(len(cys)), key=lambda i: cys[i])
for a, b in zip(order, order[1:]):
    wa = (g("magnet_w") + cls[a]) / 2
    wb = (g("magnet_w") + cls[b]) / 2
    wall = (cys[b] - wb) - (cys[a] + wa)
    if wall < MIN_WALL:
        bad(f"wall between magnet pockets +{cls[a]} and +{cls[b]} is "
            f"{wall:.2f} mm, below {MIN_WALL} mm")
    else:
        notes.append(f"wall between magnet pockets +{cls[a]}/+{cls[b]}: "
                     f"{wall:.2f} mm")

# 5. the magnet pocket must leave the floor thickness it claims to
floor = g("base2_t") - g("magnet_t")
if abs(floor - g("mag_floor_t")) > 1e-9:
    bad(f"base2_t {g('base2_t')} minus magnet_t {g('magnet_t')} leaves "
        f"{floor:.2f} mm, but mag_floor_t says {g('mag_floor_t')}")
else:
    notes.append(f"floor under magnets: {floor:.2f} mm")

# 6. the LIS3DH pocket is a locating rim, not a well the part disappears into
if g("lis3dh_pocket_d") >= g("lis3dh_z"):
    bad(f"lis3dh_pocket_d {g('lis3dh_pocket_d')} is not shallower than the "
        f"part's {g('lis3dh_z')} mm height")
if g("lis3dh_pocket_d") >= g("base2_t") - MIN_WALL:
    bad(f"lis3dh pocket leaves only {g('base2_t') - g('lis3dh_pocket_d'):.2f} mm "
        f"of floor")

# 7. ladder holes must not merge
step = g("ladder_pitch") - max(g("ladder_holes"))
if step < MIN_WALL:
    bad(f"ladder pitch leaves {step:.2f} mm between the largest holes")
else:
    notes.append(f"ladder wall at largest hole: {step:.2f} mm")

# 8. the pin must be a gauge, not an interference fit -- otherwise a PASS only
#    means the pins got shaved down on the way in
if g("pin_d") >= g("feather_hole_d"):
    bad(f"pin_d {g('pin_d')} is not smaller than the {g('feather_hole_d')} mm "
        f"hole, so the gauge cannot distinguish spacing from force")
else:
    notes.append(f"pin clearance in hole: "
                 f"{g('feather_hole_d') - g('pin_d'):.2f} mm total")

# 9. the pin must still be tall enough to register through the PCB (1.6 mm)
if g("pin_h") < 1.6 + 1.0:
    bad(f"pin_h {g('pin_h')} barely clears a 1.6 mm PCB")

# 10. the hole pattern has to actually fit on the PCB it is attributed to
if g("feather_hole_dx") >= g("feather_pcb_x"):
    bad("hole spacing dx exceeds the PCB length")
if g("feather_hole_dy") >= g("feather_pcb_y"):
    bad("hole spacing dy exceeds the PCB width")
else:
    notes.append(f"hole inset from PCB edge: "
                 f"{(g('feather_pcb_x') - g('feather_hole_dx')) / 2:.2f} mm "
                 f"long, {(g('feather_pcb_y') - g('feather_hole_dy')) / 2:.2f} mm short")

# 11. the boss height must match the stack ENCLOSURE.md settled on
if abs(g("coupon_boss_h") - 10.0) > 1e-9:
    bad(f"boss_h is {g('coupon_boss_h')}, not the 10 mm the height stack in "
        f"ENCLOSURE.md concluded (12 leaves ~1 mm under the cell, 15 will not fit)")


# --------------------------------------------------------------------------
# plan view
# --------------------------------------------------------------------------

def svg():
    pad, gapy = 8.0, 10.0
    w = max(g("p1_x"), g("p2_x")) + 2 * pad
    h = g("p1_y") + g("p2_y") + gapy + 2 * pad
    off = {1: (pad, pad), 2: (pad, pad + g("p1_y") + gapy)}
    fill = {"pin": "#00D2D3", "boss": "#284561", "pocket": "#8aa6bd",
            "hole": "#1A1D21", "ref": "#c9d6e2", "ruler": "#c9d6e2",
            "outline": "none", "label": "none"}
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}mm" '
           f'height="{h}mm" viewBox="0 0 {w} {h}">',
           f'<rect width="{w}" height="{h}" fill="#ffffff"/>']
    for p in (1, 2):
        ox, oy = off[p]
        pw = g("p1_x") if p == 1 else g("p2_x")
        ph = g("p1_y") if p == 1 else g("p2_y")
        # SVG y grows downward; the model's y grows upward. Flip inside the
        # group so every coordinate below is written in model space.
        out.append(f'<g transform="translate({ox},{oy + ph}) scale(1,-1)">')
        out.append(f'<rect x="0" y="0" width="{pw}" height="{ph}" '
                   f'fill="#f4f6f8" stroke="#284561" stroke-width="0.4"/>')
        for f in feats:
            if f.plate != p:
                continue
            fw, fh = f.x1 - f.x0, f.y1 - f.y0
            if f.kind in ("pin", "boss", "hole"):
                out.append(f'<circle cx="{(f.x0 + f.x1) / 2:.3f}" '
                           f'cy="{(f.y0 + f.y1) / 2:.3f}" r="{fw / 2:.3f}" '
                           f'fill="{fill[f.kind]}"/>')
            elif f.kind == "outline":
                out.append(f'<rect x="{f.x0:.3f}" y="{f.y0:.3f}" '
                           f'width="{fw:.3f}" height="{fh:.3f}" fill="none" '
                           f'stroke="#e06c00" stroke-width="0.35" '
                           f'stroke-dasharray="2 1.5"/>')
            elif f.kind == "label":
                out.append(f'<rect x="{f.x0:.3f}" y="{f.y0:.3f}" '
                           f'width="{fw:.3f}" height="{fh:.3f}" fill="none" '
                           f'stroke="#b0bcc7" stroke-width="0.25"/>')
            else:
                out.append(f'<rect x="{f.x0:.3f}" y="{f.y0:.3f}" '
                           f'width="{fw:.3f}" height="{fh:.3f}" '
                           f'fill="{fill[f.kind]}" stroke="#284561" '
                           f'stroke-width="0.2"/>')
        out.append("</g>")
        # Caption outside the flipped group, so the text is not mirrored.
        out.append(f'<text x="{ox}" y="{oy - 2}" font-family="sans-serif" '
                   f'font-size="4" fill="#1A1D21">PLATE {p} '
                   f'({pw:g} x {ph:g} mm)</text>')
    out.append("</svg>")
    return "\n".join(out)


if "--svg" in sys.argv:
    (HERE / "coupon-plan.svg").write_text(svg(), encoding="utf-8")
    print(f"wrote {HERE / 'coupon-plan.svg'}")

for n in notes:
    print(f"  ok   {n}")
if problems:
    print()
    for p in problems:
        print(f"  FAIL {p}")
    sys.exit(f"\n{len(problems)} layout problem(s).")
print(f"\nlayout OK: {len(feats)} features, "
      f"{sum(1 for f in feats if f.plate == 1)} on plate 1, "
      f"{sum(1 for f in feats if f.plate == 2)} on plate 2.")
print("NOT verified: mesh validity, printability, or appearance. "
      "No CAD kernel available here.")
