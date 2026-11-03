// Anet E10 bed leveling knob
// 16 mm OD, captured M3 nut, printed in PETG.
//
// Render:  open in OpenSCAD, press F6, then File > Export > Export as STL.
// Print:   flange face down on the bed, no supports, 4 walls, 30% infill.
//
// Every dimension below is a parameter. If the first one comes out tight or
// loose, change the number and re-export -- do not scale the STL in the
// slicer, because scaling shrinks the nut pocket along with everything else.

// ---------------------------------------------------------------- parameters

knob_d        = 16.0;   // outer diameter across the lobes
knob_h        = 6.0;    // body height -- was 8.0, cut by a quarter

screw_d       = 3.4;    // clearance hole for an M3 screw (3.0 + 0.4 slop)

// M3 HEAT-SET INSERT, not captured nuts.
//
// The nut version did not work. Stacking two M3 nuts was meant to fix the
// stripping by doubling thread engagement and anti-spin area, and it did not --
// a nut in a printed pocket is held only by friction against plastic, and once
// it starts to turn there is nothing left to stop it.
//
// An insert is fused in: it goes in hot, the plastic flows into the knurling,
// and the thread is brass. It will outlast the knob.
//
// MEASURE THE INSERTS. These are nominal for an M3 with ~4.6 mm OD; kits vary.
// The bore should be a few tenths UNDER the insert's outside diameter, since
// the insert displaces plastic outward as it seats.
insert_d      = 4.2;    // bore -- insert OD less ~0.4
insert_h      = 5.5;    // depth, a little deeper than the insert is long

flange_d      = 18.0;   // thin skirt at the base -- grip and turn reference
flange_h      = 1.2;

lobes         = 6;      // scallop count, matches the stock knob feel
lobe_r        = 2.3;    // scallop cutter radius -- bigger = deeper grip
lobe_offset   = 8.6;    // distance from centre to scallop cutter axis

chamfer       = 0.6;    // top edge break, keeps the first layer tidy

$fn           = 96;

// --------------------------------------------------------------------- build

module insert_bore() {
    cylinder(h = insert_h, d = insert_d);
}

module scallops() {
    for (i = [0 : lobes - 1])
        rotate([0, 0, i * 360 / lobes])
            translate([lobe_offset, 0, -1])
                cylinder(h = knob_h + flange_h + 2, r = lobe_r);
}

module knob() {
    difference() {
        union() {
            // base flange
            cylinder(h = flange_h, d = flange_d);
            // main body, chamfered at the top
            translate([0, 0, flange_h])
                cylinder(h = knob_h - chamfer, d = knob_d);
            translate([0, 0, flange_h + knob_h - chamfer])
                cylinder(h = chamfer, d1 = knob_d, d2 = knob_d - 2 * chamfer);
        }

        // grip scallops, cut through the body but NOT the flange
        translate([0, 0, flange_h]) scallops();

        // through hole for the screw
        translate([0, 0, -1])
            cylinder(h = knob_h + flange_h + 2, d = screw_d);

        // insert bore, entered from the underside
        translate([0, 0, -0.01])
            insert_bore();
    }
}

knob();

// ------------------------------------------------------------------ assembly
//
// The nut pushes into the pocket from the bottom. It should need light thumb
// pressure -- if it drops in freely, put a spot of superglue on one flat so it
// cannot spin while you adjust.
//
// FITTING THE INSERT. Soldering iron at about 250 C with a heat-set tip, insert
// on the tip, press it in slowly and KEEP IT SQUARE. A tilted insert is very
// hard to correct once the plastic has set, and a knob is small enough that a
// few degrees of tilt shows.
//
// Press until it sits flush with, or just below, the face. Proud and the knob
// will not seat flat against the spring.
//
// With a 5.5 mm bore in a 7.2 mm knob there is 1.7 mm of solid material above
// it, which is what the screw pulls against. Do not deepen insert_h without
// raising knob_h to match.
//
// Print four, not one. A single new knob alongside three old ones gives each
// corner a different feel, which makes levelling harder than it needs to be.
//
// PETG softens near 80 C and the bed runs 75. The knob sits below the plate on
// the end of a screw so it runs far cooler than that, but do not leave the bed
// at ABS temperatures with these fitted.
