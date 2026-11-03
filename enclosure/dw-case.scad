// drumwise sensor enclosure -- BOTTOM half
//
// Built from COUPON-MEASURED numbers, not nominal ones. Every clearance in this
// file traces to the 14 Sep 2026 coupon on the Anet E10. See ENCLOSURE.md
// "Coupon results". If the printer changes materially, re-run the coupon before
// trusting this part.
//
// Render:  open in OpenSCAD, F6, File > Export > Export as STL.
//          Set `part` to "bottom", "lid", or "both" to preview the assembly.
// Print:   PETG, no supports, 6 walls, 5 top/bottom, 30% gyroid.
//          Bottom -- floor down, as modelled.
//          Lid    -- flip 180 about X in the slicer, outer face on the plate.
//          Plug   -- flange face down on the plate, tab pointing up.
//
// ORIENTATION IN SERVICE. This is a vertical-panel mount. The FLOOR is the face
// that touches the appliance -- it carries the magnets and the accelerometer,
// because it is the only surface with a stiff path into the machine. The -Y
// wall faces the ground: that is where the leak-sensor cable leaves, so water
// running down the case exterior sheds away instead of tracking in.

// ---------------------------------------------------------------------------
// MEASURED INPUTS -- all from the coupon or calipers. Do not "tidy" these.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// BUILD SWITCHES -- the three things you change. Everything below is design.
// ---------------------------------------------------------------------------
part      = "lid";      // "bottom" | "lid" | "plug" | "both"
unit_id   = "01";       // moulds DW-01 into both halves. A STRING, so leading
                        // zeros survive and "A1" is legal.
boss_mode = "insert";   // "pilot" = M2 x 4 into PETG, DW-01 only
                        // "insert" = M2 heat-set brass, DW-02 onward

// --- why unit_id is moulded in, and why it is not the MAC ------------------
//
// Bench discipline: six identical cases with snap-on lids will get their lids
// mixed up, and a mismatched pair should be visible at a glance rather than
// discovered later. Hence BOTH halves.
//
// NOT THE MAC, deliberately. Twelve hex characters is unreadable at this size,
// but the real objection is build order: moulding a MAC means pairing a board
// to a case BEFORE the case exists, so cases could not be batched. And a board
// swapped after a repair turns a moulded MAC into a confident lie, which is
// worse than no label at all.
//
// Short ID here, unit -> device id -> appliance mapping in UNITS.md. The
// physical part carries the key; the file carries the record.

// --- why two fastener profiles --------------------------------------------
//
//   "pilot"   M2 x 4 self-tapping straight into PETG. What DW-01 was printed
//             with. Works, but a thread cut in plastic wears every time the
//             case is opened, and these get opened.
//   "insert"  M2 heat-set brass, 3.00 OD x 1.98 long, with the new stainless
//             screws. Survives repeated assembly, which is the whole point.
//
// SWITCHED TO "insert" AT DW-02, 19 Sep 2026. DW-01 keeps pilots -- it is
// already the odd unit out for the cable barbs, and only one case exists. Do
// not mix: the screws differ too, see UNITS.md.


hole_shrink   = 0.4;    // COUPON: round holes finish ~0.4 under nominal.

pocket_comp   = 0.8;    // FIRST ARTICLE, 15 Sep: rectangular pockets finish
                        // about 0.5 under nominal too, and every one of them
                        // came out too tight to accept its part:
                        //
                        //   sensor pocket   25.25 x 17.56  vs part 25.60 x 17.70
                        //   magnet pocket    9.40 wide     vs bar   9.71
                        //   XH pocket        6.85 deep     vs body  6.95
                        //
                        // Added to every pocket dimension below rather than
                        // patched into each clearance separately -- the
                        // clearances then stay readable as what they are, and
                        // one number tracks the printer.
                        //
                        // 0.8 rather than the measured ~0.5, DELIBERATELY, and
                        // this is the important part:
                        //
                        // NOTHING IN THIS CASE IS A PRESS FIT. The magnets are
                        // epoxied, the accelerometer is epoxied, the XH header
                        // is held by ribs and epoxy. So these pockets do not
                        // need to be the right size -- they need to be BIG
                        // ENOUGH. A pocket 0.3 loose is filled by adhesive and
                        // holds exactly as well; a pocket 0.1 tight stops the
                        // build and costs another 3.5 hour print.
                        //
                        // The error is asymmetric, so bias toward loose. A test
                        // tile was drafted to pin this down to a tenth and then
                        // abandoned -- it was a press-fit experiment for a
                        // bonded assembly, and it would have cost five hours to
                        // answer a question that does not need answering.

magnet_l      = 58.95;  // RE-MEASURED 15 Sep. Nominal 60, actually 58.95
magnet_w      = 9.71;   // CALIPERED, not the invoiced 10.0
magnet_t      = 2.77;   // CALIPERED, not the invoiced 3.0
magnet_clear  = 0.25;   // across the bar, on top of pocket_comp
magnet_len_clear = 0.5; // along it. Was 1.0 -- but the bar is epoxied and its
                        // length is not a fit, so the slack was just case
                        // length. With pocket_comp on top there is still 1.3.

lis3dh_x      = 25.6;   // RE-MEASURED 15 Sep against the printed pocket. The
lis3dh_y      = 17.7;   // 25.0 x 17.0 taken on the 14th was under.
lis3dh_z      = 4.6;    // overall height, PCB 1.6 plus components. NOT the 3.0
                        // the old stack assumed -- but it still clears: 1 mm
                        // down in its pocket puts the top at 3.6, and the
                        // Feather sits at 10.
lis3dh_clear  = 0.4;    // total, so 0.2 per side

feather_pcb_x   = 50.8;  // 2.0" -- form-factor standard
feather_hole_dx = 45.72; // 1.8" -- VERIFIED by the coupon pin gauge

// THE FOUR HOLES ARE NOT A RECTANGLE.
//
// The pair at the module end sits wider than the pair at the USB end. On the
// first article the two USB-end screws went in and the module-end ones did not
// line up, which is what surfaced it.
//
// The coupon appeared to confirm 45.72 x 17.78 -- but two of its pins printed
// oversize and the gauge snapped during handling, so in practice it only ever
// had to seat on one pair. A partial pass read as a full one.
//
// Do not "tidy" these into a single number.
feather_hole_dy_usb  = 17.78;   // 0.7", the end that fitted
feather_hole_dy_ant  = 19.25;   // MEASURED on the board, module end
usb_overhang    = 1.0;   // MEASURED. ENCLOSURE.md guessed 5-7 mm and warned
                         // this dimension costs a print if you get it wrong;
                         // it was pessimistic. The jack barely proud of the
                         // board edge means the board sits further +X and the
                         // case needs less length than the 56-58 mm allowed.

boss_pilot    = 1.9;    // MEASURED on a dedicated boss ladder, not derived.
                        // Use M2 x 4 SCREWS.
                        //
                        // 1.9 cuts thread and holds. 2.0 also holds but less
                        // securely, and everything from 2.1 up spins.
                        //
                        // WHY THREE CASE PRINTS FAILED TO FIND THIS: every
                        // earlier value came from applying the coupon's measured
                        // hole shrinkage -- 0.4 on a 2.8 mm through-hole -- to a
                        // 2 mm blind hole. That model predicted a 2.6 nominal
                        // would finish near 2.0. The ladder says otherwise: a
                        // 1.9 nominal is what finishes near an M2's 1.6 core,
                        // so a SMALL BLIND HOLE SHRINKS ABOUT 0.25, not 0.6.
                        //
                        // Shrinkage is not one number. It varies with diameter
                        // and with whether the hole is blind or through, and
                        // extrapolating from one feature to a different one is
                        // how this went wrong three times in a row.
                        //
                        // THE BOARD'S OWN HOLES DIFFER TOO: the module end is
                        // sized for M2, the USB end is larger and takes M2.5. So
                        // M2 is the only screw that passes through all four.
                        //
                        // If a boss ever strips on reassembly, go to 2.0 -- it
                        // held, just less firmly. Do not go tighter than 1.9.
boss_pilot_h  = 3.0;    // REDUCED from 6.0 with boss_h. A 6 mm pilot in a
                        // 3.8 mm boss goes through the floor. An M2 x 4 puts
                        // 2.4 mm below the board, so 3.0 still clears it.
                        // (DW-01 was printed at boss_h 8 with a 6 mm pilot.)
                        //
                        // NEVER full boss depth. A blind hole to the bottom
                        // gives displaced plastic nowhere to go and splits the
                        // boss along a layer line.
                        //
                        // SCREWS ARE M2 x 4, and the length matters. The board
                        // is 1.6 thick, so a 4 leaves ~2.4 mm in the boss --
                        // six threads at M2's 0.4 pitch. An M2 x 8 would bottom
                        // out against the end of this pilot before its head
                        // reached the board: tight in the hand, clamping
                        // nothing.

// --- insert profile ----------------------------------------------------
//
// MEASURED on the gauges.scad insert ladder, 19 Sep 2026, printed at 240 C
// alongside the case. Six bores, pressed hot at ~250 C:
//
//   3.1  could NOT be pulled out under force      <- this one
//   3.2  pulled out under some force
//   3.3  insert just sits in it
//
// No bulging on any of them, so the 1.5 mm boss wall absorbs the displaced melt
// without swelling outward.
//
// THE COLD TEST FIRST SAID 3.3, AND THAT WAS THE WRONG READING. A heat-set bore
// is SUPPOSED to refuse the insert cold -- you melt your way in. "The largest
// hole is the one it fits" meant 3.3 finishes at the insert's 3.00 OD, a slip
// fit with nothing to grip. It also calibrated the shrinkage: a ~3 mm blind
// hole finishes about 0.30 under nominal at 240 C, which is what put 3.1 (0.2
// of interference) in the frame.
insert_bore   = 3.1;
insert_bore_h = 2.4;    // deeper than the 1.98 insert, so it can seat flush or
                        // a touch below, never proud

// Screw-tip relief under the bore.
//
// The stainless screws are 4.98 overall / 1.40 head = 3.58 shank, less a 1.6 mm
// board = 1.98 into the insert. That equals insert length exactly -- ideal, and
// zero margin. An insert pressed a fraction proud, or a screw a tenth long, and
// the tip bottoms out and jacks the board up instead of clamping it down.
insert_relief_d = 2.2;
insert_relief_h = 1.0;  // REDUCED from 2.0 when boss_h dropped to 3.8.
                        // bore 2.4 + relief 2.0 = 4.4 is DEEPER THAN THE BOSS,
                        // so the old value would have bored straight through
                        // into the floor -- and section 1 is explicit that a
                        // screw tip breaking through reintroduces the air gap
                        // that putting the magnets inside was meant to remove.
                        // 2.4 + 1.0 = 3.4 leaves 0.4 mm of boss under it.

// ---------------------------------------------------------------------------
// CASE
// ---------------------------------------------------------------------------

// Case LENGTH is derived, like the depth. The 82 mm this started at came from
// the LeMotech box in ENCLOSURE.md and nothing actually needs it: the Feather
// plus its USB overhang is ~56 mm, and the bar is 60.5. What sets the length is
// the bar, plus a clear strip at the -X end with enough floor for the cable
// exit and its two zip-tie posts. Everywhere else the magnets own the floor.
// Free floor at the -X end. Two jobs: it holds the connector pocket, and what
// is left over is the antenna keepout.
//
// The pocket now needs body(11.4) + one rib(2.4) = 13.8, so this cannot go
// below about 14 without the rib landing on a magnet pocket -- and a rib over a
// pocket stands on nothing, because the pocket removes the floor beneath it.
//
// That is the real reason the case cannot get much shorter. Its length is
// clear_x + the magnet pocket, and the magnet is 58.95 mm.
clear_x       = 14.0;
mag_end_gap   = 0.0;    // bar's far end butts the +X wall, same as the sides.
                        // Nothing is undercut: the pocket is below the floor
                        // line and the wall stands on it.

// ---------------------------------------------------------------------------
// MAGNET COUNT -- the one knob that resizes the case
// ---------------------------------------------------------------------------
//
// Bars PER SIDE of the sensor, so the total is twice this. 2 gives the four-bar
// layout ENCLOSURE.md specifies and inner_y ~70. 1 gives two bars and inner_y
// ~50 -- about a quarter less case.
//
// ALWAYS SYMMETRIC, never both bars on one side. Three reasons:
//
//   - The mount has to resist rotation, not just sliding. All the holding force
//     on one side of the centre of mass lets the assembly pivot about it, and a
//     dryer panel shakes for 45 minutes at a time.
//   - The accelerometer sits in the gap BETWEEN the bars, and the clamping
//     argument in ENCLOSURE.md depends on it being bracketed. Bars on one side
//     only leave the sensor cantilevered, which is the coupling this whole
//     design exists to get right.
//   - Peeling starts at an edge. Two bars at opposite edges resist it; two
//     together leave a long unsupported edge to start from.
//
// WHETHER 1 IS ENOUGH IS UNPROVEN. The four-bar figure derates a 1360 g bar to
// ~105 g through 2 mm of ABS, and two bars against an 85 g assembly was judged
// too thin. But this case has a 1 mm floor, not 2 mm, and holding force falls
// off steeply with gap -- so two bars here are plausibly worth what three or
// four were in the moulded box. Plausibly is not measured. Print at 2, fit only
// two bars, mount it and leave it a week before committing the other units.
magnets_per_side = 1;

mag_edge      = 0.0;    // pocket butts straight against the wall's inner face.
                        //
                        // Was 3.1, then 1.5, both arbitrary. Zero is better
                        // than either: it buys the central gap back without
                        // growing the case -- which is what paid for widening
                        // mag_gap to 27.5 when the rear boss spacing turned out
                        // to be 19.25 -- and it gives the bar a flat reference
                        // to butt against, so it sits square while the epoxy
                        // cures instead of needing to be eyeballed.
                        //
                        // It costs nothing structurally. The pockets are cut
                        // INTO the floor while the walls stand ON it, so the
                        // wall's footprint is entirely outboard of the pocket
                        // and nothing is undercut. There is still the full
                        // 2.4 mm of wall between the magnet and the outside.
mag_gap       = 27.5;   // clear space between the two groups. Sized for the
                        // FEATHER BOSSES, not for the sensor -- the bosses are
                        // the larger constraint, and putting one on a magnet
                        // pocket leaves it standing on nothing.
                        //
                        // 27.5, not 24, because the boss spacing at the module
                        // end turned out to be 19.25 rather than 17.78. Widen
                        // the bosses and this has to widen with them: 19.25 +
                        // 6 mm of boss + ~1 mm margin each side. At 24 both
                        // rear bosses overhung a magnet pocket by 0.6 mm.
                        //
                        // Anything that changes feather_hole_dy_ant must be
                        // checked against this number.
wall          = 2.4;    // 6 perimeters at 0.4
wall_h        = 16.0;   // internal height of this half

corner_r      = 3.5;    // vertical corner radius, both halves
inner_r       = corner_r - wall;    // cavity corners follow the outside
lid_cham      = 2.0;    // chamfer where the lid's top face meets its walls

mag_floor_t   = 1.0;    // material between magnet and appliance panel
floor_t       = magnet_t + mag_floor_t;     // 3.77
sensor_pocket_d = magnet_t;                 // same depth, same 1 mm floor

boss_od       = 6.0;
boss_h        = 3.8;    // Was 10, then 8, now 3.8.
                        //
                        // DRIVEN BY A COLLISION, 26 Sep 2026: the STEMMA QT
                        // connector on top of the Feather fouled the battery.
                        // Lowering the board was chosen over raising lid_h --
                        // the case does not need to get taller to solve a
                        // clearance problem that has slack underneath it.
                        //
                        // FLOOR: 1.97 mm clear above the sensor.
                        //
                        // The previous comment here claimed the LIS3DH "tops
                        // out at 3.6 mm (4.6 tall, 1 mm down in its pocket)"
                        // and that the board could not go below ~4.5. THAT WAS
                        // STALE. sensor_pocket_d was later deepened from 1.0 to
                        // magnet_t (2.77) to match the magnets, so the sensor
                        // actually tops out at 1.83 and there was 2.7 mm more
                        // room than the file admitted. A derived value moved
                        // and the comment describing its consequence did not.
                        //
                        // CEILING -- AND THIS ONE IS A REAL COMPROMISE.
                        // Section 2 wants the antenna 10-15 mm off the panel.
                        // Antenna height is boss_h + floor_t, so this gives
                        // 7.57 -- well outside that band, where 8.0 gave 11.8
                        // and sat inside it.
                        //
                        // Taken deliberately, on evidence section 2 did not
                        // have: DW-01 measured -53 dBm, and section 2's advice
                        // is explicitly conditional -- "IF range is marginal".
                        // -53 is not marginal.
                        //
                        // VERIFIED 26 Sep 2026, and the compromise is free:
                        //
                        //   lid off, bench      -77 dBm
                        //   lid on, bench       -71
                        //   mounted on dryer    -67
                        //
                        // Same BSSID and channel on all three, so these are
                        // comparable. No penalty is detectable anywhere in the
                        // chain -- the case, the magnets and a steel panel
                        // 7.57 mm behind the antenna cost nothing measurable.
                        // A real problem here would be 10-20 dB and could not
                        // hide in a few dB of wander.
                        //
                        // The upward trend is position, not gain: plastic does
                        // not add 6 dB. The washer simply sits closer to that
                        // AP, and the panel probably reflects.
                        //
                        // METHOD NOTE. The first attempt compared -53 against
                        // -75 and concluded nothing, because the device had
                        // roamed between two of the house's three APs. RSSI
                        // without a BSSID beside it is not a measurement --
                        // /api/status now reports both.

// Neither fastener may reach the floor. Caught the hard way when boss_h went
// 8.0 -> 3.8 and both depths were left behind.
assert(insert_bore_h + insert_relief_h < boss_h,
       "insert bore + relief is deeper than the boss -- it would break the floor");
assert(boss_pilot_h < boss_h,
       "boss_pilot_h is deeper than the boss -- it would break the floor");

// --- snap retention ----------------------------------------------------
snap_x        = [30.0, 58.0];   // along the long walls, clear of the connector
snap_w        = 14.0;   // snap width. Was 10 -- wider is more material to
                        // deflect, so more force to pull off, and it costs
                        // nothing.
snap_h        = 3.0;    // bump height, tip to tail
lead_rise     = 0.5;    // shallow insertion ramp -- cams in easily
ret_rise      = 1.5;    // retention face, 45 degrees over snap_proj
snap_proj     = 1.5;    // bump projection from the lip's outer face.
                        //
                        // It has to cross lip_fit (0.8) before it reaches the
                        // rebated wall at all, so only 0.7 of this is actual
                        // engagement. Do not reduce it thinking 1.5 is
                        // generous -- most of it is spent on clearance.
snap_drop     = 5.0;    // rim down to the BOTTOM of the bump / groove.
                        //
                        // The catch -- the material above the groove that the
                        // bump hooks under -- is what is left over:
                        //
                        //   catch = snap_drop - snap_h - snap_tol
                        //         = 5.0 - 3.0 - 0.25 = 1.75 mm
                        //
                        // That is the number that decides whether the lid stays
                        // on. Raise snap_drop to strengthen it, and raise lip_h
                        // to match, since the bump has to fit on the lip.
snap_tol      = 0.25;
groove_d      = 1.9;    // groove depth from y = 0. The rebate already takes
                        // the wall's face back to 1.2, so this cuts 0.7 beyond
                        // it -- matching the bump's 0.7 of engagement -- and
                        // leaves 0.5 mm of wall, backed by the full 2.4 below
                        // the rebate.

// WHY THE FIRST VERSION DID NOT SNAP AT ALL.
//
// The bump was triangular in section with the apex pointing outward. A 0.4 mm
// nozzle cannot reproduce a point: the slicer simply drops anything narrower
// than one extrusion, so the last half-millimetre never printed. What came out
// was a rounded stub projecting maybe 0.3 mm -- against a 0.35 mm lip clearance,
// leaving nothing at all to engage the groove.
//
// Now a TRAPEZOID with a 0.8 mm flat outer face, which is two extrusions wide
// and prints at full height. Both flanks are still sloped, so it cams in on
// assembly and needs no support whichever way up it prints.
//
// General rule this cost a print to learn: never rely on a printed feature
// narrower than the nozzle. Give every functional edge a flat at least two
// extrusion widths across.

relief_gap    = 1.0;    // between bump edge and its relief slot
relief_w      = 1.6;    // slot width -- wide enough to print cleanly

pry_w         = 14.0;   // finger recess at the -X seam
pry_h         = 2.2;
pry_d         = 1.2;

// --- lid ---------------------------------------------------------------
lid_h         = 8.0;    // internal depth, and it is a clearance calculation
                        // rather than a guess:
                        //
                        //   JST, tallest thing on the board          15.05
                        //   bottom's rim                             16.0
                        //   lid ceiling  = 16 + lid_h                24.0
                        //   cell hangs from it, 7.5 thick            16.5-24.0
                        //   gap over the JST                          1.45
                        //
                        // MEASURED on the first assembly: 4.3 mm of dead space
                        // at lid_h 10, so 2 mm came out. 12 was the original and
                        // gave 5.5 -- most of it doing nothing.
                        //
                        // DO NOT GO BELOW 8. What is left is the space the pouch
                        // swells into. A 7.5 mm cell growing 10% needs 0.75, and
                        // a cell that grows into the Feather instead is a fire
                        // rather than a fit problem. 8 keeps roughly triple the
                        // margin on that; 7 would not.
// THE LIP IS SHALLOW EVERYWHERE AND DEEP ONLY AT THE TABS.
//
// Three versions of this, and the failures are worth keeping:
//
//   v1  3.0 uniform          no catch, lid pulled straight off
//   v2  5.0 sides / 3.0 ends deep enough to catch, but a SQUARE step at each
//                            end put four sharp transitions in a 1.2 mm wall,
//                            and it broke at the corners on 18 Sep
//   v3  3.0 uniform, with a RAMPED local extension to 5.0 at each tab
//
// v2's mistake was treating depth as a property of which side you are on. It
// is a property of what the lip is DOING at that point: 5 mm is needed only
// where a bump has to hang low enough to leave a catch above its groove. That
// is two ~20 mm zones out of a 245 mm perimeter, not two whole sides.
//
// The ramps are the other half. Any abrupt height change in a thin wall is a
// crack starter, which is what the square steps proved -- so the deep zones
// blend into the shallow ring instead of stepping into it.
lip_h         = 5.0;    // depth AT THE TABS. Sets the catch, via
                        // catch = snap_drop - snap_h - snap_tol.
lip_h_base    = 3.0;    // depth everywhere else -- alignment only.
                        //
                        // HARD CEILING, not a preference. The +X end is the USB
                        // face and the jack tops out at z 12.6; 3.0 stops the
                        // lip at 13.0. Raise this and the lip goes through the
                        // port, which is exactly what v2's uniform 5.0 did.
tab_zone      = 20.0;   // width of the deep zone at each tab, before the ramps.
                        // Must clear the relief slots, which sit at
                        // snap_w/2 + relief_gap = 8.0 either side of centre.
tab_ramp      = 4.0;    // horizontal blend from deep to shallow, per side.
                        // 2 mm of drop over 4 mm reads as a gentle wedge rather
                        // than a step, which is the entire point.
end_cut       = 2.5;    // rim rebate only -- how far in from each end face the
                        // rebate shallows out. Must exceed the lip's corner
                        // radius (inner_r + lip_off = 1.5).
lip_t         = 1.2;    // lip thickness -- HALF the wall, deliberately. See
                        // lid_lip() for why full thickness does not work.
lip_clear     = 1.2;    // REBATE DEPTH into the case's rim. Leaves 1.2 mm of
                        // wall there, backed by the full 2.4 below it.
lip_fit       = 0.8;    // clearance between lip and rebate, per side.
                        //
                        // MEASURED, not chosen. The first printed pair came out
                        // with a 49.50 lip going into a 48.50 opening -- 1 mm of
                        // interference against nominals of 48.32 and 49.02. So
                        // this printer grows an external feature ~0.59 per side
                        // and shrinks an internal one ~0.26: about 0.85 of
                        // tolerance before any working fit at all.
                        //
                        // The original bug was worse than a wrong number: the
                        // rebate and the lip were BOTH inner + 2*lip_clear, so
                        // there was zero design clearance. They were drawn
                        // touching, and then the printer added a millimetre.

lipo_x        = 60.0;   // MEASURED cell, 60 x 37.5 x 7.5
lipo_y        = 37.5;
lipo_clear    = 0.4;    // per side. Was 1.0, which gave 2.0 mm of total slack --
                        // and with the cell slid to one side that showed up as
                        // a ~1.85 mm gap at one rib, which looked like an error
                        // and was not.
                        //
                        // Safe to tighten because the corral only constrains
                        // the cell IN PLAN. Pouch cells swell in THICKNESS, and
                        // the ribs hang 4.5 mm off the ceiling against a 7.5 mm
                        // cell, so it protrudes past them and is free to grow
                        // downward. That clearance is the one that matters and
                        // it is untouched.
lipo_edge     = 1.5;    // from the +Y wall. Pushed out to 1.5 rather than
                        // centred, which widens the -Y channel the battery lead
                        // runs in from 2.77 to about 4.3 mm. The cell does not
                        // care where it sits; the cable does.
rib_t         = 2.0;
rib_len       = 14.0;
rib_h         = 4.5;

// --- battery cable retention -------------------------------------------
clip_d        = 3.0;    // post diameter
clip_gap      = 2.4;    // clear width between post and lip rib. The lead is a
                        // 2-wire pair about 2.5 wide, so this is a light
                        // interference -- it pushes in and stays, without being
                        // gripped hard enough to mark the insulation.
clip_h        = 3.9;    // hangs this far off the lid's ceiling. Set so the barb
                        // below finishes level with the top of a 2.5 mm lead
                        // lying against the ceiling -- see hook_h. Was 3.6;
                        // raised with hook_proj to keep the barb top at z 5.5.
clip_x        = [25.0, 50.0];

// Retaining barb on the free end of each post.
//
// The lid spends assembly upside down, cavity up, acting as a tray. Without a
// barb the lead simply lifts out of the channel the moment the lid is picked
// up, which defeats the point of dressing it in the first place.
//
// The barb projects toward the lip rib, so the lead pushes past a 1.4 mm throat
// into a 2.4 mm channel and is then trapped.
//
// 18 Sep: reach raised 0.7 -> 1.0 after a fitted lead held "for the most part"
// but sat looser than it should. THE CHANNEL WAS NOT NARROWED TO DO IT, and
// deliberately: at 2.4 against a ~2.5 lead the channel is already a light
// interference, and squeezing it further marks the insulation. Narrow the MOUTH
// the lead enters through, not the seat it rests in.
//
// THE 45 DEGREE FACE IS NOT NEGOTIABLE. The lid prints top-face-down, so the
// posts grow downward in model Z and the barb's retaining face -- the one
// pointing back at the ceiling -- is the unsupported side. Draw it horizontal
// and it is a 90 degree overhang that will not print.
//
// THREE NUMBERS MOVE TOGETHER. The ramp runs (hook_h - hook_land) of rise
// against hook_proj of reach, and that ratio IS the overhang angle -- so
// hook_h - hook_land must equal hook_proj. Raising reach then pushes the barb's
// top up, which clip_h has to pull back down so the barb still finishes level
// with the underside of the lead. Change one, change all three.
hook_proj     = 1.0;    // how far the barb reaches into the channel. Was 0.7.
hook_land     = 0.4;    // straight section at the tip, so it is not a knife edge
hook_h        = 1.4;    // land + 1.0 of 45 degree ramp. With clip_h 3.9 this
                        // puts the top of the barb at z 5.5, which is where the
                        // underside of a 2.5 mm lead sits against the ceiling.

// --- status light windows ----------------------------------------------
//
// TWO HOLES, EACH CLOSED BY A FILAMENT LIGHT PIPE. See led_windows() for why
// the original thin-window version does not work in black PETG.
//
// WHAT IS BEHIND THEM. Two separate indicators, only one under firmware control:
//   RED   -- PIN_LED 15, the firmware status light. Solid = no WiFi, 800 ms =
//            waiting for setup, 3000 ms = idle, 400 ms = running, 120 ms
//            flicker = FATAL, no LIS3DH. Sealed in an opaque box, all of that
//            is invisible, which is why these exist.
//   AMBER -- the charger's CHG indicator. Hardware only, no firmware behind it.
//
// EXPECT A GLOW, NOT A POINT. The LEDs sit at z ~10 and the lid's underside is
// at z 24 -- 14 mm of air. An SMD LED throws about a 120 degree cone, which has
// spread to ~48 mm across by the time it arrives, so a small window catches a
// fraction of it. That is fine: every state above is a BLINK PATTERN, and a
// blink reads clearly however diffuse it is. Making the windows bigger buys
// very little brightness and costs roof.
//
// POSITION, measured on the board 19 Sep 2026: both flank the USB connector,
// 1.6 mm out from its sides, 0.6 mm back from the board's end edge, 1.6 mm
// long. led_dx and led_dy below are derived from those, so correct THOSE if a
// different Feather variant ever goes in.
// THROUGH-HOLES WITH A FILAMENT LIGHT PIPE. NOT THIN WINDOWS.
//
// The first version left 0.6 mm of lid over each LED on the theory that PETG is
// translucent. PRINTED 19 Sep 2026 IN BLACK PETG: no light at all, not dim --
// none. Black PETG is loaded with carbon black, which absorbs rather than
// scatters. The "PETG is translucent" rule holds for natural, clear and light
// colours and is simply false for this filament.
//
// Thinning further is not the fix. You reach a hole before you reach light.
//
// So: a real hole, plugged with a stub of 1.75 mm CLEAR or NATURAL filament,
// trimmed flush and secured with a drop of CA. That pipes the light properly
// AND closes the opening, so section 4's ingress argument survives intact.
//
// The recess position was proven correct on that same print -- the pockets
// landed over the LEDs. Only the depth was wrong.
led_win       = true;   // false drops both windows
led_win_d     = 2.2;    // THROUGH-HOLE, sized for a 1.75 mm filament stub.
                        // Drawn 2.2 to finish near 1.9 at 240 C: deliberately
                        // loose, because the stub is glued and a hole too tight
                        // to accept it cannot be opened up on a finished lid.
led_dx        = 1.4;    // LED centre back from the board's +X edge (0.6 + 1.6/2)
led_dy        = 6.85;   // LED centre off the USB centreline
                        // (jack half-width 4.45 + gap 1.6 + 1.6/2)

// --- lid label ---------------------------------------------------------
// Two lines, DW over PROTOTYPE, centred on each other.
//
// Deliberately not the product name. These go on other people's machines while
// the design is still moving, and a unit that looks finished gets treated as
// finished -- nobody mentions the odd behaviour that is exactly what a
// prototype is deployed to find.
label_line1   = "DW";
label_line2   = "PROTOTYPE";

label_size    = 11.0;   // DW carries the weight
label_size2   = 5.5;    // PROTOTYPE is longer, so smaller to fit the width
label_gap     = 1.5;    // between the two lines
label_edge_size = 5.0;  // single line on the bottom's +Y wall. Bigger than the
                        // 4.0 the lid could have taken -- the bottom's wall is
                        // 16 mm tall with no chamfer eating into it.
label_depth   = 0.6;    // three layers at 0.2. Deeper is a lint trap.
label_font    = "";     // empty means OpenSCAD's default. Naming a font adds a
                        // dependency this part does not need -- and on Windows
                        // it prints a Fontconfig warning that is cosmetic and
                        // should not be "fixed" by hard-coding one.

explode       = 0.0;    // "both" preview: 0 shows the halves ASSEMBLED, which
                        // is what you want for checking that the lip, the snaps
                        // and the USB tongue actually meet their features.
                        // Raise it to 6 or so to see inside.

// --- blanking plug -----------------------------------------------------
// TWO NUMBERS, NOT ONE. GRIP ON WIDTH, CLEAR ON HEIGHT.
//
// Both were 1.6 and the plug would not enter on the 18 Sep print -- too tall,
// while the width was fine. One number could not be right for both axes,
// because the two axes are not made the same way.
//
// The arithmetic that 1.6 came from still holds: the aperture is internal and
// finishes ~0.52 under nominal, the plug is external and finishes ~1.18 over,
// so 1.6 of drawn undersize lands at about 0.1 of interference in the hand.
// That is a plug that pushes in and stays -- ON WIDTH.
//
// HEIGHT LOSES MORE, AND ALWAYS WILL. The aperture's top edge is a bridge. It
// is drawn flat-topped deliberately (gabling it would nearly double the height
// of a hole that faces the floor -- see conn_aperture), so the slicer spans
// 8.75 mm unsupported and the result sags DOWNWARD. That sag comes off the
// height and never off the width. Same nominal gap, one axis quietly poorer,
// and poorer by an amount that moves with cooling and speed.
//
// So stop asking height to hold a fit it cannot hold repeatably. Width has no
// bridge over it and is the dimension this process can actually keep, so width
// does the retention and height just gets out of the way.
//
// Drawn at 0.25, as it once was, the printed plug would have been about 1.7 mm
// too big to enter at all. Same mistake as the lid lip, same cause: designing
// to nominal on a process that is not.
// ONE KNOB, BECAUSE BOTH AXES MOVE TOGETHER.
//
// plug_grow is how much bigger the body is than the 19 Sep baseline. Width and
// height keep their fixed plug_sag offset, so tuning the fit is one number
// instead of two that have to be kept in step.
//
// WHY IT NEEDED A REBASELINE AT ALL. The 235 C bracket was 1.6 "will not enter"
// / 2.4 "falls out", so 2.0 should have been close. At 240 C it was clearly
// loose -- because the temperature moved BOTH halves of the fit apart at once:
// the plug is an external feature and came out smaller, while the aperture is a
// pocket and came out larger. Neither number from 235 transfers.
plug_grow     = 1.2;    // MEASURED on the gauges.scad plug ladder, 19 Sep 2026,
                        // printed at 240 C on the same plate as the case.
                        //   1.2  pops in   <- this one
                        //   0.8  loose
                        //   0.4  loose
                        //   0.0  loose (the known bottom bracket)
                        //
                        // TOP RUNG, so nothing above it was tested. There is
                        // not much room up there: at 1.4 the body is 8.55 wide
                        // against an 8.75 nominal aperture, and at 1.6 it
                        // equals it outright and cannot enter. So 1.2-1.4 is
                        // the whole remaining window and 1.2 already seats with
                        // a detent. Taking it.
plug_fit_base = 1.6;    // 19 Sep baseline, measured at 235 and kept only as the
                        // zero point for plug_grow -- not a fit value any more
plug_sag      = 0.4;    // height gets this much more relief than width, for the
                        // bridge across the top of the aperture. See below.

plug_fit_w    = plug_fit_base - plug_grow;
                        // undersize on the body's WIDTH, total. Width has no
                        // bridge over it, so it is the axis that retains.
plug_fit_h    = plug_fit_w + plug_sag;
                        // undersize on the body's HEIGHT, total.
                        //
                        // HEIGHT LOSES MORE THAN WIDTH, AND ALWAYS WILL. The
                        // aperture's top edge is a bridge, drawn flat-topped on
                        // purpose because gabling it would nearly double the
                        // height of a hole that faces the floor. The slicer
                        // spans 8.75 mm unsupported and the result sags
                        // DOWNWARD -- off the height, never off the width.
                        //
                        // So width does the retaining and height gets out of
                        // the way. That is what plug_sag encodes.
                        //
                        // HISTORY, all at 235 C and none of it transferable:
                        //   1.6  would not enter, too tall
                        //   2.4  overcorrection -- 0.8 mm of relief for a
                        //        0.1 mm error, fell straight out
                        //   2.0  bisected; fine at 235, loose at 240
plug_flange   = 1.2;    // lip beyond the aperture, stops it pushing through
plug_flange_t = 1.2;
plug_tab_w    = 4.0;
plug_tab_h    = 5.0;    // stands proud for a fingernail

// USB-C opening, sized to the plug and no more.
//
// The jack does not start at the board's underside. Board bottom sits at
// boss_h (8), the PCB is 1.5 thick, and the jack sits on TOP of it -- so the
// jack occupies 9.5 to 12.55. An opening starting at 7 gave 2.5 mm of hole
// below anything that needed it, and running it open to the rim gave another 3
// above.
//
// So the sill is at 8.5, just under the jack. The opening then runs OPEN TO THE
// RIM and the lid's wall caps it.
//
// A closed window was tried instead and is worse. With the lid fitted the two
// give an identical opening -- the lid fills 14.5 to 16 either way -- so the
// window buys nothing, and it costs a 13 mm bridge whose sag lands at the top
// centre of the hole, exactly where the plug needs its clearance. Better no
// ceiling than a drooping one.
// THE RECESSED JACK IS CORRECT. DO NOT "FIX" IT.
//
// The jack face sits flush with the wall's INNER face, so it is recessed by the
// full wall thickness -- 2.4 mm back from the outer surface. In the render this
// looks like an oversight, and the instinct is to shove the board forward. It
// is not an oversight.
//
// TESTED 17 Sep 2026, three different cables from three different products.
// All seated fully. The plug housing comes right up to the case and stops
// without bearing on it.
//
// That last detail is the point. A recess this deep, against an opening only
// ~0.3 mm wider than the plug shell per side, means the case rim limits how far
// a plug can be levered sideways before the housing fouls it. The bending
// moment goes into the wall instead of into the jack's solder pads -- which are
// the least repairable joints in the assembly. A flush jack would hand that
// load straight to the board.
//
// So the recess is doing structural work, and usb_w is part of it: open the
// hole up and the plug gains room to tilt.
//
// IF a future cable ever does foul, the analysis is already done, in order of
// cost:
//   1. Embed the +X bosses in the wall. They sit 0.54 mm off it today; embedding
//      removes them as the constraint and the PCB edge becomes the limit at
//      1.00 mm. Buys ~0.7 mm of shift. A half-buried boss is stronger, not
//      weaker.
//   2. Pocket the wall's inner face 1.4 mm over the board's 22.9 mm width. Puts
//      the jack flush with the outer surface, leaves 1.0 mm of wall on that
//      patch, and buries the bosses 1.86 mm without breaking the outer face.
//   3. Flare the OUTER opening rather than moving anything.
// Note that (1) and (2) move feather_cx, which drags lis_x with it -- check the
// accelerometer pocket still sits inside the magnet gap before committing.
usb_w         = 9.8;    // MEASURED jack 8.90 wide. 10.5 nominal printed at
usb_z0        = 8.5;    // 10.25, which is 1.35 of slop round a 8.9 port and
                        // looks it. 9.8 prints near 9.55, leaving ~0.3 a side --
                        // still clears the plug shell at ~8.34.
usb_top       = 13.5;   // where the opening should actually END. The lid drops
                        // a tongue into the notch down to this height -- without
                        // it the hole runs all the way to the rim at 16, since
                        // the lid's wall sits ON the rim and never reaches into
                        // the notch.
usb_cap_clear = 0.4;    // around the tongue, so it drops in rather than jams
usb_r         = 2.5;    // = half the 5 mm opening height, which makes the
                        // finished shape a STADIUM rather than a rounded
                        // rectangle -- the same profile as the port itself.
                        // Bottom half comes from the case, top half from the
                        // lid's tongue, so they form one continuous curve.

// Leak-sensor cable exit. On the -Y wall, which is the DOWNWARD-facing one in
// service, at the -X end.
//
// That end because it is the only stretch of -Y edge with FREE FLOOR: the
// magnet pockets start at X 21 and run to the far wall, so X 0-21 is the one
// place a zip-tie post can stand on solid material. Keeping the relief inside
// the case means no extra holes through the wall of a part that faces the
// ground.
// --- JST-XH 3-pin socket, in the wall ----------------------------------
//
// Replaces a plain cable hole. Three things this buys:
//
//   - The leak sensor becomes FIELD-ADDABLE. Section 4b's argument for the hole
//     is that it cannot be added later without drilling a bonded, magnet-loaded
//     case. A connector goes further: all six units get built identically, and
//     a sensor can be plugged in months later without opening anything.
//   - A sacrificial disconnect. A hard pull unplugs instead of loading solder.
//   - Keyed, so power, ground and signal cannot be reversed -- which matters,
//     because that signal lands on a deep-sleep wake pin.
//
// The male header is SHROUDED and the female plugs into it, so the body is
// larger than the aperture it sits behind. Pull-out is therefore taken by the
// wall itself; only the plugging force needs ribs.
//
// Seated against the inside face, the mating face ends up 2.4 mm inset from the
// outer surface -- a recess that shelters the contacts, for free.
// CHANGED TO A 4-PIN, 26 Sep 2026. Was a 3-pin XH (male 10 x 5.75 x 6.95,
// female 8.25 x 3.9, aperture 8.75 x 5.7). DW-01 is built with that and keeps
// it; DW-02 onward use these.
//
// The fourth pin is the point. Three gave V / GND / one signal, and that single
// signal was already spoken for by the leak sensor. Four gives V / GND / leak /
// MAINTENANCE -- an externally reachable pin that a loop plug can assert to
// hold a bonded unit awake, which is otherwise impossible once the case is
// glued and the BOOT button is sealed inside.
//
// Nothing about this is speculative-feature creep: the connector, the aperture
// and the blanking plug already exist on every unit. Widening from 3 to 4 pins
// is the difference between being able to add that later and having to open a
// bonded case to do it -- the same argument section 4b makes for fitting the
// connector at all.
//
// THE MALE IS TWO-TIER. Front 10.0 x 4.8, 5.95 deep; it then steps down to
// 8.7 x 3.0 for a further 6.35. The pocket captures the FRONT section only and
// lets the rear float, because that step is a shoulder for conn_stop to bear
// against -- better than trying to grip a 12.3 mm body over its whole length.
conn_l        = 10.0;   // MEASURED male, across the front section
conn_d        = 5.95;   // front section depth. Rear 6.35 floats behind it.
conn_h        = 4.8;    // front section, vertical
conn_z0       = 1.5;    // body's lower face above the floor. Was 2.5 -- the
                        // first article sat the connector higher than it needed
                        // to, and every millimetre here is a millimetre the
                        // aperture is further from the floor for no reason.
conn_fit      = 0.3;    // around the body in its pocket
conn_rib_t    = 2.4;
conn_stop     = 2.0;    // inward return at the back of each side rib

fem_l         = 8.70;   // MEASURED 4-pin female, across the housing
fem_h         = 4.05;   // MEASURED **OVER THE LOCKING RIBS**, not the body.
fem_clear     = 0.5;    // See below -- this distinction cost a print once.

// MEASURE THE FEMALE OVER ITS RIBS. THIS COST A PRINT.
//
// The old XH-3Y housing measured 3.9 tall at the body, and the first article's
// aperture was cut at 4.4 on that basis. The plug would not enter: the housing
// carries LOCKING RIBS on its top face that engage the male shroud, and they
// stand proud of the body. The slot had to go to 5.7 -- body plus 1.8.
//
// So fem_h is now recorded as the OVER-RIBS figure, and the aperture is that
// plus the same fem_clear the width uses. No hidden 1.8 to forget.
//
// Deliberately a touch loose rather than tight. The male behind it sets the
// position and takes the pull-out load; the aperture only has to PASS the
// female. A tight slot here buys nothing and fouls ribs.
fem_ap_h      = fem_h + fem_clear;
                        //
                        // RETENTION IS ON WIDTH, NOT HEIGHT. The lip that stops
                        // the cable dragging the male out through the wall is
                        // (conn_l - aperture width) / 2 = 0.40 mm per side.
                        //
                        // Vertically there is essentially none: 4.80 male
                        // against a 4.55 aperture is 0.12 mm, which is nothing.
                        //
                        // That is not new and not a regression. The comment
                        // here used to read "8.75 x 4.4 of aperture against a
                        // 10 x 5.75 male body leaves a lip all round" -- true
                        // when it was written, and STALE the moment fem_ap_h
                        // went 4.4 -> 5.7 to clear the locking ribs. That took
                        // the vertical lip to 0.025 mm and nobody noticed,
                        // because width was quietly doing the work the whole
                        // time.
                        //
                        // Width per side went 0.625 -> 0.40 with the 4-pin.
                        // Still real, and the male is epoxied on top of it. A
                        // hard pull is MEANT to unplug the female rather than
                        // load the case -- see the sacrificial-disconnect
                        // argument in ENCLOSURE.md section 4b.

// Sized to fit INSIDE the wall. The marking's half-height is the greater of the
// arrowhead (arrow_w * 0.85) and half the ground line, so 5.5 against a 16 mm
// wall. Do not enlarge these without checking that sum -- an oversized arrow
// grows past the rim and stops the lid seating.
arrow_w       = 6.0;    // across the shaft
arrow_h       = 9.0;    // length, tip to tail
arrow_d       = 0.8;    // how far it stands proud
bar_gap       = 1.2;    // between the arrow tip and the ground line
bar_t         = 1.2;
bar_w         = 11.0;   // wider than the arrowhead, so it reads as a surface
                        // the arrow points at rather than part of the arrow
arrow_z       = 6.0;    // height of the marking's centre up the wall. The
                        // marking is 11 tall, so 6.0 puts it 0.5 off the floor
                        // -- about as low as it goes. Below that it runs off
                        // the bottom of the wall.
arrow_y       = 8.0;    // centre of the marking along the wall.
                        //
                        // NOT inner_y/2. Centring it puts the arrow straight
                        // over the USB opening on the +X wall, which is centred
                        // on feather_cy. Offset to 12 it spans y 6.3-17.7,
                        // clearing the opening at 19.6-29.4 with ~2 mm to
                        // spare.

$fn           = 72;

// ---------------------------------------------------------------------------
// DERIVED LAYOUT
// ---------------------------------------------------------------------------

// Centre of the connector, hence of the aperture. Set so the body's inboard
// face lands on the wall: the pocket is the wall plus one rib.
//
// Lives here, not up with the other cable-exit parameters, because it depends
// on conn_l / conn_fit / pocket_comp -- and OpenSCAD resolves file-scope
// variables in order, so a forward reference silently evaluates to undef.
cable_x = (conn_l + 2 * conn_fit + pocket_comp) / 2;

mag_pw = magnet_w + magnet_clear + pocket_comp;
mag_pl = magnet_l + magnet_len_clear + pocket_comp;

// Case depth is DERIVED from the magnet layout, not chosen. Change
// magnets_per_side and everything below follows.
inner_y = 2 * mag_edge + 2 * magnets_per_side * mag_pw + mag_gap;
mag_x0  = clear_x;
inner_x = clear_x + mag_pl + mag_end_gap;

// Bars in abutting groups, symmetric about the centre, accelerometer in the gap.
mag_cy = concat(
    [ for (i = [0 : magnets_per_side - 1]) mag_edge + mag_pw * (i + 0.5) ],
    [ for (i = [0 : magnets_per_side - 1])
        inner_y - mag_edge - mag_pw * (i + 0.5) ]);

// USB-C jack hard against the +X wall, antenna at -X. Board centre falls out of
// that rather than being chosen.
feather_cx = inner_x - usb_overhang - feather_pcb_x / 2;
feather_cy = inner_y / 2;
// Antenna end is -X, USB end is +X, and they have different Y spacings.
boss_ant_x = feather_cx - feather_hole_dx / 2;
boss_usb_x = feather_cx + feather_hole_dx / 2;
boss_pos = [
    [boss_ant_x, feather_cy - feather_hole_dy_ant / 2],
    [boss_ant_x, feather_cy + feather_hole_dy_ant / 2],
    [boss_usb_x, feather_cy - feather_hole_dy_usb / 2],
    [boss_usb_x, feather_cy + feather_hole_dy_usb / 2]
];

lis_x = feather_cx - (lis3dh_x + lis3dh_clear) / 2;
lis_y = feather_cy - (lis3dh_y + lis3dh_clear) / 2;

// ---------------------------------------------------------------------------

// Rounded-rectangle prism. Both halves are built from this so the vertical
// corners are radiused rather than square -- the difference between a device
// and a brick, at no cost in material or print time.
//
// The FLOOR stays flat and square in section: it is the face that beds against
// the appliance panel, and anything rounded there would rock or leave a gap the
// magnets have to pull across.
module rrect(w, d, h, r) {
    hull()
        for (x = [r, w - r])
            for (y = [r, d - r])
                translate([x, y, 0]) cylinder(h = h, r = r);
}

module shell() {
    difference() {
        translate([-wall, -wall, -floor_t])
            rrect(inner_x + 2 * wall, inner_y + 2 * wall,
                  floor_t + wall_h, corner_r);
        rrect(inner_x, inner_y, wall_h + 1, inner_r);

        // REBATE AT THE RIM for the lid's lip.
        //
        // The clearance between lip and case is taken out of THIS part, not off
        // the lip. An earlier version inset the lip by lip_clear instead, which
        // left it floating: the lid's wall ended at y 0 and the lip began at
        // 0.35, with nothing bridging the gap for its whole height. It would
        // have printed as a detached ring.
        //
        // Rebating here lets the lip be a straight continuation of the lid's
        // wall -- properly attached -- while still dropping in freely.
        rim_rebate();
    }
}

// The rebate is STEPPED, and it is the one place a step is still correct.
//
// This is a POCKET IN A 2.4 mm WALL, not a free-standing 1.2 mm rib. A step in a
// pocket removes a stress riser instead of creating one -- the material left
// behind gets thicker at the transition, not thinner. That is why the lip's
// steps had to go and these stay.
//
// Cut to a single depth it thinned the +/-X end walls to lip_clear for the full
// 5 mm, while the lip only ever reaches 3 mm there. The bottom 2 mm was 1.2 mm
// of wall holding nothing -- a weak band at the rim, on the end you push a USB
// cable into.
//
// The rebate stays 5 mm deep on the +/-Y sides even though the ring is now only
// 3 mm there, because the tab extensions do reach 5 mm and have to drop
// somewhere. Extra clearance where they do not is free.
//
// Any change to lip_h_base has to come through here too. The rebate and the lip
// are one feature drawn in two files' worth of code; if they ever disagree,
// either the lid will not seat or the wall is thin for nothing.
module rim_rebate() {
    ow   = inner_x + 2 * lip_clear;
    od   = inner_y + 2 * lip_clear;

    // The rebate stays deep over a slightly LONGER span than the lip does, so
    // the two step faces do not land on the same plane and butt. lip_fit is the
    // same clearance used everywhere else on this joint.
    step = end_cut - lip_fit;

    difference() {
        translate([-lip_clear, -lip_clear, wall_h - lip_h])
            rrect(ow, od, lip_h + 1, inner_r + lip_clear);

        // Fill the lower part of the rebate back in at each end.
        for (x0 = [-lip_clear - 2, inner_x + lip_clear - step])
            translate([x0, -lip_clear - 1, wall_h - lip_h - 1])
                cube([step + 2, od + 2, lip_h - lip_h_base + 1]);
    }
}

// Magnet pockets, cut DOWN from the inner floor so mag_floor_t is left between
// the bar and the appliance. Open at the top: the lid retains them, and thinner
// floor means more holding force -- see the shear derating in ENCLOSURE.md.
module magnet_pockets() {
    for (cy = mag_cy)
        translate([mag_x0, cy - mag_pw / 2, -magnet_t])
            cube([mag_pl, mag_pw, magnet_t + 0.01]);
}

// Pocketed to the SAME depth as the magnets, leaving the same 1 mm floor.
//
// It was 1 mm -- a locating rim only. Deeper is better for the reason the whole
// design exists: less printed material between the accelerometer and the panel
// means stiffer coupling. It also frees wire room under the Feather.
//
// It does NOT lower the case. The standoff height is set by section 2's
// antenna standoff, not by the sensor -- see boss_h.
module sensor_pocket() {
    translate([lis_x, lis_y, -sensor_pocket_d])
        cube([lis3dh_x + lis3dh_clear + pocket_comp,
              lis3dh_y + lis3dh_clear + pocket_comp, sensor_pocket_d + 0.01]);
}

module feather_bosses() {
    for (p = boss_pos)
        translate([p[0], p[1], 0])
            difference() {
                cylinder(h = boss_h, d = boss_od);

                if (boss_mode == "insert") {
                    // bore for the brass, from the top face down
                    translate([0, 0, boss_h - insert_bore_h])
                        cylinder(h = insert_bore_h + 0.01, d = insert_bore);
                    // narrower relief for the screw tip
                    translate([0, 0, boss_h - insert_bore_h - insert_relief_h])
                        cylinder(h = insert_relief_h + 0.01, d = insert_relief_d);
                } else {
                    translate([0, 0, boss_h - boss_pilot_h])
                        cylinder(h = boss_pilot_h + 0.01, d = boss_pilot);
                }
            }
}

// LID RETENTION: SNAPS, NOT SCREWS.
//
// This started as screws into four external corner ears. They worked and they
// were honest about it, but they are also the ugliest thing on a box that sits
// at eye level on a dryer, and internal posts were never an option -- the floor
// is entirely spoken for by magnets.
//
// So: four snaps, two on each long wall. Nothing visible outside, no hardware,
// and the case closes with a push.
//
// Positions avoid the connector at X 7 and stay off the short walls, which
// carry the USB notch and the down arrow.
//
// These are grooves in the BOTTOM's inner wall faces; the matching bumps are on
// the lid's lip. A groove 1 mm deep in a vertical inner wall has a 1 mm ceiling
// to bridge, which is nothing.
module snap_grooves() {
    for (x = snap_x) {
        translate([x - snap_w / 2, -groove_d, wall_h - snap_drop])
            cube([snap_w, groove_d + 1, snap_h + snap_tol]);
        translate([x - snap_w / 2, inner_y - 1, wall_h - snap_drop])
            cube([snap_w, groove_d + 1, snap_h + snap_tol]);
    }
}

// A ledge to start the lid on. Without somewhere to get a fingernail, a snap
// case is opened with a screwdriver and the seam gets marked -- every time.
module pry_recess() {
    translate([-wall - 1, inner_y / 2 - pry_w / 2, wall_h - pry_h])
        cube([pry_d + 1, pry_w, pry_h + 1]);
}

// USB-C opening. Cut as a NOTCH open to the top rim rather than a window, so
// there is no horizontal ceiling to bridge and the part needs no support. The
// lid carries the matching half.
// The USB opening is a STADIUM, matching the port: semicircular ENDS, straight
// top and bottom. Not a rounded rectangle.
//
// That distinction is what an earlier version got wrong. Rounding all four
// corners put convex curves on the lid tongue's lower edge, so the opening
// FLARED outward at the top instead of closing in -- the inverse of the shape
// it was meant to copy.
//
// So the curves live entirely in this half, in the 8.5-13.5 band. Above that
// the cut is a plain slot the width of the stadium's straight section, running
// to the rim so there is nothing to bridge, and the lid's tongue fills it with
// a square-edged tab.
usb_straight_w = usb_w - 2 * usb_r;

module usb_profile_2d() {
    union() {
        hull()
            for (s = [-1, 1])
                translate([s * (usb_w / 2 - usb_r), usb_r]) circle(usb_r);
        translate([-usb_straight_w / 2, 2 * usb_r])
            square([usb_straight_w, wall_h - usb_z0 - 2 * usb_r + 2]);
    }
}

module usb_notch() {
    translate([inner_x + wall / 2, feather_cy, usb_z0])
        rotate([90, 0, 90])
            linear_extrude(wall + 2, center = true)
                usb_profile_2d();
}

// Aperture through the wall for the female housing to reach the male shroud.
//
// FLAT TOP, DELIBERATELY. An earlier version gabled it so the slicer would not
// have to bridge -- but a 45-degree gable across 8.75 mm needs 4.4 mm of rise,
// which nearly DOUBLES the height of a hole that faces the floor. Trading
// ingress for slicer convenience is the wrong way round.
//
// 8.75 mm is a short bridge and PETG spans it without help, on a face nobody
// inspects. Keep the opening the size of the connector and no larger.
module conn_aperture() {
    w = fem_l + fem_clear;
    translate([cable_x - w / 2, -wall - 1, conn_z0 + (conn_h - fem_ap_h) / 2])
        cube([w, wall + 2, fem_ap_h]);
}

// Pocket ribs. Two L-shaped side walls capture the body against the inside of
// the -Y wall: the sides locate it, the inward returns at the back stop it
// being driven inward when the cable is plugged in.
//
// Epoxy after fitting, on the BACK AND SIDES ONLY. Any that wicks into the
// contact cavities follows a pin by capillary action and scraps the connector --
// fit the female housing while it cures so nothing can get in.
// ONE rib, not two. The -X wall is the other side of the pocket.
//
// The original had a rib each side, but with the connector this close to the
// corner the left one printed half-buried in the wall -- doing nothing the wall
// was not already doing, and looking like a mistake. Butting the body against
// the wall instead gives a cleaner part, one less feature, and a flat reference
// face to seat the connector against.
module conn_pocket() {
    ow = conn_l + 2 * conn_fit + pocket_comp;
    od = conn_d + conn_fit + pocket_comp;
    oh = conn_z0 + conn_h;

    translate([ow, 0, 0])
        cube([conn_rib_t, od + conn_rib_t, oh]);          // outboard side

    // Back stops at BOTH rear corners. The outboard one alone would leave the
    // wall-side corner free to lift, and that is the corner the connector would
    // rotate about when a plug is pushed in. Two tabs capture it properly.
    //
    // Tabs rather than a full-width back wall: the header's pins exit rearward
    // and need the space between them.
    translate([ow - conn_stop, od, 0])
        cube([conn_stop + conn_rib_t, conn_rib_t, oh]);
    translate([0, od, 0])
        cube([conn_stop, conn_rib_t, oh]);
}

// NOTE: the internal zip-tie posts that used to be here are gone.
//
// They existed to stop a pull on the leak-sensor cable reaching the solder
// joints. With a connector there is no cable inside the case to tie to them --
// the cable now ends outside, at the plug.
//
// Strain relief moves outboard as a result. The connector is the designed
// sacrificial disconnect: a hard pull unplugs it, which is the failure you
// want. Secure the cable to the APPLIANCE rather than to the case, a few
// centimetres down from the plug, so a snagged cable pulls against the machine
// and not against a printed pocket.

// Down arrow, embossed on the -X wall pointing toward -Y. Moulded in because a
// label peels and a sticker is not there when someone remounts it in a year.
// On the -X wall rather than +X so it is nowhere near the USB opening.
// One on each end wall, both pointing the same way. Same X transform chain for
// both, only the X offset differs -- mirroring would flip the direction and
// leave one arrow pointing at the ceiling, which is worse than no arrow.
//
// Both ends because you do not know which way the unit will be approached once
// it is behind a machine, and an orientation marking you cannot see is doing
// nothing.
// rotate([90,0,90]) maps the profile's +Y to +Z and its +X to +Y, and extrudes
// along X. So the arrow is drawn pointing in -X on the profile and comes out
// pointing at -Y on the wall, lying flat in it.
//
// THE FIRST VERSION RAN ITS LENGTH ALONG Z. Centred at 0.55 of the wall height
// and 13 mm long, it grew straight past the rim -- so the lid could not seat and
// the protruding tip had to be cut off with a knife. It also meant the arrow was
// pointing up rather than down, which is worse than having no arrow.
//
// Sized so the whole marking fits inside the wall: half-height is the greater of
// the arrowhead and the ground line, 5.5 mm against a 16 mm wall.
module down_arrow() {
    total = arrow_h + bar_gap + bar_t;
    for (x0 = [-wall - arrow_d + 0.3, inner_x + wall - 0.3])
        translate([x0, arrow_y + total / 2, arrow_z])
            rotate([90, 0, 90])
                linear_extrude(arrow_d) {
                    polygon([[0, -arrow_w / 2], [0, arrow_w / 2],
                             [-arrow_h * 0.45, arrow_w / 2],
                             [-arrow_h * 0.45, arrow_w * 0.85],
                             [-arrow_h, 0],
                             [-arrow_h * 0.45, -arrow_w * 0.85],
                             [-arrow_h * 0.45, -arrow_w / 2]]);

                    // Ground line. An arrow on its own says "that way"; an
                    // arrow pointing AT a line says "that way is down". It also
                    // stays wordless, which matters because the same marking
                    // goes on the leak-sensor foot.
                    translate([-total, -bar_w / 2])
                        square([bar_t, bar_w]);
                }
}

// ---------------------------------------------------------------------------

// Marking on the +Y wall -- the edge that faces UP in service.
//
// On the BOTTOM half rather than the lid, deliberately. The lid already carries
// DW PROTOTYPE on its top face, so putting the second copy here means each half
// is identifiable ON ITS OWN. With six prototype units across three households
// and halves getting swapped during servicing, a bottom with no marking on it
// is an unidentifiable part.
//
// It also reads better in service: the case mounts on a vertical panel, so the
// lid's top face points sideways into the room and this edge is what you see
// looking down over the unit.
module case_edge_label() {
    // rotate([90,0,180]), not [90,0,0]. The first alone leaves the glyphs
    // facing INTO the case, so they read mirrored from outside. The extra 180
    // about Z turns them to face out, and flips the extrusion to +Y -- hence
    // the translate sitting a label_depth back from the outer face.
    translate([inner_x / 2, inner_y + wall - label_depth, wall_h / 2])
        rotate([90, 0, 180])
            linear_extrude(label_depth + 0.2)
                text(str(label_line1, "-", unit_id, " ", label_line2),
                     size = label_edge_size, halign = "center",
                     valign = "center", font = label_font);
}

module case_bottom() {
    difference() {
        union() {
            shell();
            feather_bosses();
            conn_pocket();
            down_arrow();
        }
        magnet_pockets();
        sensor_pocket();
        usb_notch();
        conn_aperture();
        snap_grooves();
        pry_recess();
        case_edge_label();
    }
}

// ---------------------------------------------------------------------------
// LID
// ---------------------------------------------------------------------------
//
// Modelled in its ASSEMBLED orientation, sitting on the bottom's rim. To print
// it, flip it 180 degrees about X in the slicer so the flat outer face is on
// the build plate. Everything then opens upward and it needs no support.
//
// The lid caps the USB opening with a TONGUE, not with its wall.
//
// The opening is cut open to the bottom's rim so it prints with no ceiling to
// bridge. But the lid's wall sits ON that rim and never reaches down into the
// notch -- so on its own it caps nothing, and the hole would run the full 8.5
// to 16. The tongue drops 2.5 mm into the notch and closes it at 13.5.
//
// 13.5 sits just under a millimetre above the jack, which tops out at 12.6. The
// finished opening is 8.5-13.5, five millimetres for a 3.1 mm jack -- snug on
// the hole without being tight on the plug, whose shell is about 2.6 thick.
//
// Result: a 5 mm opening, no bridge, nothing to sag into the plug's clearance.
//
// Consequence: the lid must seat fully for the opening to be the right height.
// If a plug fouls the top of the hole, check the lid is down before blaming the
// dimensions.
// Square-edged tab. It fills the straight slot above the stadium, so the
// opening's top edge is the flat underside of this tab -- which is what the
// port's own profile has. Any rounding here would flare the hole outward.
module usb_cap_tongue() {
    h = wall_h - usb_top;
    translate([inner_x, feather_cy - (usb_straight_w - usb_cap_clear) / 2, -h])
        cube([wall, usb_straight_w - usb_cap_clear, h + 1]);
}

// Lid, with the same vertical corner radius and a chamfer where the top face
// meets the walls. The chamfer is what actually kills the boxy look -- a sharp
// top edge reads as a box however round the corners are.
//
// It also prints for free: the lid goes on the plate top-face-down, so the
// chamfer is at the BOTTOM in print orientation and needs no support.
module lid_shell() {
    W = inner_x + 2 * wall;
    D = inner_y + 2 * wall;
    H = lid_h + wall;
    difference() {
        hull() {
            translate([-wall, -wall, 0]) rrect(W, D, H - lid_cham, corner_r);
            translate([-wall + lid_cham, -wall + lid_cham, H - 0.01])
                rrect(W - 2 * lid_cham, D - 2 * lid_cham, 0.01,
                      max(corner_r - lid_cham, 0.6));
        }
        translate([0, 0, -1]) rrect(inner_x, inner_y, lid_h + 1, inner_r);
    }
}

// Locating lip: drops into the bottom's cavity and stops the two halves sliding
// on each other. Undersized all round so it guides rather than jams -- a press
// fit here means prising the case apart with a screwdriver and marking it.
// THIN, AND SET OUT INTO THE REBATE so it has the wall above it.
//
// Two earlier versions both left it hanging. The first inset it by lip_clear,
// which detached it from the lid entirely -- a floating ring. The second made
// it flush with the wall's inner face at y = 0, which joined the two along a
// LINE: the wall occupies -2.4 to 0 and the lip 0 to +2.4, so the whole 2.4 mm
// of lip was cantilevered off the wall's inner bottom corner with no width of
// support under it. In print that is a 2.4 mm ledge appearing out of nothing.
//
// Now the lip's outer face sits at -lip_clear, inside the case's rim rebate, so
// 0.35 mm of it is directly under the wall. And it is lip_t thick rather than
// full wall thickness, so the unsupported part is only about 0.85 mm -- a
// trivial bridge rather than a ledge.
//
// Thinner also makes a better snap: a 1.2 mm strip flexes where a 2.4 mm one
// resists, and these have to deflect to seat.
lip_off = lip_clear - lip_fit;      // lip's outer face, outboard of y = 0
lip_off_inner = lip_t - lip_off;    // lip's inner face, inboard of y = 0

// FULL-HEIGHT RIB, not a hanging ring.
//
// It runs from the lid's ceiling all the way down and past the rim, so in print
// orientation -- ceiling on the plate -- it builds from the first layer upward
// alongside the wall. Nothing cantilevered, nothing bridged, no ledge appearing
// out of thin air. It costs a few grams of filament and removes the problem
// instead of managing it.
//
// Three earlier attempts all failed on this. Inset by lip_clear it was a
// detached ring. Flush at y = 0 it met the wall along a line, leaving all
// 2.4 mm of it hanging off an inner corner. Thinned to 1.2 it still had ~1 mm
// bridging into space. Taking it to full height is the one version where the
// question does not arise.
//
// It also thickens the lid's wall locally to about 3.2 mm in that region, which
// is free stiffness on the part that carries the snaps.
module lid_lip() {
    ow = inner_x + 2 * lip_off;
    od = inner_y + 2 * lip_off;
    h  = lip_h_base + lid_h;

    // One uniform ring, no steps cut into it anywhere. Nothing to crack at.
    translate([-lip_off, -lip_off, -lip_h_base])
        difference() {
            rrect(ow, od, h, max(inner_r + lip_off, 0.6));
            translate([lip_t, lip_t, -1])
                rrect(ow - 2 * lip_t, od - 2 * lip_t, h + 2,
                      max(inner_r + lip_off - lip_t, 0.4));
        }

    lip_tab_extensions();
}

// The only deep parts of the lip: two zones per side, blended in with ramps.
//
// Drawn as a hull between a narrow rectangle at full depth and a wider one at
// the ring's depth, so the added material is a shallow wedge on each flank
// rather than a shoulder. A shoulder here is what broke v2.
module lip_tab_extensions() {
    for (x = snap_x)
        for (y0 = [-lip_off, inner_y + lip_off - lip_t])
            hull() {
                translate([x - tab_zone / 2, y0, -lip_h])
                    cube([tab_zone, lip_t, 0.01]);
                translate([x - tab_zone / 2 - tab_ramp, y0, -lip_h_base])
                    cube([tab_zone + 2 * tab_ramp, lip_t, 0.01]);
            }
}

// Snap bumps on the lip, engaging the grooves in the bottom's walls.
//
// Triangular in section, apex outward. That shape does two jobs: the lower face
// is a lead-in ramp so the lid cams itself into place with a push, and BOTH
// faces are sloped so the bump needs no support whichever way up it prints.
module snap_bumps() {
    // ASYMMETRIC. The first version was a symmetric trapezoid, which meant the
    // release angle equalled the insertion angle -- it came out exactly as
    // easily as it went in, and the lid could be pulled off by hand.
    //
    // lead_rise is shallow, so it cams in under thumb pressure.
    // ret_rise is 45 degrees, which is what actually holds it on. Steeper would
    // hold better still, but a perpendicular face becomes a 1.5 mm horizontal
    // overhang when the lid prints upside down, and would sag.
    //
    // Engagement depth cannot fix this -- it is capped near 0.7 mm by the wall
    // thickness available for the groove. The angle and the width are the two
    // levers there are.
    for (x = snap_x) {
        translate([x, -lip_off, -snap_drop])
            rotate([90, 0, 90])
                linear_extrude(snap_w, center = true)
                    polygon([[0, 0], [0, snap_h],
                             [-snap_proj, snap_h - ret_rise],
                             [-snap_proj, lead_rise]]);

        translate([x, inner_y + lip_off, -snap_drop])
            rotate([90, 0, 90])
                linear_extrude(snap_w, center = true)
                    polygon([[0, 0], [0, snap_h],
                             [snap_proj, snap_h - ret_rise],
                             [snap_proj, lead_rise]]);
    }
}

// LiPo retention. A CORRAL, not a pocket.
//
// Pouch cells swell with age and charge state. A cell squeezed into a cavity
// cut to its measured 7.5 mm is both a failure and a fire risk. These ribs stop
// it sliding around in a case that shakes for 45 minutes at a time, and leave
// it free to grow in every direction.
//
// Gaps at the corners are deliberate: they let the battery lead out without
// being pinched, and they stop the corral becoming a closed box by accident if
// someone later makes the ribs taller.
module lipo_corral() {
    x0 = (inner_x - lipo_x) / 2 - lipo_clear;
    x1 = (inner_x + lipo_x) / 2 + lipo_clear;
    y0 = inner_y - lipo_edge - lipo_y - lipo_clear;
    y1 = inner_y - lipo_edge + lipo_clear;

    for (x = [x0 - rib_t, x1])
        translate([x, (y0 + y1) / 2 - rib_len / 2, lid_h - rib_h])
            cube([rib_t, rib_len, rib_h]);

    for (y = [y0 - rib_t, y1])
        translate([(x0 + x1) / 2 - rib_len / 2, y, lid_h - rib_h])
            cube([rib_len, rib_t, rib_h]);
}

// ---------------------------------------------------------------------------
// BLANKING PLUG
// ---------------------------------------------------------------------------
//
// The connector is fitted to every unit whether or not a leak sensor is, so the
// aperture is always there. This closes it in the meantime.
//
// What it is actually keeping out is LINT. A laundry room fills every opening
// with it, and lint in a connector shell is what turns a working contact into
// an intermittent one -- which matters here, because that pin is a deep-sleep
// wake input. Water is already handled by the face pointing at the floor.
//
// PETG, not a seal. A silicone cap would seal, but that means TPU or buying
// one, and neither is worth it for lint.
// grow defaults to plug_grow, but is a PARAMETER so gauges.scad can `use` this
// file and lay out a ladder of sizes without editing anything here. The plug
// stays defined in exactly one place; the gauge just asks for variants of it.
module conn_plug(grow = plug_grow) {
    fw = plug_fit_base - grow;
    fh = fw + plug_sag;

    w = fem_l + fem_clear - fw;
    h = fem_ap_h - fh;              // follows the aperture, not the housing

    // body, sits in the aperture and stops against the inner wall face
    cube([w, wall, h]);

    // Flange and tab, OUTSIDE the wall. The tab stands proud so it can be
    // pulled with a fingernail -- this lives on the underside of a case mounted
    // behind an appliance, and anything needing a tool to remove will simply
    // never be removed.
    translate([-plug_flange, wall, -plug_flange])
        cube([w + 2 * plug_flange, plug_flange_t, h + 2 * plug_flange]);
    translate([w / 2 - plug_tab_w / 2, wall, h + plug_flange])
        cube([plug_tab_w, plug_flange_t, plug_tab_h]);
}

// Relief slots either side of each bump. Without these the lip is a closed ring
// and cannot flex -- the snaps would jam on assembly and the lid would either
// not close or would split the lip forcing it.
//
// Slotted, each bump sits on a strip that hangs from the lid's underside and is
// free at its lower end: a cantilever, which is what a snap has to be.
// ROUNDED ENDS, NOT SQUARE. THIS IS WHY THE TABS BROKE.
//
// These were plain cubes until 18 Sep 2026, which put a sharp internal corner at
// z 0 -- the root of the cantilever. Three things land on that one point:
//
//   1. A cantilever's bending stress is highest at its root.
//   2. A square-ended slot concentrates stress there by roughly 2.5-3x.
//   3. The lid prints ceiling-down, so the root is loaded ACROSS layer lines,
//      which is PETG's weak direction.
//
// Tabs printed on 18 Sep snapped off. Rounding the slot end removes the third
// term entirely and costs nothing -- no change to stiffness, deflection, or
// how much the snap engages.
//
// Reducing snap_proj was considered and rejected: deflection-to-insert and
// engagement-depth are the SAME distance here (bump tip 1.9 out, rebate face
// 1.2 out, so both are 0.7). Taking stress out that way takes retention with it.
// The fillet is free; that is the whole argument for doing it first and alone.
module snap_reliefs() {
    r = relief_w / 2;
    d = lip_t + snap_proj + 2;
    for (x = snap_x)
        for (s = [-1, 1])
            for (y = [-lip_off - snap_proj - 1, inner_y + lip_off - lip_t - 1])
                hull() {
                    // Top end: centre one radius down, so the slot still stops
                    // level with the rim at z 0 exactly as the cube did.
                    translate([x + s * (snap_w / 2 + relief_gap) + r, y, -r])
                        rotate([-90, 0, 0]) cylinder(h = d, r = r);
                    translate([x + s * (snap_w / 2 + relief_gap) + r, y,
                               -lip_h - 1])
                        rotate([-90, 0, 0]) cylinder(h = d, r = r);
                }
}

// Name, DEBOSSED into the lid's top face.
//
// Debossed rather than raised, and that is a printing constraint rather than a
// style choice: the lid goes on the plate top-face-down, so raised lettering
// would be the lowest geometry on the model and everything else would stand off
// the bed. Recessed, it is simply a void in the first layer and comes out
// crisp.
//
// Keep it shallow. Three layers is plenty to read, and a deep pocket in the
// outermost surface is a lint trap on a machine that makes lint.
// Straight through the roof, both ends open.
//
// A vertical hole in a part printed ceiling-down is the easy case: no bridge,
// no overhang, and the outer face is the first layers against the plate, so the
// opening comes out clean and round rather than drooped.
//
// FITTING THE PIPES. Cut two stubs of 1.75 mm clear or natural filament a
// little over 2.4 mm, push one into each hole from the OUTSIDE, trim flush with
// side cutters and dress with a knife. A drop of thin CA wicks in and seals it.
//
// WITHOUT CLEAR FILAMENT, in order of preference:
//
//   Clear 5-minute epoxy  BEST SUBSTITUTE, and it is already on the bench for
//                         the magnets. Hard, optically clear enough, good to
//                         roughly 100 C, so it is not the weakest material in
//                         the assembly. Permanent.
//   Clear hot glue        Works -- EVA transmits light well. But it softens
//                         around 60-80 C, BELOW PETG's ~80, which makes it the
//                         softest thing in the case. Acceptable here only
//                         because the dryer this mounts to was measured as
//                         never getting warm. DO NOT carry it into a commercial
//                         unit without rechecking that. Upside: removable.
//   Thick CA alone        Avoid. Blooms white in a fill this deep and is
//                         brittle.
//
// If the glow is still too weak once assembled, the lever is a LONGER stub
// rather than a wider hole -- leave it proud on the inside so it reaches down
// toward the LED and collects more of the cone. There is 14 mm of air to play
// with and nothing in the way; the cell ends at x 67.5 and these sit at 71.85.
// Stop a couple of millimetres short of the board so the lid still closes.
module led_windows() {
    if (led_win)
        for (s = [-1, 1])
            translate([inner_x - usb_overhang - led_dx,
                       feather_cy + s * led_dy,
                       lid_h - 0.1])
                cylinder(h = wall + 0.2, d = led_win_d);
}

module lid_label() {
    translate([inner_x / 2, inner_y / 2, lid_h + wall - label_depth])
        linear_extrude(label_depth + 0.1) {
            // ID rides with the mark at full size, not tucked underneath. This
            // face points away from the appliance, so it is what you read
            // without pulling the unit off the machine -- which is the whole
            // point of having an ID.
            translate([0, label_gap / 2 + label_size / 2])
                text(str(label_line1, "-", unit_id), size = label_size,
                     halign = "center", valign = "center", font = label_font);
            translate([0, -label_gap / 2 - label_size2 / 2])
                text(label_line2, size = label_size2, halign = "center",
                     valign = "center", font = label_font);
        }
}

// Cable retention: ONE post per station, with the lip rib as the other jaw.
//
// A pair of posts needs 8.4 mm and the channel is 6.8, so the rib does the work
// of the inboard one. The lead pushes into the gap between them and stays.
//
// Two stations is enough. The lead is captive at both ends anyway -- the cell
// at one, the JST at the other -- so these only have to stop the middle
// wandering, not carry anything.
//
// They hang off the ceiling, so in print orientation they stand up from the
// first layer. The post itself has no overhang; the barb at its free end has a
// 45 degree one, which is why it is drawn as a ramp and not as a shelf.
module cable_clips() {
    for (x = clip_x) {
        y  = lip_off_inner + clip_gap + clip_d / 2;
        z0 = lid_h - clip_h;            // free end of the post

        translate([x, y, z0]) cylinder(h = clip_h, d = clip_d);

        // Barb. Full projection at the tip, tapering back to the post axis by
        // z0 + hook_h -- so every layer on the way down adds hook_proj/hook_h
        // of horizontal reach, and that ratio is the overhang angle.
        hull() {
            translate([x, y - hook_proj, z0])
                cylinder(h = hook_land, d = clip_d);
            translate([x, y, z0 + hook_h])
                cylinder(h = 0.01, d = clip_d);
        }
    }
}

// Superseded note, kept because the reasoning still applies if the corral or
// the lip ever move:
//
// THE BATTERY LEAD RUNS IN A CHANNEL, NOT IN CLIPS.
//
// Printed clips were tried and removed. There is no room: the lip occupies
// y 0.35-2.75 and the corral rib starts at 5.52, leaving 2.77 mm of free
// ceiling. The lead is about 2.5 mm wide, so it fits -- but a pair of 3 mm
// posts either side of it does not, and what rendered was one post merged into
// the lip.
//
// It does not need them. That gap IS the channel: lip on one side, corral rib
// on the other, ceiling above, and the case bottom closing it below. A lead
// lying in it cannot go anywhere once the case is shut.
//
// lipo_edge is set to widen that channel rather than to centre the cell.
//
// Dress the lead along it at the +X end, away from the antenna at -X. Half a
// wavelength at 2.4 GHz is about 62 mm, so a loose 98 mm conductor is an
// efficient parasitic element -- section 2's "nothing conductive near the
// antenna" covers the cable as much as the cell.

// lip_end_steps() lived here and has been deleted.
//
// It cut the +/-X ends of the lip down from 5.0 to 3.0 with a square-sided box,
// which solved the USB collision and created a worse problem: four abrupt height
// changes in a 1.2 mm wall, one at each corner. The lid printed 18 Sep 2026
// broke at exactly those transitions.
//
// The replacement inverts it -- the ring is 3.0 everywhere and lip_tab_extensions()
// adds RAMPED depth only at the two tabs. Same catch, no steps, and the USB
// clearance now holds by construction rather than by a cut.

module case_lid() {
    difference() {
        union() {
            lid_shell();
            lid_lip();
            snap_bumps();
            usb_cap_tongue();
        }
        snap_reliefs();
        lid_label();
        led_windows();
    }
    lipo_corral();
    cable_clips();
}

// ---------------------------------------------------------------------------

if (part == "bottom")    case_bottom();
else if (part == "lid")  case_lid();
else if (part == "plug") conn_plug();
else {
    case_bottom();
    translate([0, 0, wall_h + explode]) case_lid();
}

// ---------------------------------------------------------------------------
// WHY THE CABLE EXIT IS IN THIS HALF AND NOT THE LID
// ---------------------------------------------------------------------------
//
// It was briefly moved to the lid, on the grounds that there is no free floor
// on the -Y edge to stand a relief post on -- the first magnet pocket starts
// 3.1 mm from that wall and runs the length of the case.
//
// That reasoning stopped applying the moment the relief became slots through
// the wall instead of posts on the floor. Slots need no floor at all.
//
// And the stronger argument runs the other way: the cable terminates at the
// Feather, and the Feather is mounted in THIS half. An exit in the lid would
// make the cable cross the joint between the two parts, which is precisely what
// strain relief exists to prevent.

// ---------------------------------------------------------------------------
// WHY inner_y IS DERIVED AND NOT 65
// ---------------------------------------------------------------------------
//
// ENCLOSURE.md specifies 82 x 65 internal, taken from the LeMotech box chosen
// for Phase 0. Laying this out against that, the Feather's mounting bosses land
// at Y 23.6 and 41.4, and with a 6 mm boss OD they occupy 20.6-26.6 and
// 38.4-44.4. Four magnet pockets leave a gap of only 23.7-41.1 between the
// pairs -- so roughly 3 mm of each boss overhangs a pocket, standing on nothing.
//
// The options were: overlap the pockets and accept bosses with no base; drop a
// magnet and lose shear capacity; or make the case deeper.
//
// Deeper wins, and on a printed part it is free. The 65 mm figure was never a
// design requirement -- it was the internal dimension of a box someone else
// moulded. So the depth is now computed from the magnet layout instead of
// copied from a catalogue:
//
//     magnets_per_side = 2  ->  inner_y ~70   (four bars, full margin)
//     magnets_per_side = 1  ->  inner_y ~50   (two bars, smaller case)
//
// Either way both bosses sit entirely inside the central gap on solid floor,
// and every bar keeps its full width.
//
// ---------------------------------------------------------------------------
// VERIFY ON THE FIRST PRINT
// ---------------------------------------------------------------------------
//
//  1. boss_pilot 2.6 -- derived, never printed. Drive an M2.5 into one boss
//     before trusting all four. Splits along a layer line = too tight, go 2.7.
//     Spins without cutting = too loose, go 2.5.
//  2. Magnet bars seat in their pockets and sit flush with the inner floor.
//  3. The USB jack lines up with the notch, and the corner ears clear whatever
//     the case mounts against.
//  4. The antenna end of the Feather sits over the clear X 0-21 zone, not over
//     a magnet bar.
//  5. The XH male header drops into its pocket, seats against the wall, and the
//     female housing reaches it through the aperture and latches.
//  6. THE SNAPS. Print the lid and try it before printing five more cases.
//     Should close with firm thumb pressure and a click, and open with a
//     fingernail in the pry recess. Too loose -- raise snap_proj. Too tight or
//     it splits a relief strip -- lower it. This is the one feature on the case
//     that has to be tuned to the printer rather than calculated.
//
// ROUTE THE LEAK-SENSOR WIRES ALONG THE -Y WALL, not diagonally across the
// case. The exit is at the -X end, which is also the antenna keepout, and the
// wires have to travel from there to the Feather starting at X 22. Hugging the
// wall keeps them out of the module's near field; cutting the corner runs them
// straight past the antenna. Section 2.
//
// The magnet pockets are open to the inside by design -- the lid retains the
// bars. Do not close them over: the 1 mm floor under the magnet is what buys
// back the holding force the shear analysis derated, and it only works because
// the bar sits as close to the panel as possible.
