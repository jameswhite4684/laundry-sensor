// logo.h - Per-machine marks, and the favicon.
//
// TWO MARKS, NOT ONE BRAND MARK
// -----------------------------
// A washer is a cyan droplet; a dryer is a terracotta drum ring. That is worth
// more than a single logo would be: a customer with both sensors sees at a glance
// which one a page belongs to, and with two browser tabs open the FAVICONS differ
// too. In a laundromat with thirty units that distinction stops being decoration.
//
// The shape carries the meaning as well as the colour, so it still reads for
// anyone who cannot separate cyan from red -- water versus drum, not colour alone.
//
// WHY SVG AND NOT PNG
// -------------------
// Flash is not the constraint: 1.875 MB per app slot against a firmware well under
// 1.4 MB. Three other things decide it.
//
// 1. THE snprintf BUFFER. netserver.h renders its page into a 4 KB heap buffer,
//    already ~3.6 KB full. A base64 PNG runs 1-4 KB and overflows it, and snprintf
//    TRUNCATES SILENTLY -- the page arrives cut off mid-script with a dead Install
//    button and no error anywhere. Marks are served from their own endpoint there.
//    tools/check_page_sizes.py enforces the budget.
//
// 2. DARK MODE FROM ONE DEFINITION. Both pages follow prefers-color-scheme. The
//    supplied artwork is a mid-tone mark on a pale tile, which would disappear on
//    a dark page. Each mark below carries its own <style> with a media query, so
//    one definition lightens itself in dark mode. A raster would need two files
//    per machine type -- four assets to keep in sync.
//
// 3. THE TWO-TONE ARC. The outer arc is a lighter tint in both supplied files.
//    Expressed as opacity on the same colour rather than a second hex value, so
//    the tint follows automatically wherever the base colour goes.
//
// GEOMETRY NOTES
// --------------
// Both marks are 24x24. The signal arcs are concentric about (17,16.4) with radii
// 2.6 and 4.6, which is not arbitrary: at r4.6 the arc start sits 5.67 units from
// the drum ring's centre against the ring's 5.3-unit outer edge, so there is real
// clearance rather than an overlap that only looks intentional at 96 px and reads
// as a smudge at 16 px. The dryer's dot deliberately DOES overlap the ring, as in
// the artwork.

#pragma once

#define LOGO_INLINE_BUDGET 700

// ---------------------------------------------------------------------------
// Shared page chrome, so every surface the customer sees agrees.
//
// Declared here rather than duplicated into each handler because the failure
// mode of duplication is silent: one page gets a palette tweak, the other does
// not, and nobody notices until two screens sit side by side in a screenshot.
//
// STILL DUPLICATED, AND IT SHOULD NOT BE. portal_page.h carries its own copy of
// this lockup's CSS, its own markup and a second palette. Updating the brand means
// editing both, which is exactly the silent-drift failure the paragraph above
// warns about. Folding the portal onto these macros is outstanding work.
//
// THE LOCKUP
// ----------
// The wordmark overflows the tile and the mark's letter IS the "d" of "drumwise",
// so nothing is drawn twice. "drum" sits on the tile, "wise" continues outside it.
//
// The tile is a BACKGROUND ON A SPAN, not a sized box. The business card can fix
// its width in millimetres because it knows the type is Archivo; a page cannot,
// because a failed font load changes the metrics and would leave the colour
// boundary in the wrong place. An inline background hugs whatever renders.
//
// Every padding is the card's own em ratio rather than a chosen pixel value, so
// the two are the same drawing at different sizes. The tile's .635em top padding
// is load-bearing: it is the space the arcs occupy, and with a small value they
// land on top of the letters.
//
// --tl / --dr swap in dark mode. Cyan on white is 1.88:1 and ink on navy is
// 1.70:1, so the tile goes cyan and "drum" goes navy while "wise" follows --fg.
// Inverting only the text leaves a navy tile at 1.51:1 on the dark page.
//
// THE FONT IS REAL NOW
// --------------------
// The "d" used to be HTML text in a CSS square, on the reasoning that a webfont
// could never load on an access point with no internet. True, but the conclusion
// was wrong: the device can CARRY the font. Archivo subset to the eight letters of
// "drumwise" is 1,588 bytes in flash, served from /f.woff -- see font_subset.h.
// The fallback chain still ends at system-ui, so a failed fetch degrades rather
// than breaks.
// ---------------------------------------------------------------------------

// Footer, on every page.
//
// The year is the firmware's release year, not the current year, which is both
// correct practice for a copyright notice and the only option available: there is
// no real-time clock, and at first boot before SNTP the device does not know what
// year it is. A footer that read "(c) 1970" would be worse than none.
//
// THE ENTITY SUFFIX IS A SEQUENCING CONSTRAINT, NOT A STYLE CHOICE
// ----------------------------------------------------------------
// Claiming "LLC" before the entity is filed misrepresents limited liability, and
// several states treat that as a specific violation rather than a technicality.
// It is harmless on a bench unit; it must not reach a stranger before the filing
// does.
//
// That is the same trigger BRAND.md sets for the entity and the trademark -- before
// a unit goes on someone else's machine -- so the three move together. Kept as its
// own define so reverting is one line if the plan changes.
#define BRAND_ENTITY "drumwise LLC"
#define BRAND_YEAR "2026"
#define BRAND_FOOTER \
  "<p class=ft>&copy; " BRAND_YEAR " " BRAND_ENTITY \
  " &middot; drumwiselaundry.com</p>"
#define BRAND_FOOTER_CSS \
  ".ft{color:var(--m);font-size:11px;text-align:center;margin:20px 0 0}"

#define BRAND_CSS \
  ":root{--bg:#eef3f7;--fg:#1a1d21;--m:#5c6570;--l:#d6e0ea;--c:#fff;" \
  "--a:#00d2d3;--n:#284561;--tl:#284561;--dr:#00d2d3}" \
  "@media(prefers-color-scheme:dark){:root{--bg:#16283a;--fg:#f5f7fa;" \
  "--m:#9aa7b4;--l:#2c4257;--c:#1e3549;--n:#8fe9ea;--tl:#00d2d3;--dr:#284561}}" \
  "*{box-sizing:border-box}" \
  "body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.55 " \
  "system-ui,-apple-system,sans-serif;padding:18px 14px 40px}" \
  ".w{max-width:34rem;margin:0 auto}" \
  "@font-face{font-family:dw;src:url(/f.woff) format('woff');font-weight:600;font-style:normal;font-display:swap}.brand{margin:0 0 16px}.lock{display:inline-block;position:relative;padding:.66em 0 .22em;font:600 30px/1.05 dw,system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;letter-spacing:-.02em;color:var(--fg)}.lock i{font-style:normal;background:var(--tl);color:var(--dr);border-radius:.4em;padding:.635em 0 .196em .243em}.lock svg{position:absolute;left:.630em;top:.385em;width:.628em;height:.370em;color:var(--dr)}.sub{color:var(--m);font-size:13px;margin:6px 0 0}" \
  BRAND_FOOTER_CSS

// The lockup markup. %s is the sub-line.
#define BRAND_HEADER \
  "<div class=brand><span class=lock><i>drum<svg viewBox=\"0 0 34 20\" fill=none stroke=currentColor stroke-width=2.4 stroke-linecap=round aria-hidden=true><circle cx=17 cy=17 r=3.1 fill=currentColor stroke=none/><path d=\"M7 17A10 10 0 0 1 27 17\" opacity=.6/><path d=\"M1 17A16 16 0 0 1 33 17\" opacity=.35/></svg></i>wise</span><p class=sub>%s</p></div>"

// Machine-indicator colours, from the BRAND.md palette. Each has to hold up on
// both page grounds -- #eef3f7 light and #16283a dark -- which is why every value
// is a mid-tone rather than an end of the ramp.
//
// The washer uses the brand's own cyan-700/cyan-200 rather than a colour of its
// own. Terracotta is the one deliberate off-palette value: nothing in the brand
// ramp reads as "heat", and the washer/dryer pair has to be distinguishable at a
// glance, which is the whole reason there are two marks.
#define LOGO_WASH_LIGHT "#0b7a87"
#define LOGO_WASH_DARK  "#8fe9ea"
#define LOGO_DRY_LIGHT  "#b03a2c"
#define LOGO_DRY_DARK   "#e08a7a"
#define LOGO_WASH_TILE  "#eef3f7"
#define LOGO_DRY_TILE   "#fdecea"

#define LOGO_ARCS \
  "<path d=\"M17 13.8A2.6 2.6 0 0 1 19.6 16.4\"/>" \
  "<path d=\"M17 11.8A4.6 4.6 0 0 1 21.6 16.4\" opacity=\".55\"/>"

// Washer: a droplet. Circle at (11,14) r4.95 with a spike to (11,3); the arc
// endpoints sit at -45 and -135 degrees so the spike meets the circle tangentially
// instead of cutting across it.
#define LOGO_WASHER_SVG \
  "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" " \
  "stroke=\"currentColor\" stroke-width=\"1.9\" stroke-linecap=\"round\">" \
  "<style>svg{color:" LOGO_WASH_LIGHT "}" \
  "@media(prefers-color-scheme:dark){svg{color:" LOGO_WASH_DARK "}}</style>" \
  "<path d=\"M11 3 14.5 10.5A4.95 4.95 0 1 1 7.5 10.5Z\" fill=\"currentColor\" " \
  "stroke=\"none\"/>" LOGO_ARCS "</svg>"

// Dryer: an open drum ring with a filled dot where the sensor sits.
#define LOGO_DRYER_SVG \
  "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" " \
  "stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\">" \
  "<style>svg{color:" LOGO_DRY_LIGHT "}" \
  "@media(prefers-color-scheme:dark){svg{color:" LOGO_DRY_DARK "}}</style>" \
  "<circle cx=\"11.4\" cy=\"11.4\" r=\"4.3\"/>" \
  "<circle cx=\"16\" cy=\"16\" r=\"1.7\" fill=\"currentColor\" stroke=\"none\"/>" \
  LOGO_ARCS "</svg>"

// Tiled version for the favicon. Same media-query trick, plus the tile, so one
// request gives a browser tab the right icon in either mode.
#define LOGO_FAVICON(fg, dfg, tile) \
  "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 64 64\">" \
  "<style>.t{fill:" tile "}.m{fill:" fg ";stroke:" fg "}" \
  "@media(prefers-color-scheme:dark){.t{fill:#1c1c1a}.m{fill:" dfg \
  ";stroke:" dfg "}}</style>" \
  "<rect class=\"t\" width=\"64\" height=\"64\" rx=\"14\"/>" \
  "<g transform=\"translate(8 8) scale(2)\" fill=\"none\" stroke-linecap=\"round\">"

#define LOGO_FAVICON_WASHER \
  LOGO_FAVICON(LOGO_WASH_LIGHT, LOGO_WASH_DARK, LOGO_WASH_TILE) \
  "<path class=\"m\" d=\"M11 3 14.5 10.5A4.95 4.95 0 1 1 7.5 10.5Z\" " \
  "stroke=\"none\"/>" \
  "<path class=\"m\" fill=\"none\" stroke-width=\"1.9\" " \
  "d=\"M17 13.8A2.6 2.6 0 0 1 19.6 16.4\"/>" \
  "<path class=\"m\" fill=\"none\" stroke-width=\"1.9\" opacity=\".55\" " \
  "d=\"M17 11.8A4.6 4.6 0 0 1 21.6 16.4\"/></g></svg>"

#define LOGO_FAVICON_DRYER \
  LOGO_FAVICON(LOGO_DRY_LIGHT, LOGO_DRY_DARK, LOGO_DRY_TILE) \
  "<circle class=\"m\" cx=\"11.4\" cy=\"11.4\" r=\"4.3\" fill=\"none\" " \
  "stroke-width=\"2\"/>" \
  "<circle class=\"m\" cx=\"16\" cy=\"16\" r=\"1.7\" stroke=\"none\"/>" \
  "<path class=\"m\" fill=\"none\" stroke-width=\"2\" " \
  "d=\"M17 13.8A2.6 2.6 0 0 1 19.6 16.4\"/>" \
  "<path class=\"m\" fill=\"none\" stroke-width=\"2\" opacity=\".55\" " \
  "d=\"M17 11.8A4.6 4.6 0 0 1 21.6 16.4\"/></g></svg>"
