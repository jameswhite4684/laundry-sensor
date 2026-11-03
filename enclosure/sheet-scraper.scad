// drumwise -- PEI SHEET SCRAPER
//
// A plastic scraper for the textured PEI plate. The reason it is printed rather
// than bought is the reason it must never be metal: PEI is a coating, and a
// steel blade gouges it. Those gouges then hold onto every subsequent print,
// which is exactly the failure the old glued-on surface had.
//
// Print in PETG. PLA is the wrong material here twice over -- it is brittle at
// the tip and it softens if used on a warm plate, which is when you most want
// to be scraping.
//
// PRINT FLAT, underside down, as modelled. No supports: the bevel is a slope
// and the finger scallops are cut from the sides.
//
// Suggested settings, heavier than the case because this part gets levered:
//   0.2 layer, 6 walls, 5 top/bottom, 50% gyroid, 235 / 75, no support, skirt.

// ---------------------------------------------------------------------------

total_l     = 115.0;
blade_w     = 46.0;     // wide enough to get under a case bottom in one go
handle_w    = 27.0;
plan_r      = 6.0;      // plan-form corner radius

body_t      = 9.0;      // handle thickness
tip_t       = 0.5;      // Was 0.8. Parts come off the PEI by flexing now, so
                        // the tool's real job is single-layer residue -- skirts
                        // and prime lines, which never release by flexing
                        // because a 0.2 mm film just bends with the plate
                        // instead of straining against it.
                        //
                        // 0.5 is between two and three layers: thin enough to
                        // get under a single extrusion, thick enough not to
                        // chip. Below about 0.4 the tip crumbles on first use.
blade_l     = 26.0;     // bevel run. Long and shallow, so the tip flexes into
                        // the plate rather than digging at it.

grip_r      = 16.0;     // finger scallops down each side of the handle
grip_y      = 74.0;
grip_n      = 3;
grip_pitch  = 13.0;

thumb_w     = 20.0;     // raised pad so you can push without the tool rolling
thumb_l     = 26.0;
thumb_h     = 2.6;
thumb_y     = 46.0;

hang_d      = 7.0;
hang_y      = 105.0;

$fn         = 64;

bevel_a = atan2(body_t - tip_t, blade_l);

// ---------------------------------------------------------------------------

module plan_2d() {
    hull() {
        for (s = [-1, 1]) {
            translate([s * (blade_w / 2 - plan_r), plan_r]) circle(plan_r);
            translate([s * (handle_w / 2 - plan_r), total_l - plan_r])
                circle(plan_r);
        }
    }
}

// Scallops for the fingers. Cut from the sides rather than dished into the top,
// so the underside stays dead flat -- the tool has to lie on the plate.
module grips() {
    for (i = [0 : grip_n - 1])
        for (s = [-1, 1])
            translate([s * (handle_w / 2 + grip_r - 2.2),
                       grip_y + i * grip_pitch, -1])
                cylinder(h = body_t + 2, r = grip_r);
}

module thumb_pad() {
    hull()
        for (s = [-1, 1])
            for (y = [thumb_y, thumb_y + thumb_l])
                translate([s * (thumb_w / 2 - 3), y, body_t])
                    cylinder(h = thumb_h, r = 3, $fn = 32);
}

module scraper() {
    difference() {
        union() {
            linear_extrude(body_t) plan_2d();
            thumb_pad();
        }

        // Bevel. A single tilted half-space: the cut plane passes through the
        // tip at tip_t and rises at bevel_a, so it thins the blade and leaves
        // the handle untouched once it climbs past body_t.
        //
        // Bevel on the TOP only. The underside must stay flat -- a scraper with
        // a bevel on both faces rides up over what it is trying to remove.
        translate([0, 0, tip_t])
            rotate([bevel_a, 0, 0])
                translate([-200, -200, 0])
                    cube([400, 400, 100]);

        grips();

        translate([0, hang_y, -1]) cylinder(h = body_t + 2, d = hang_d);
    }
}

scraper();

// ---------------------------------------------------------------------------
// USING IT
// ---------------------------------------------------------------------------
//
// Cold, and flex the sheet first. Most PETG lets go on its own once the plate
// is at room temperature and has been flexed the other way -- the scraper is
// for what survives that, not for prising hot parts off.
//
// Keep it flat. The underside rides the plate; lifting the handle turns the tip
// into a chisel and points it at the coating.
//
// The tip is consumable. It will round over, and when it stops starting under a
// part, print another -- that is cheaper than a scratched sheet, which is the
// whole argument for a plastic scraper.
//
// If a part will not come off with this, it is the wrong tool for the situation:
// ten minutes in the freezer makes PETG brittle enough to pop off on its own.
