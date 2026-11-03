// Anet E10 bed harness clamp -- anchored strain-relief pair
//
// Print TWO clamps, so FOUR pieces: 2 bases and 2 caps. One clamp anchors the
// bundle to the Y carriage, the other to the frame. Between them the cable
// hangs in a deliberate slack loop, so no printed part ever spans the moving
// gap and nothing is loaded in bending. That is the whole design idea: the
// previous brace cracked because a rigid part sat in a path that flexes on
// every layer.
//
// Render:  open in OpenSCAD, press F6, then File > Export > Export as STL.
//          Set `part` to "base", export. Set it to "cap", export again.
//          Set it to "both" to check the two halves line up first.
// Print:   PETG, 6 walls, 50% gyroid, no supports, skirt.

part = "both";          // "base", "cap", or "both"

// ------------------------------------------------- MEASURE THESE TWO FIRST

bundle_d      = 7.0;    // sleeve OD RELAXED, not squeezed. Measured 6.0 with
                        // firm caliper pressure, so ~7 at rest. Size the
                        // channel to the relaxed bundle -- the screws do the
                        // clamping, not the channel.
mount_screw_d = 4.4;    // clearance for whatever you bolt the foot to

// Gather the wires as they will sit and measure across them. Clamping is meant
// to stop the bundle sliding, NOT to compress it -- a hard clamp creates a new
// stress riser exactly where the jacket enters, which is the failure you are
// designing out.

// ------------------------------------------------------------- other params

clamp_len     = 26.0;   // along the cable run
wall          = 4.0;    // material around the channel -- this part is structural
clearance     = 0.6;    // added to the bundle diameter

cable_screw_d = 3.4;    // M3 clearance, base and cap pull together
counterbore_d = 6.4;    // M3 socket head
counterbore_h = 3.0;
nut_af        = 5.7;    // M3 nut across flats (5.5 nominal + clearance)
nut_h         = 2.8;    // pocket depth, M3 nut is 2.4 thick
screw_gap     = 5.0;    // material between channel wall and screw centre

foot_len      = 20.0;   // mounting tab reach beyond the body
foot_h        = 5.0;    // tab thickness -- thick on purpose
slot_len      = 7.0;    // slotted hole gives adjustment at assembly

flare         = 2.0;    // trumpet at each channel mouth, 45 degrees
                        // MUST stay smaller than `wall`. The flare grows the
                        // bore radius, so a flare >= wall eats straight through
                        // the floor at the end faces and opens a hole in the
                        // underside. Floor left at the mouth = wall - flare.
gusset        = 6.0;    // triangular brace at the foot/body junction

$fn           = 72;

// ------------------------------------------------------------------ derived

chan_r  = (bundle_d + clearance) / 2;
body_h  = chan_r + wall;            // channel centreline sits at body_h
cap_h   = chan_r + wall;
screw_x = chan_r + screw_gap;
body_w  = 2 * (screw_x + wall + cable_screw_d / 2);

// ------------------------------------------------------------------ channel
//
// One module, used by both halves. Positioned with its centreline on z = 0;
// each half translates it so only the relevant half intersects that piece.
// The flares mean the cable bends over a radius on the way out instead of over
// a square edge. A square edge is what saws through insulation and breaks
// strands one at a time -- it is the single most important feature here.

module channel() {
    // straight bore, over-long so it cuts cleanly through both end faces
    translate([0, -clamp_len / 2 - 1, 0])
        rotate([-90, 0, 0])
            cylinder(h = clamp_len + 2, r = chan_r);

    // trumpet at the +Y mouth
    translate([0, clamp_len / 2 - flare, 0])
        rotate([-90, 0, 0])
            cylinder(h = flare + 0.01, r1 = chan_r, r2 = chan_r + flare);

    // trumpet at the -Y mouth
    translate([0, -clamp_len / 2 + flare, 0])
        rotate([90, 0, 0])
            cylinder(h = flare + 0.01, r1 = chan_r, r2 = chan_r + flare);
}

module screw_holes(h, z) {
    for (s = [-1, 1])
        translate([s * screw_x, 0, z])
            cylinder(h = h, d = cable_screw_d, center = true);
}

// A right-triangle prism. Used as a brace where the foot meets the body --
// this is where a bracket like this cracks, so it gets material rather than
// a decorative fillet.
// Extruded along X across the full width. The polygon's two axes land on +Y
// and +Z, so placed at the inside corner it fills outward along the foot and
// upward against the body.
module gusset_prism(size, width) {
    rotate([90, 0, 90])
        linear_extrude(width, center = true)
            polygon([[0, 0], [size, 0], [0, size]]);
}

// --------------------------------------------------------------------- base

module base() {
    difference() {
        union() {
            translate([0, 0, body_h / 2])
                cube([body_w, clamp_len, body_h], center = true);

            translate([0, clamp_len / 2 + foot_len / 2, foot_h / 2])
                cube([body_w, foot_len, foot_h], center = true);

            // brace the foot against the body
            translate([0, clamp_len / 2, foot_h])
                gusset_prism(gusset, body_w);
        }

        translate([0, 0, body_h]) channel();
        screw_holes(body_h * 3, body_h / 2);

        // Captured nuts recessed into the UNDERSIDE, so the base still sits
        // flat against whatever it bolts to. Without these the nuts would
        // stand proud underneath and the clamp would rock on them.
        for (s = [-1, 1])
            translate([s * screw_x, 0, -0.01])
                cylinder(h = nut_h, r = nut_af / (2 * cos(30)), $fn = 6);

        // slotted mounting hole
        hull()
            for (s = [-1, 1])
                translate([0, clamp_len / 2 + foot_len / 2 + s * slot_len / 2,
                           foot_h / 2])
                    cylinder(h = foot_h * 3, d = mount_screw_d, center = true);
    }
}

// ---------------------------------------------------------------------- cap

module cap() {
    difference() {
        translate([0, 0, cap_h / 2])
            cube([body_w, clamp_len, cap_h], center = true);

        channel();                                  // centreline on z = 0
        screw_holes(cap_h * 3, cap_h / 2);

        // counterbores, opening upward
        for (s = [-1, 1])
            translate([s * screw_x, 0, cap_h - counterbore_h])
                cylinder(h = counterbore_h + 1, d = counterbore_d);
    }
}

// -------------------------------------------------------------------- build

if (part == "base") base();
if (part == "cap")  cap();
if (part == "both") {
    base();
    // flipped and lifted, showing how the two halves close on the cable
    translate([0, 0, body_h + cap_h + 14])
        rotate([180, 0, 0])
            cap();
}

// ------------------------------------------------------------------ fitting
//
// PRINT ORIENTATION. Base: foot flat on the bed, channel opening upward. Cap:
// counterbores upward. Neither needs support. This matters -- printed this way
// the layers run across the foot, so bending load at the foot is carried along
// the layers rather than trying to peel them apart. The brace that keeps
// breaking almost certainly had its layers the other way round.
//
// WHERE THE BED-END CLAMP MOUNTS. On the Y CARRIAGE, not on the heated plate.
// The plate runs at 75 C and PETG softens near 80, so a clamp bolted to the
// plate under screw tension will creep and slowly release. The carriage runs
// far cooler.
//
// THE HARNESS IS SOLDERED DIRECTLY TO THE BED -- there is no connector. That
// makes the solder joint the fragile element, so the clamp goes BETWEEN the
// joint and the loop, as close to the joint as it will sit. All movement then
// happens downstream of the clamp and the joint sees none of it.
//
// Full run:  solder joint -> short service loop -> carriage clamp ->
//            hanging slack loop -> frame clamp
//
// The two-piece design exists for this reason: with no connector you cannot
// thread a closed clamp onto the cable, but you can lay it into the base and
// bolt the cap down.
//
// SLACK LOOP. Fit the carriage clamp first, run the bed to BOTH extremes of Y,
// and set the frame clamp so the loop never pulls tight and never touches the
// frame or the floor at either end. If it goes taut at one extreme, the load
// lands on the solder joints and you are back where you started.
//
// CLAMP PRESSURE. Tighten until the bundle will not slide when pulled by hand,
// then stop. Visible compression of the jacket means too tight.
//
// A wrap of self-amalgamating tape or heatshrink around the bundle where it
// sits in the channel spreads the clamping load and adds abrasion protection.
// Worth doing on the carriage end, which sees the most movement.
//
// HARDWARE. Two M3 screws per clamp, long enough to pass through the cap and
// most of the base. Nuts are not needed if you thread into the base directly;
// with PETG at 6 walls that holds fine for a clamp load.
