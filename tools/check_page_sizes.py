#!/usr/bin/env python3
"""Guard the fixed-size buffers the web pages are rendered into.

WHY THIS EXISTS
---------------
netserver.h builds its page with snprintf into a heap buffer of a fixed size.
snprintf TRUNCATES SILENTLY. There is no error, no crash, no log line -- the
page is simply served cut short, and if the cut lands inside the <script> block
the result is a page that looks fine and has a dead Install button.

That already happened once: adding the firmware upload form pushed the render
from 2600 to 3480 bytes against a 2600-byte buffer. It was caught by measuring,
not by reading the code, and it would not have been caught by any test that did
not actually render the page.

So anything that grows these pages -- a logo, a new field, a longer help string --
gets measured here first.

Run:  python3 tools/check_page_sizes.py
"""
import html.parser
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "src"
FAILED = []


def joined_literals(text):
    """Concatenate adjacent C string literals the way the compiler does."""
    lits = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    return "".join(lits).replace('\\"', '"').replace("\\n", "\n").replace(
        "\\t", "\t").replace("\\\\", "\\")


class Strict(html.parser.HTMLParser):
    def error(self, message):
        raise AssertionError(message)


def check(name, rendered, budget, must_contain=()):
    used = len(rendered)
    pct = used * 100 // budget
    ok = used < budget
    print(f"  {name:<26} {used:>5} / {budget:<5} bytes  {pct:>3}%  "
          f"{'ok' if ok else 'OVERFLOW'}")
    if not ok:
        FAILED.append(f"{name} overflows its buffer ({used} >= {budget})")

    # A truncated page usually shows up as an unclosed tag before it shows up as
    # anything else, so parse as well as measure.
    try:
        Strict().feed(rendered)
    except Exception as e:
        FAILED.append(f"{name} does not parse: {e}")

    if rendered.count("</style>") != 1:
        FAILED.append(
            f"{name} has {rendered.count('</style>')} </style> tags, expected 1")

    for needle in must_contain:
        if needle not in rendered:
            FAILED.append(f"{name} is missing {needle!r}")


def logo_macros():
    """Expand the logo macros with the REAL preprocessor, via test/dump_logos.cpp.

    An earlier version of this function matched string literals with a regex and
    got the wrong answer: LOGO_ARCS appears inside LOGO_WASHER_SVG as a bare macro
    token, not in quotes, so the regex dropped it and the script measured a droplet
    with no signal arcs -- then passed. A size checker that measures something
    other than what ships is worse than no checker, so g++ does the expansion.
    """
    import subprocess
    import tempfile

    root = SRC.parent
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "dump_logos"
        r = subprocess.run(
            ["g++", "-std=c++17", "-I", str(SRC),
             str(root / "test" / "dump_logos.cpp"), "-o", str(exe)],
            capture_output=True, text=True)
        if r.returncode != 0:
            raise AssertionError("dump_logos.cpp will not compile:\n" + r.stderr)
        out = subprocess.run([str(exe)], capture_output=True, text=True).stdout

    macros = {}
    for line in out.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            macros[k] = v
    return macros


def expand_brand_macros(fmt, macros):
    """BRAND_CSS and BRAND_HEADER appear as bare tokens, so the literal-matching
    regex drops them. Splice the preprocessor-expanded values back in at the
    points they occupy. Same class of bug that made this script measure a droplet
    with no arcs, so it is done from real expansion rather than by eye."""
    css, hdr = macros["BRAND_CSS"], macros["BRAND_HEADER"]
    if "<style>" in fmt and css not in fmt:
        head, tail = fmt.split("<style>", 1)
        fmt = head + "<style>" + css + tail
    if "<div class=w>" in fmt and hdr not in fmt:
        fmt = fmt.replace("<div class=w>", "<div class=w>" + hdr, 1)
    return fmt


def netserver_page(fn_name, stop, args, macros):
    text = (SRC / "netserver.h").read_text()
    block = text.split(fn_name)[1].split(stop)[0]
    size = int(re.search(r"snprintf\(body, (\d+),", block).group(1))
    fmt = joined_literals(block.split(f"snprintf(body, {size},")[1])
    fmt = fmt.replace("\\u2026", "…")
    fmt = expand_brand_macros(fmt, macros)
    return fmt % args, size


def netserver_index(macros):
    # Worst case for every substitution: longest node name settings.h allows, a
    # fully populated sub-line, three-digit RSSI, full ring buffer, maximum
    # fingerprint. Order must track the format string in hIndex -- title, the
    # sub-line inside BRAND_HEADER, machine, power, signal, cycles, fingerprint.
    longest_name = "X" * 20
    sub = f"{longest_name} &middot; device a4b3c2 &middot; firmware 1.2.0"
    return netserver_page(
        "static esp_err_t hIndex", "httpd_resp_set_type",
        (longest_name, sub, "Washer", "100%", -100, 5120,
         ":".join(["FF"] * 32)),
        macros)


def main():
    print("\nPage render sizes against their buffers\n")

    m = logo_macros()
    budget = int(m["LOGO_INLINE_BUDGET"])
    marks = [("washer mark", m["LOGO_WASHER_SVG"]),
             ("dryer mark", m["LOGO_DRYER_SVG"])]
    for name, svg in marks:
        used = len(svg)
        print(f"  {name:<26} {used:>5} / {budget:<5} bytes  "
              f"{used*100//budget:>3}%  {'ok' if used <= budget else 'TOO BIG'}")
        if used > budget:
            FAILED.append(
                f"{name} is {used} bytes, over the {budget}-byte inline budget")
        # Both mechanisms are needed: currentColor so the shape inherits, and the
        # media query so what it inherits actually changes between modes. Losing
        # either one gives a mark that is invisible in one of the two themes --
        # and nobody notices until a customer with dark mode opens the page.
        if "currentColor" not in svg:
            FAILED.append(f"{name} lost currentColor")
        if "prefers-color-scheme" not in svg:
            FAILED.append(f"{name} lost its dark-mode media query")
        if 'opacity=".55"' not in svg:
            FAILED.append(f"{name} lost the two-tone outer arc")
        try:
            Strict().feed(svg)
        except Exception as e:
            FAILED.append(f"{name} does not parse: {e}")

    for name, key in [("favicon washer", "LOGO_FAVICON_WASHER"),
                      ("favicon dryer", "LOGO_FAVICON_DRYER")]:
        svg = m[key]
        print(f"  {name:<26} {len(svg):>5} bytes")
        if "prefers-color-scheme" not in svg:
            FAILED.append(f"{name} lost its dark-mode media query")
        if "<rect" not in svg:
            FAILED.append(f"{name} lost its tile")
        try:
            Strict().feed(svg)
        except Exception as e:
            FAILED.append(f"{name} does not parse: {e}")

    # The two marks must not be identical, which is the whole point of having two.
    if m["LOGO_WASHER_SVG"] == m["LOGO_DRYER_SVG"]:
        FAILED.append("washer and dryer marks are identical")
    if m["LOGO_FAVICON_WASHER"] == m["LOGO_FAVICON_DRYER"]:
        FAILED.append("washer and dryer favicons are identical")

    print(f"  {'BRAND_CSS':<26} {len(m['BRAND_CSS']):>5} bytes  (shared)")
    print(f"  {'BRAND_HEADER':<26} {len(m['BRAND_HEADER']):>5} bytes  (shared)")

    page, size = netserver_index(m)
    check("netserver index", page, size,
          must_contain=("/api/update", "/api/log.csv", "/logo.svg",
                        "XMLHttpRequest", "type=file"))

    # The 401 body. Rendered when a customer dismisses the browser's sign-in
    # dialog, so it is the only branded surface around an unstylable prompt.
    # Overflowed its first buffer at 2392 bytes against 2048, which is exactly
    # why it is measured here rather than eyeballed.
    signin, ssize = netserver_page("void challenge(httpd_req_t* req)",
                                   "httpd_resp_sendstr(req, body)",
                                   ("Device a4b3c2 &middot; sign in",), m)
    # "drum" and "wise" are checked separately on purpose. The lockup splits the
    # word across two elements so the tile can colour only the first half, which
    # means a search for "drumwise" would fail even on a perfectly good page --
    # and a search for just one half would pass with the other half missing.
    check("netserver 401 sign-in", signin, ssize,
          must_contain=("class=brand", "class=lock", ">drum", "wise</span>",
                        "f.woff", "Try again", "admin"))

    portal = (SRC / "portal_page.h").read_text()
    inner = portal.split('R"HTML(')[1].rsplit(')HTML"', 1)[0]
    # The portal is served straight from PROGMEM, so there is no buffer to burst.
    # The only limit is flash, and 1.875 MB per slot makes that a non-issue --
    # but an unbalanced tag here breaks setup for every customer, so it is parsed.
    print(f"  {'portal (PROGMEM, no buffer)':<26} {len(inner):>5} bytes")
    try:
        Strict().feed(inner)
    except Exception as e:
        FAILED.append(f"portal page does not parse: {e}")
    for needle in ("certbox", "barfill", "id=\"fp\"", "mkW", "mkD", "function mark()"):
        if needle not in inner:
            FAILED.append(f"portal page is missing {needle!r}")

    print()
    if FAILED:
        for f in FAILED:
            print(f"  FAIL: {f}")
        print(f"\n{len(FAILED)} problem(s)\n")
        return 1
    print("All pages fit their buffers and parse cleanly\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
