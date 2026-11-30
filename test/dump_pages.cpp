// dump_pages.cpp - Emit the device's web pages as real HTML, for browser preview.
//
// WHY THIS EXISTS
// ---------------
// The brand chrome is hard to judge from source. It is a C string built from
// macros, assembled by snprintf inside ESP-IDF handlers, and only ever seen on a
// phone connected to a sensor's access point. Reviewing a logo change that way
// means flashing hardware first, which is a slow loop and a bad place to discover
// that the wordmark is illegible in dark mode.
//
// So: the same macros the firmware compiles, expanded by the same compiler,
// written out as .html. What the browser shows is what the device serves.
//
// WHAT IS EXACT AND WHAT IS NOT
// -----------------------------
// EXACT: the portal page (a whole R"HTML(...)" literal), and BRAND_CSS,
//        BRAND_HEADER and BRAND_FOOTER on every page. Those are the brand chrome
//        and they come straight from the headers.
// NOT EXACT: the BODY copy of the two netserver pages. Those live inside handler
//        functions that need httpd_* and cannot link on a PC, so the bodies here
//        are representative. They exist to give the chrome something to sit on.
//        Do not use this to check body wording or buffer sizes -- that is
//        tools/check_page_sizes.py's job.
//
// Build:  g++ -std=c++17 -I ../src dump_pages.cpp -o dump_pages
// Run:    tools/preview_pages.sh   (writes preview/*.html)

#include <cstdio>
#include <cstring>

#define PROGMEM
#include "web/logo.h"
#include "web/portal_page.h"

// Marker lines let the shell script split one stream into several files without
// needing temp files per page or a second pass over the source.
static void emit(const char* name, const char* html) {
  printf("\n<<<PAGE:%s>>>\n%s", name, html);
}

int main() {
  // ---- 1. First connect: the setup portal, served from the device's own AP.
  emit("1-first-connect", PORTAL_HTML);

  // ---- 2. Sign in: the 401 challenge page.
  {
    static char buf[8192];
    char sub[64];
    snprintf(sub, sizeof(sub), "Device %s &middot; sign in", "a4c1");
    snprintf(buf, sizeof(buf),
             "<!DOCTYPE html><html lang=en><head><meta charset=utf-8>"
             "<meta name=viewport content=\"width=device-width,initial-scale=1\">"
             "<title>drumwise &middot; sign in</title><style>" BRAND_CSS
             "fieldset{border:1px solid var(--l);border-radius:12px;"
             "background:var(--c);margin:0 0 14px;padding:12px 15px 15px}"
             "legend{font-size:12px;color:var(--m);padding:0 6px}"
             "p{margin:0 0 9px}.h{font-size:13px;color:var(--m);margin:6px 0 0}"
             "a.btn{display:block;width:100%%;text-align:center;"
             "text-decoration:none;font-size:15px;padding:12px;border-radius:8px;"
             "background:#284561;color:#fff;font-weight:500;margin:10px 0 0}"
             "code{font-size:13px;background:var(--bg);padding:2px 5px;"
             "border-radius:4px}</style>"
             "<div class=w>" BRAND_HEADER
             "<fieldset><legend>Sign in required</legend>"
             "<p>Your browser asked for a username and password. Enter them to "
             "reach this sensor.</p>"
             "<p>Username is <code>admin</code>. The password is printed on the "
             "device label &mdash; the same one you used to join its setup "
             "network.</p>"
             "<a class=btn href=\"/\">Try again</a>"
             "<p class=h>Nothing was sent. Your password is never transmitted, "
             "even when you do sign in.</p></fieldset>" BRAND_FOOTER "</div>",
             sub);
    emit("2-sign-in", buf);
  }

  // ---- 3. After login: the status page.
  {
    static char buf[8192];
    char sub[112];
    snprintf(sub, sizeof(sub), "%s &middot; device %s &middot; firmware %s",
             "Kitchen washer", "a4c1", "1.4.2");
    snprintf(buf, sizeof(buf),
             "<!DOCTYPE html><html lang=en><head><meta charset=utf-8>"
             "<meta name=viewport content=\"width=device-width,initial-scale=1\">"
             "<title>drumwise</title><style>" BRAND_CSS
             "fieldset{border:1px solid var(--l);border-radius:12px;"
             "background:var(--c);margin:0 0 14px;padding:12px 15px 15px}"
             "legend{font-size:12px;color:var(--m);padding:0 6px}"
             ".k{display:flex;justify-content:space-between;gap:12px;"
             "padding:7px 0;border-bottom:1px solid var(--l)}"
             ".k:last-child{border-bottom:0}"
             ".k span{color:var(--m);display:flex;align-items:center;gap:7px}"
             ".pill{display:inline-block;font-size:12px;padding:2px 9px;"
             "border-radius:99px;background:var(--bg);color:var(--m)}"
             "a.btn{display:block;width:100%%;text-align:center;"
             "text-decoration:none;font-size:15px;padding:12px;border-radius:8px;"
             "background:#284561;color:#fff;font-weight:500;margin:10px 0 0}"
             "</style><div class=w>" BRAND_HEADER
             "<fieldset><legend>Status</legend>"
             "<div class=k><b>State</b><span><span class=pill>Idle</span></span></div>"
             "<div class=k><b>Last cycle</b><span>ended 41 minutes ago</span></div>"
             "<div class=k><b>Battery</b><span>84%%</span></div>"
             "<div class=k><b>Signal</b><span>-58 dBm</span></div>"
             "<div class=k><b>Cycles logged</b><span>137</span></div></fieldset>"
             "<fieldset><legend>Maintenance</legend>"
             "<a class=btn href=\"/api/log.csv\">Download cycle log</a>"
             "<a class=btn href=\"/api/update\">Install firmware</a></fieldset>"
             BRAND_FOOTER "</div>",
             sub);
    emit("3-after-login", buf);
  }
  return 0;
}
