// drumwise -- MEASUREMENT GAUGES
//
// Every test piece ever made for this project, in one file, so none of it gets
// lost or deleted later. These are not parts; they are questions asked of the
// printer, and the answers they gave are recorded beside them.
//
//   mode = "pilot"     boss ladder -- self-tapping screw straight into PETG
//   mode = "insert"    boss ladder -- M2 heat-set brass insert
//   mode = "plate1"    fit-check coupon, mount tests
//   mode = "plate2"    fit-check coupon, fit tests
//   mode = "coupons"   both coupon plates side by side
//   mode = "plug"      blanking-plug ladder, pulled from dw-case.scad
//
// WHY A GAUGE AND NOT A PART
// --------------------------
// The Feather standoffs failed three times, each on a 3-hour case print, and
// each time the diagnosis moved:
//
//   2.6 pilot, M2.5  -- spins, never bites
//   2.4 pilot        -- changed on that diagnosis, then reverted
//   2.6 pilot, M2    -- "tightens securely" at the rear... but the board's rear
//                       holes are 2.0 mm, so the screw was a press fit in the
//                       BOARD. The boss was never holding it.
//   2.6 pilot        -- M3 will not enter, M2.5 spins, M2 is loose
//
// Ten and a half hours of printing, no answer. The pilot ladder settled it in
// ninety minutes: 1.9. THE LESSON IS THE FILE, NOT THE NUMBER -- when a fit is
// uncertain, print a gauge, not a part.
//
// USAGE
//   Open in OpenSCAD, F6, File > Export > Export as STL. Or:
//     openscad -o out.stl -D 'mode="insert"' gauges.scad
//   On Windows PowerShell 5.1 the inner quotes need escaping -- see the note
//   in the coupon section below, which was verified the hard way.
//
// PRINT EXACTLY AS THE CASE PRINTS -- same printer, filament, settings and
// place on the bed:
//   PETG, 0.2 layer (0.3 initial), 6 walls, 5 top/bottom, 30% gyroid,
//   240 / 75, 33 mm/s, 40% fan, NO support, skirt.
//   (was 235 until 19 Sep 2026; raised with the case after snap tabs cracked
//    across layer lines. If the case temperature moves again, move this too.)
// A boss printed differently has a different bore. That is the whole point.
//
// NOTE FOR check_coupon.py: it parses constants out of the text ABOVE the first
// `module`, so every value both profiles need must stay in that region. The
// coupon's boss constants are named coupon_boss_h / coupon_boss_od because the
// ladder profile has its own boss_h / boss_od with different values.

// The plug profile borrows conn_plug() from the case file. `use` imports
// modules only -- it does not run dw-case.scad's own geometry dispatch, and it
// does not import its variables, so nothing here collides.
use <dw-case.scad>

mode = "insert";   // "pilot" | "insert" | "plate1" | "plate2" | "coupons" | "plug"

// ---------------------------------------------------------------------------
// PROFILE: pilot -- self-tapping screw into plastic
// ---------------------------------------------------------------------------
//
// 1.8 to 2.7 in tenths. Tenths, not twentieths: a 0.4 mm nozzle approximates a
// hole this size with a handful of extrusions, so 2.10 and 2.15 would differ by
// less than the variation between two prints of the same file -- you would be
// reading noise.
//
// Ten rungs because the answer was genuinely unknown and every failure had been
// "too loose". ANSWERED: 1.9, confirmed on a printed case 17 Sep 2026.
pilots     = [1.8, 1.9, 2.0, 2.1, 2.2, 2.3, 2.4, 2.5, 2.6, 2.7];
pilot_h    = 6.0;       // same as the case -- depth matters, a blind hole
                        // resists differently from a through one

// ---------------------------------------------------------------------------
// PROFILE: insert -- M2 heat-set brass
// ---------------------------------------------------------------------------
//
// SIX RUNGS, NOT TEN. The pilot ladder was a search; this one was a
// confirmation, so it only had to bracket a prediction rather than sweep.
//
// The 0.25 mm shrinkage figure was measured at 235 C. The case moved to 240 to
// fix cracking snap tabs, and the first 240 print came back with a NOTICEABLY
// TIGHTER boss pilot at the same nominal 1.9 -- hotter PETG flows more, so
// holes finish smaller.
//
// That pushes the right bore UP, toward the top of the original 2.8-3.2 window.
// 3.3 is added to bracket from above rather than discover mid-ladder that the
// answer is off the end of it.
//
// Both failure directions here are expensive: too small splits or swells the
// boss, too large spins and cannot be re-cut. Bracket wide, print once.
//
// ANSWERED: 3.1, on the first ladder, 19 Sep 2026 at 240 C.
//   3.1  could NOT be pulled out under force      <- set in dw-case.scad
//   3.2  pulled out under some force
//   3.3  insert just sits in it
// No bulging on any rung, so a 1.45 mm boss wall takes the displaced melt.
//
// READ IT HOT. The cold test pointed at 3.3 and that was wrong -- a heat-set
// bore is supposed to REFUSE the insert cold. "The biggest hole is the one it
// fits" only meant 3.3 finishes at the insert's 3.00 OD. Useful by accident: it
// calibrated the shrinkage at 0.30 under nominal for a ~3 mm blind hole at
// 240 C, which is what put 3.1 in the frame.
bores      = [2.8, 2.9, 3.0, 3.1, 3.2, 3.3];

insert_len = 1.98;      // MEASURED 18 Sep 2026, with 3.00 OD
insert_h   = 2.4;       // bore depth -- deeper than the insert so it can seat
                        // flush or a touch below, never proud

// Screw-tip relief under the bore.
//
// The new stainless screws measure 4.98 overall / 1.40 head = 3.58 shank, less
// a 1.6 mm board = 1.98 into the insert. That matches insert_len exactly, which
// is ideal and also zero margin: an insert pressed a fraction proud, or a screw
// a tenth long, and the tip bottoms out and jacks the board up instead of
// clamping it. This relief costs nothing and removes that failure mode.
relief_d   = 2.2;
relief_h   = 2.0;


// ---------------------------------------------------------------------------
// PROFILE: plug -- blanking-plug fit
// ---------------------------------------------------------------------------
//
// The plug itself is NOT redefined here. This pulls conn_plug() straight out of
// dw-case.scad and asks it for four sizes, so the gauge can never drift from
// the part -- which is the failure the checkpoint mess was made of.
//
// plug_grow is how much bigger the body is than the 19 Sep baseline, applied to
// width and height together.
//
// WHY A LADDER RATHER THAN A CALCULATION. Two different feature types are in
// this fit -- a rectangular through-slot with a bridge over its top, and an
// external prism -- and the 0.30 mm shrinkage measured for the insert bore is a
// SMALL ROUND BLIND HOLE at 240 C. Extrapolating between feature types is what
// cost three case prints on the boss pilot. At 240 the pockets went LOOSER
// while the holes went tighter, so the two halves of this fit moved apart and
// neither 235 number transfers.
//
// KNOWN: grow 0.0 is too loose. It is the bottom bracket, not a candidate.
plug_grows = [0.0, 0.4, 0.8, 1.2];
plug_pitch = 16.0;

// Laid out flange-down, so the plug's HEIGHT runs along the base's Y and its
// pull tab runs with it. At the largest rung that reaches about 11.1 mm, plus
// the 1.2 mm flange overhang behind -- hence a deeper base than the boss
// ladders use.
//
// `use` does not import variables, only modules, so the two dimensions the
// layout needs are restated here. Keep them in step with dw-case.scad.
plug_wall       = 2.4;   // = wall
plug_flange_t   = 1.2;   // = plug_flange_t
plug_base_y     = 20.0;
plug_y0         = 3.0;   // spans y 1.8 .. 14.1 at the largest rung

// ---------------------------------------------------------------------------
// COMMON
// ---------------------------------------------------------------------------

boss_od    = 6.0;       // same as the case
boss_h     = 8.0;       // same as the case
                        //
                        // KEEP FULL HEIGHT EVEN FOR THE INSERT LADDER. The
                        // insert only engages the top 2 mm, so a stubby boss is
                        // tempting -- but it is pressed in HOT, and the
                        // surrounding plastic mass is what governs how the melt
                        // flows and where it goes. A short boss seats
                        // differently from the real one, which makes the test
                        // answer the wrong question.

pitch      = 14.0;
base_t     = 3.0;
base_y     = 16.0;
label_size = 3.2;
label_d    = 0.5;

$fn        = 64;   // finer of the two profiles -- the coupon circles want it

// ---------------------------------------------------------------------------


// ===========================================================================
// PROFILE: coupons -- ANSWERED, KEPT AS A RECORD
// ===========================================================================
//
// Two test plates that settled the five dimensions the box design depends on.
// All five questions are ANSWERED -- see ENCLOSURE.md. This is not open work;
// it is here because the numbers below are the evidence behind the case, and
// because a different printer or filament would need them re-run.
//
// Its boss constants are coupon_boss_h / coupon_boss_od. The ladder profiles
// above have their own boss_h / boss_od, and they differ: the coupon tested a
// 10 mm standoff, the case settled on 8 mm.
// PRINT IN PETG. Not PLA. PLA softens around 60 C and a dryer panel will exceed
// that; a PLA mount creeps and slides down the machine. This applies to the
// coupons too -- a PLA coupon would give you tolerances measured in a material
// you cannot use.
//
// The checkpoint system renames this file on every revision, so the examples
// below say <this-file>.scad rather than a name that goes stale. Substitute
// whatever this file is currently called.
//
// USAGE (macOS / Linux / bash / zsh)
//   openscad -o plate1.stl -D 'part="plate1"' <this-file>.scad
//   openscad -o plate2.stl -D 'part="plate2"' <this-file>.scad
// or just open it and switch `part` below. "both" lays them side by side for a
// single print, which is what you usually want.
//
// USAGE (Windows PowerShell 5.1)
//   VERIFIED on 5.1.26100. The bash line above does not fail here -- it renders
//   BOTH plates, quietly. Windows PowerShell uses "Legacy" argument passing: it
//   puts part="plate1" on the command line without escaping the inner quotes,
//   and the receiving argv parser then strips them, so OpenSCAD is handed the
//   bare identifier plate1. `part` becomes undef -- NOT "both" -- and the final
//   else branch at the bottom of this file catches it. The only sign is one
//   line, easily lost in the render stats:
//     WARNING: Ignoring unknown variable "plate1"
//   Escape the inner quotes with a backslash so the argv parser leaves them
//   alone. The outer single-quote does not protect them; it never reaches Windows.
//     openscad.com -o plate1.stl -D 'part=\"plate1\"' <this-file>.scad
//     openscad.com -o plate2.stl -D 'part=\"plate2\"' <this-file>.scad
//   Use openscad.com rather than openscad.exe -- the .com variant is the console
//   build, and it is the one that shows you that warning.
//   Cheap check that you got what you asked for: one plate reports Genus 4 and
//   about 8.4k vertices, both plates report Genus 10 and about 14k.
//
// USAGE (PowerShell 7.3+ / pwsh)
//   Do NOT carry the backslashes over. As of 7.3 the Windows default is
//   $PSNativeCommandArgumentPassing = 'Windows', which escapes embedded quotes
//   correctly for everything except cmd.exe, cscript, wscript and .bat/.cmd/
//   .js/.vbs/.wsf files. The bash-style line works as written there, and the
//   escaped version arrives with literal backslashes that OpenSCAD cannot parse.
//   UNVERIFIED: there was no pwsh on the machine this was checked on. If you
//   install one, re-run both spellings before trusting either.
//
// Every dimension is a named variable. When the calipers disagree with one of
// them, change the number here and nowhere else. check_coupon.py re-reads these
// same values and re-verifies the layout arithmetic, so a change that breaks a
// clearance gets caught rather than printed.

labels = true;          // embossed text. Set false if the printer smears 4 mm text.

// On Windows, rendering with labels on prints "Fontconfig error: Cannot load
// default config file". It is cosmetic and it fires only on the text() path --
// OpenSCAD falls back to a usable font and the glyphs are really in the mesh.
// Checked by rendering both ways: labels add ~6.5k vertices to plate 1
// (8384 with, 1824 without), and genus is 4 either way, since raised glyphs sit
// on the surface and cut no tunnels. Do not "fix" it by naming a font here.

// Empty means "whatever OpenSCAD's default is". Naming a specific font would add
// a dependency this part does not need -- a missing font is a warning on most
// builds but an error on some, and the labels are not load bearing.
label_font = "";


// ---------------------------------------------------------------------------
// ASSUMPTIONS -- these are the numbers under test. Do not trust them.
// ---------------------------------------------------------------------------
// Sources: the Feather form factor is a published standard and the PCB size is
// solid (2.0" x 0.9"). The HOLE SPACING is inferred as 1.8" x 0.7" -- holes one
// tenth of an inch in from each edge -- which is the conventional Feather
// pattern, but Adafruit publishes the authoritative figure only inside the fab
// print IMAGE on the downloads page, dimensioned in inches, and it could not be
// read mechanically. So it is an inference, not a citation.
//
// That is precisely why plate 1 carries a pin gauge and a printed ruler instead
// of just a hole pattern: if the inference is wrong, the coupon tells you BY HOW
// MUCH rather than merely failing.

feather_pcb_x   = 50.8;     // 2.0" - high confidence, form-factor standard
feather_pcb_y   = 22.9;     // 0.9" - high confidence
feather_hole_dx = 45.72;    // 1.8" - ASSUMED, under test
feather_hole_dy = 17.78;    // 0.7" - ASSUMED, under test
feather_hole_d  = 2.5;      // ASSUMED, under test

lis3dh_x        = 26.0;     // ENCLOSURE.md, "approximate"
lis3dh_y        = 18.0;     // ENCLOSURE.md, "approximate"
lis3dh_z        = 3.0;      // ENCLOSURE.md, "approximate"

// MEASURED, not invoiced. A bar out of the LOVIMAG 24-pack calipered at
// 58.98 x 9.74 x 2.77 against a nominal 60 x 10 x 3.
//
// The width is the one that mattered. At the invoiced 10.0 the three test
// pockets on plate 2 came out at 10.1 / 10.2 / 10.4, which against a real
// 9.74 bar is 0.36 / 0.46 / 0.66 mm of clearance -- every one of them loose,
// and the press-fit band this coupon exists to find sits below the smallest
// pocket it would have printed. Q3 would have returned "they all slide in"
// and told you nothing.
//
// Re-measure if a different batch is ever ordered. Sintered neodymium is
// pressed and ground, and 2-3% under nominal is ordinary rather than a defect.
magnet_w        = 9.74;     // 60 x 10 x 3 mm bar nominal (COSTS.md); measured
magnet_t        = 2.77;     // 15 Aug 2026, digital calipers, single bar

// ---------------------------------------------------------------------------
// DESIGN CHOICES
// ---------------------------------------------------------------------------
base1_t         = 3.0;      // plate 1 thickness
// Plate 2 thickness is DERIVED, not chosen. The pocket is cut to magnet_t, so
// whatever is left underneath is the floor the real enclosure will have between
// its magnets and the appliance panel -- and that floor is the whole reason the
// magnets go inside the box, because holding force falls off steeply with air
// gap. Hard-coding 4.0 worked only while magnet_t happened to be 3.0. The
// moment the bars measured 2.77 the floor silently became 1.23 mm, and the
// coupon would have been testing a thicker floor than the design intends.
//
// So it is magnet_t + mag_floor_t, written out rather than computed because
// check_coupon.py parses literals. That is not a weakness here: the checker
// asserts the relationship on every run, which is exactly how this mismatch was
// caught. If you change magnet_t and forget this line, the check fails loudly.
base2_t         = 3.77;     // = magnet_t 2.77 + mag_floor_t 1.0

// Boss height 10 mm reproduces the standoff the height stack in ENCLOSURE.md
// settled on: magnets and sensor occupy 0-3 mm, standoffs 3-10 mm, Feather and
// its USB-C jack 10-14.8 mm, then ~3 mm of air under a LiPo hanging at 18-24 mm.
// 12 mm leaves about 1 mm under the cell and 15 mm does not fit at all.
coupon_boss_h          = 10.0;
coupon_boss_od         = 6.0;

// FOUR DIFFERENT PILOT DIAMETERS, one per boss. Pilot size does not affect
// whether the board seats, so this costs nothing and answers "what pilot holds
// an M2.5 self-tapper in PETG without splitting the boss" in a single print
// instead of four. Too tight splits the boss along a layer line; too loose
// strips on the second insertion, which matters because you will open this
// enclosure again.
boss_pilots     = [2.0, 2.1, 2.2, 2.3];

// Corner signs, listed rather than computed. An earlier version derived these
// inside the loop with `sx = (i == 0 || i == 3) ? -1 : 1;`, which put a variable
// assignment inside a for-body -- something OpenSCAD's parser treats
// inconsistently across versions. Two explicit lists cost nothing, work
// everywhere, and are easier to read than the sign arithmetic was.
// Order is (-,-) (+,-) (+,+) (-,+), i.e. anticlockwise from bottom-left, and it
// must stay aligned with boss_pilots above so the embossed label beside each
// boss names that boss's actual pilot.
boss_sx         = [-1,  1,  1, -1];
boss_sy         = [-1, -1,  1,  1];

// Pin gauge: undersize relative to the 2.5 mm hole so a PASS means the spacing
// is right, not that the pins were shaved down by a tight fit.
pin_d           = 2.2;
pin_h           = 4.0;

// Magnet pocket clearances under test. A press fit wants a few tenths; which
// few tenths is a property of the printer, not of the design.
mag_clearances  = [0.1, 0.2, 0.4];
mag_pocket_len  = 25.0;     // a stub. Slide the 60 mm bar in partway.
mag_floor_t     = 1.0;      // material left between magnet and appliance panel

// THINNER FLOOR UNDER THE MAGNETS IS A REAL GAIN, and it is only available on a
// printed part. The shear analysis in ENCLOSURE.md derated a 1360 g rated bar to
// roughly 550 g through 2 mm of ABS. Pocketing the magnet down to 1 mm of PETG
// recovers a large part of that loss, because holding force falls off steeply
// with air gap. Do not take it to zero: an exposed magnet marks a painted panel
// and there is no longer anything holding the bar in.

lis3dh_clearance = 0.4;     // total, so 0.2 per side
lis3dh_pocket_d  = 1.0;     // a locating rim only, not the full 3 mm

// Tolerance ladder. Ream nothing, measure everything.
ladder_holes    = [2.0, 2.2, 2.4, 2.6, 2.8, 3.0, 3.2];
ladder_pitch    = 5.0;

// A block with no function except to be measured. Compare printed XY against
// nominal to learn this printer's offset; that single number corrects every
// dimension in the real enclosure.
ref_x           = 20.0;
ref_y           = 10.0;
ref_z           = 2.0;

// ---------------------------------------------------------------------------
// PLATE 1 -- mount tests
// ---------------------------------------------------------------------------
p1_x = 100.0;
p1_y = 76.0;

pin_cx  = 50.0;  pin_cy  = 55.0;     // pin gauge cluster centre
boss_cx = 50.0;  boss_cy = 20.0;     // boss cluster centre
ruler_y = 38.0;                      // between the two clusters
ruler_x0 = 20.0; ruler_x1 = 80.0;
// 2 mm pitch, not 1 mm: a 0.6 mm tick on a 1 mm pitch leaves a 0.4 mm gap, which
// a 0.4 mm nozzle bridges into a solid bar. 2 mm pitch leaves 1.4 mm and stays
// legible. Majors every 10 mm are drawn taller.
ruler_pitch = 2.0;
ruler_tick_h = 3.0; ruler_tick_w = 0.6; ruler_tick_z = 0.8;
ruler_major_h = 4.5;

// ---------------------------------------------------------------------------
// PLATE 2 -- fit tests
// ---------------------------------------------------------------------------
p2_x = 80.0;
p2_y = 52.0;

mag_x0     = 4.0;                       // left edge of the magnet pocket stubs
mag_cys    = [44.0, 32.0, 20.0];        // centre lines, tightest clearance at top
lis_x0     = 42.0;  lis_y0 = 30.0;      // LIS3DH pocket lower-left
ladder_x0  = 42.0;  ladder_y = 6.0;
ref_x0     = 42.0;  ref_y0 = 13.0;

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------

is_insert = (mode == "insert");
vals      = is_insert ? bores : pilots;
base_x    = pitch * len(vals) + 6.0;

module hole(v) {
    if (is_insert) {
        // bore from the top face down
        translate([0, 0, base_t + boss_h - insert_h])
            cylinder(h = insert_h + 0.01, d = v);
        // narrower relief below it for the screw tip
        translate([0, 0, base_t + boss_h - insert_h - relief_h])
            cylinder(h = relief_h + 0.01, d = relief_d);
    } else {
        translate([0, 0, base_t + boss_h - pilot_h])
            cylinder(h = pilot_h + 0.01, d = v);
    }
}

module boss_ladder() {
difference() {
    union() {
        cube([base_x, base_y, base_t]);
        for (i = [0 : len(vals) - 1])
            translate([6.0 + i * pitch, base_y / 2, base_t])
                cylinder(h = boss_h, d = boss_od);
    }

    for (i = [0 : len(vals) - 1]) {
        translate([6.0 + i * pitch, base_y / 2, 0]) hole(vals[i]);

        // Value beside each boss, recessed into the base.
        //
        // The first ladder carried only a "5 LADDER" heading, so the value had
        // to be counted out from the end -- smallest first, 5 mm pitch. On a
        // press fit you want to know exactly which rung held, not which rung
        // you think you are looking at.
        translate([6.0 + i * pitch - 4.5, 1.2, base_t - label_d])
            linear_extrude(label_d + 0.1)
                text(str(vals[i]), size = label_size, font = "");
    }
}

}

module emboss(txt, size = 4.0, h = 0.6) {
  if (labels)
    linear_extrude(height = h)
      text(txt, size = size, halign = "left", valign = "baseline",
           font = label_font);
}

// A raised witness outline, drawn as four bars rather than a differenced shell
// so the CSG tree stays cheap and the preview stays fast.
module witness_rect(x, y, z, w, h, t, line = 0.6) {
  translate([x, y, z]) {
    cube([w, line, t]);
    translate([0, h - line, 0]) cube([w, line, t]);
    cube([line, h, t]);
    translate([w - line, 0, 0]) cube([line, h, t]);
  }
}

// ---------------------------------------------------------------------------
// plate 1
// ---------------------------------------------------------------------------

module plate1() {
  difference() {
    union() {
      cube([p1_x, p1_y, base1_t]);

      // --- pin gauge: four pins at the ASSUMED spacing ---
      // Drop the Feather over these. If it seats flat on all four, the spacing
      // above is correct and the printed-boss approach is safe. If it does not,
      // read the mismatch off the ruler below and report the number.
      for (sx = [-1, 1], sy = [-1, 1])
        translate([pin_cx + sx * feather_hole_dx / 2,
                   pin_cy + sy * feather_hole_dy / 2, base1_t])
          cylinder(d = pin_d, h = pin_h);

      // --- boss cluster: the real mount, at the real height ---
      for (i = [0 : 3])
        translate([boss_cx + boss_sx[i] * feather_hole_dx / 2,
                   boss_cy + boss_sy[i] * feather_hole_dy / 2, base1_t])
          cylinder(d = coupon_boss_od, h = coupon_boss_h);

      // --- ruler, for quantifying a failure instead of just observing one ---
      // Majors are picked by index rather than by testing `x` against a multiple
      // of ten: x accumulates in floating point across the range, so an equality
      // test against a round number is not reliable. ruler_x0 is a multiple of
      // 10 and the pitch is 2, so every fifth tick is a major.
      for (i = [0 : floor((ruler_x1 - ruler_x0) / ruler_pitch)])
        translate([ruler_x0 + i * ruler_pitch - ruler_tick_w / 2, ruler_y,
                   base1_t])
          cube([ruler_tick_w,
                (i % 5 == 0) ? ruler_major_h : ruler_tick_h,
                ruler_tick_z]);
      translate([ruler_x0 - ruler_tick_w / 2, ruler_y - 1.0, base1_t])
        cube([ruler_x1 - ruler_x0 + ruler_tick_w, 1.0, ruler_tick_z]);

      if (labels) {
        translate([4, p1_y - 6, base1_t]) emboss("1 PIN GAUGE", 4.0);
        translate([4, 33.0, base1_t]) emboss("2 BOSS 10mm", 4.0);
        // Pilot diameter beside each boss, so a stripped one is identifiable
        // after the fact rather than guessed at.
        for (i = [0 : 3])
          translate([boss_cx + boss_sx[i] * feather_hole_dx / 2 + 4,
                     boss_cy + boss_sy[i] * feather_hole_dy / 2 - 1.5, base1_t])
            emboss(str(boss_pilots[i]), 3.5);
      }
    }

    // --- pilot holes ---
    // These go right THROUGH the plate, deliberately: on a coupon you want to
    // see how far the screw engaged and whether the boss split. In the real
    // enclosure the pilot must be BLIND, because the floor is the face that
    // touches the appliance and a screw tip breaking through reintroduces
    // exactly the air gap that putting the magnets inside was meant to remove.
    for (i = [0 : 3])
      translate([boss_cx + boss_sx[i] * feather_hole_dx / 2,
                 boss_cy + boss_sy[i] * feather_hole_dy / 2, -1])
        cylinder(d = boss_pilots[i], h = base1_t + coupon_boss_h + 2);
  }

  // --- PCB outline witness lines around the pin gauge ---
  // Assumes the hole pattern is CENTRED on the PCB, which is a separate
  // assumption from the spacing itself. If the board seats on all four pins but
  // hangs over these lines unevenly, the pattern is offset rather than
  // mis-spaced -- a different correction, and one that is invisible without
  // something to compare the edges against.
  witness_rect(pin_cx - feather_pcb_x / 2, pin_cy - feather_pcb_y / 2, base1_t,
               feather_pcb_x, feather_pcb_y, 0.4);
}

// ---------------------------------------------------------------------------
// plate 2
// ---------------------------------------------------------------------------

module plate2() {
  difference() {
    union() {
      cube([p2_x, p2_y, base2_t]);

      // reference block: measured, not used
      translate([ref_x0, ref_y0, base2_t]) cube([ref_x, ref_y, ref_z]);

      if (labels) {
        translate([4, 1.5, base2_t]) emboss("3 MAGNET FIT", 3.5);
        translate([lis_x0, lis_y0 - 4.0, base2_t]) emboss("4 LIS3DH", 3.5);
        translate([14.0, 5.0, base2_t]) emboss("5 LADDER", 3.5);
      }
    }

    // --- magnet pocket stubs, three clearances ---
    for (i = [0 : len(mag_clearances) - 1]) {
      w = magnet_w + mag_clearances[i];
      translate([mag_x0, mag_cys[i] - w / 2, base2_t - magnet_t])
        cube([mag_pocket_len, w, magnet_t + 1]);
    }

    // --- LIS3DH locating pocket ---
    translate([lis_x0, lis_y0, base2_t - lis3dh_pocket_d])
      cube([lis3dh_x + lis3dh_clearance, lis3dh_y + lis3dh_clearance,
            lis3dh_pocket_d + 1]);

    // --- tolerance ladder ---
    for (i = [0 : len(ladder_holes) - 1])
      translate([ladder_x0 + i * ladder_pitch, ladder_y, -1])
        cylinder(d = ladder_holes[i], h = base2_t + 2);
  }

  // Clearance value beside each magnet stub. Raised, because an engraved label
  // inside a pocket wall would change the fit it is labelling.
  if (labels)
    for (i = [0 : len(mag_clearances) - 1])
      translate([mag_x0 + mag_pocket_len + 1.5, mag_cys[i] - 1.5, base2_t])
        emboss(str("+", mag_clearances[i]), 3.5);
}

// ---------------------------------------------------------------------------



// Four plugs in a row, each labelled with its grow value in the base under it.
//
// FLANGE DOWN. rotate([-90,0,0]) sends the plug's insertion axis to -Z, which
// lands the flange's outer face on the base and stands the body up from it.
//
// rotate([90,0,0]) -- the first attempt -- sends it to +Z instead and stands
// every plug flange-UPWARD. The flange overhangs the body by plug_flange on all
// four sides, so that is a 1.2 mm unsupported ledge per plug. Caught in Cura
// before printing, 19 Sep 2026.
//
// Flange down is also the right orientation on its own merits: w and h are the
// two dimensions being tested, and this puts both of them in the XY plane where
// they print as perimeters rather than as a stack of layers.
module plug_ladder() {
    n     = len(plug_grows);
    bx    = plug_pitch * n + 6.0;
    depth = plug_wall + plug_flange_t;   // plug's full insertion-axis extent

    difference() {
        cube([bx, plug_base_y, base_t]);
        for (i = [0 : n - 1])
            translate([6.0 + i * plug_pitch - 4.5, 1.2, base_t - label_d])
                linear_extrude(label_d + 0.1)
                    text(str(plug_grows[i]), size = label_size, font = "");
    }
    for (i = [0 : n - 1])
        translate([6.0 + i * plug_pitch, plug_y0, base_t + depth])
            rotate([-90, 0, 0]) conn_plug(grow = plug_grows[i]);
}

// ===========================================================================

if (mode == "plate1")       plate1();
else if (mode == "plate2")  plate2();
else if (mode == "coupons") { plate1(); translate([0, p1_y + 6, 0]) plate2(); }
else if (mode == "plug")    plug_ladder();
else                        boss_ladder();   // "pilot" and "insert"

// ---------------------------------------------------------------------------
// READING IT -- pilot
// ---------------------------------------------------------------------------
//
// Use the screw you actually intend to ship with. That is almost certainly M2,
// because it is the only size that passes all four of the board's holes -- the
// module end is sized for M2 and will not take an M2.5.
//
//   Will not start, or splits the boss along a layer line   -- too small
//   Turns freely, no resistance, pulls straight out          -- too large
//   Needs a driver, cuts thread, and RESISTS BEING PULLED    -- that is it
//
// Test by pulling, not by feel. A screw can feel tight while it is only
// rubbing, which is exactly how this went wrong the first time -- and the
// second time the grip was coming from the board, not the boss.
//
// Then drive a screw into the winning boss three or four times. A pilot that
// holds once and strips on reassembly is no good: these cases get opened again.
//
// ---------------------------------------------------------------------------
// READING IT -- insert
// ---------------------------------------------------------------------------
//
// Soldering iron with a heat-set tip at ~250 C. Press slowly and KEEP IT
// SQUARE; a tilted insert is very hard to correct once the plastic has set.
//
//   Sinks with no resistance, or plastic wells up around it  -- too large
//   Will not start square, or splits the boss                -- too small
//   Needs steady pressure, stops flush, no bulge outside     -- that is it
//
// Check the OUTSIDE of the boss as well as the top. A bore that is too tight
// displaces melt outward and swells the boss, which will not show on the top
// face but will stop the board sitting flat.
//
// Then run a screw in and out three or four times and pull on it. The whole
// reason for brass is that it survives repeated assembly where self-tapped
// PETG does not -- so test the thing you are buying.
//
// Set boss_pilot in dw-case.scad to whichever rung won, and add the relief
// hole below it. DO NOT make that change mid-batch.

