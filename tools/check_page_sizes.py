#!/usr/bin/env python3
"""Guard rendered pages and the fixed-size chunks used to stream them.

WHY THIS EXISTS
---------------
netserver.h renders pages into fixed-size buffers or streams them in chunks.
snprintf TRUNCATES SILENTLY. There is no error, no crash, no log line -- a page
can simply be served cut short, and if the cut lands inside the <script> block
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
import ast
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
    text = (SRC / "web" / "netserver.h").read_text()
    block = text.split(fn_name)[1].split(stop)[0]
    size = int(re.search(r"snprintf\(body, (\d+),", block).group(1))
    fmt = joined_literals(block.split(f"snprintf(body, {size},")[1])
    fmt = fmt.replace("\\u2026", "…")
    fmt = expand_brand_macros(fmt, macros)
    return fmt % args, size


def strip_cpp_comments(text):
    out = []
    i = 0
    quote = None
    while i < len(text):
        if quote:
            if text[i] == "\\":
                out.append(text[i:i + 2])
                i += 2
                continue
            if text[i] == quote:
                quote = None
            out.append(text[i])
            i += 1
            continue
        if text[i] in ('"', "'"):
            quote = text[i]
            out.append(text[i])
            i += 1
            continue
        if text.startswith("//", i):
            end = text.find("\n", i)
            if end < 0:
                break
            out.append(" " * (end - i))
            i = end
            continue
        if text.startswith("/*", i):
            end = text.find("*/", i + 2)
            if end < 0:
                raise AssertionError("unterminated C++ comment")
            comment = text[i:end + 2]
            out.extend("\n" if c == "\n" else " " for c in comment)
            i = end + 2
            continue
        out.append(text[i])
        i += 1
    return "".join(out)


def cpp_code_mask(text):
    """Replace string and character literal contents while preserving offsets."""
    out = list(text)
    quote = None
    i = 0
    while i < len(text):
        if quote:
            if text[i] == "\\":
                if text[i] != "\n":
                    out[i] = " "
                if i + 1 < len(text) and text[i + 1] != "\n":
                    out[i + 1] = " "
                i += 2
                continue
            if text[i] == quote:
                out[i] = " "
                quote = None
            elif text[i] != "\n":
                out[i] = " "
            i += 1
            continue
        if text[i] in ('"', "'"):
            quote = text[i]
            out[i] = " "
        i += 1
    return "".join(out)


def cpp_function_body(text, signature):
    clean = strip_cpp_comments(text)
    mask = cpp_code_mask(clean)
    start = mask.find(signature)
    if start < 0:
        raise AssertionError(f"could not find {signature}")
    opening = mask.find("{", start)
    if opening < 0:
        raise AssertionError(f"could not find body for {signature}")
    depth = 1
    for i in range(opening + 1, len(mask)):
        if mask[i] == "{":
            depth += 1
        elif mask[i] == "}":
            depth -= 1
            if depth == 0:
                return clean[opening + 1:i]
    raise AssertionError(f"unterminated body for {signature}")


def split_cpp_args(text):
    mask = cpp_code_mask(text)
    args = []
    start = 0
    depth = 0
    for i, char in enumerate(mask):
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
        elif char == "," and depth == 0:
            args.append(text[start:i].strip())
            start = i + 1
    args.append(text[start:].strip())
    return args


def cpp_call_first_args(text, name):
    clean = strip_cpp_comments(text)
    mask = cpp_code_mask(clean)
    pattern = re.compile(r"\b" + re.escape(name) + r"\s*\(")
    calls = []
    cursor = 0
    while True:
        match = pattern.search(mask, cursor)
        if not match:
            return calls
        opening = mask.find("(", match.start(), match.end())
        depth = 1
        i = opening + 1
        while i < len(mask) and depth:
            if mask[i] == "(":
                depth += 1
            elif mask[i] == ")":
                depth -= 1
            i += 1
        if depth:
            raise AssertionError(f"unterminated {name}(...) call")
        args = split_cpp_args(clean[opening + 1:i - 1])
        if not args:
            raise AssertionError(f"{name}(...) has no format argument")
        calls.append(args[0])
        cursor = i


def join_cpp_strings(expr, macros):
    parts = []
    cursor = 0
    token = re.compile(r'"(?:\\.|[^"\\])*"|[A-Za-z_]\w*')
    for match in token.finditer(expr):
        if expr[cursor:match.start()].strip():
            raise AssertionError("unexpected expression in streamed format string")
        value = match.group()
        if value.startswith('"'):
            parts.append(ast.literal_eval(value))
        elif value in macros:
            parts.append(macros[value])
        else:
            raise AssertionError(f"unexpected token {value!r} in streamed format")
        cursor = match.end()
    if expr[cursor:].strip():
        raise AssertionError("unexpected expression after streamed format string")
    return "".join(parts)


def netserver_index(macros):
    text = (SRC / "web" / "netserver.h").read_text()
    body = cpp_function_body(text, "static esp_err_t hIndex(httpd_req_t* req)")
    formats = cpp_call_first_args(body, "put")
    if len(formats) != 12:
        raise AssertionError(
            f"hIndex streams {len(formats)} chunks, expected 12; update this guard")

    # Exercise bounded dynamic fields at their output-buffer limits. Numeric
    # values use their largest practical encodings; the page's actual total has
    # no fixed buffer limit, but each rendered chunk must fit put()'s buffer.
    escaped_name = "&quot;" * 20
    escaped_field = "X" * 159
    arguments = [
        [escaped_name],
        [],
        ["X" * 207, "n/a", "100%", "running", "Washer",
         "Mains (continuous)", "External / charging (100%)", -100, 5120],
        [],
        ["Established", 65535, 65535, "X" * 39, "X" * 75],
        [60, " checked", 60, "A" * 95],
        [escaped_name, escaped_name,
         " selected", " selected", " selected", " selected",
         " checked", " checked", " checked",
         escaped_field, " checked", escaped_field, 65535, escaped_field],
        [],
        [],
        [],
        [],
        [65535],
    ]

    chunks = []
    for index, (fmt_expr, args) in enumerate(zip(formats, arguments), 1):
        fmt = join_cpp_strings(fmt_expr, macros).replace("\\u2026", "…")
        try:
            chunks.append(fmt % tuple(args))
        except (TypeError, ValueError) as e:
            raise AssertionError(
                f"hIndex chunk {index} format arguments changed: {e}") from e

    buffer = re.search(r"\bchar\s+buf\[(\d+)\]\s*;", body)
    if not buffer:
        raise AssertionError("could not find the hIndex chunk buffer size")
    return chunks, int(buffer.group(1))


def check_streamed(name, chunks, budget, must_contain=()):
    for i, chunk in enumerate(chunks, 1):
        used = len(chunk)
        pct = used * 100 // budget
        ok = used < budget
        print(f"  {name + ' chunk ' + str(i):<26} {used:>5} / {budget:<5} bytes  "
              f"{pct:>3}%  {'ok' if ok else 'OVERFLOW'}")
        if not ok:
            FAILED.append(
                f"{name} chunk {i} overflows its buffer ({used} >= {budget})")

    rendered = "".join(chunks)
    print(f"  {name + ' total streamed':<26} {len(rendered):>5} bytes")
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

    chunks, chunk_size = netserver_index(m)
    check_streamed("netserver index", chunks, chunk_size,
                   must_contain=("/api/update", "/api/log.csv", "/logo.svg",
                                 "XMLHttpRequest", "type=file",
                                 "/api/csr", "/api/cert", "private key is generated",
                                 "DNS SAN", "Create and download CSR",
                                 "data-tab=notif", "data-tab=settings",
                                 "id=status", "id=notif", "id=settings",
                                 "id=history", "id=security", "id=upgrade",
                                 "data-tab=security", "SHA-256 fingerprint",
                                 "automatic renewal is not supported", "rawbtn",
                                 "power_source", "setInterval(poll,3000)",
                                 "id=ambtemp", "id=ambhum", "ambient_valid",
                                 "ambient_temp_c", "humidity_pct",
                                 "id=tempunit", "laundryTempUnit",
                                 "9/5+32",
                                 "id=sectimeout", "id=lockoutEnabled",
                                 "id=lockoutMinutes", "/api/security",
                                 "three failed sign-ins",
                                 "progressive delays"))

    # The 401 body. Rendered when a customer dismisses the browser's sign-in
    # dialog, so it is the only branded surface around an unstylable prompt.
    # Overflowed its first buffer at 2392 bytes against 2048, which is exactly
    # why it is measured here rather than eyeballed.
    signin, ssize = netserver_page("void challenge(httpd_req_t* req, bool stale = false)",
                                   "httpd_resp_sendstr(req, body)",
                                   ("Device a4b3c2 &middot; sign in",), m)
    # "drum" and "wise" are checked separately on purpose. The lockup splits the
    # word across two elements so the tile can colour only the first half, which
    # means a search for "drumwise" would fail even on a perfectly good page --
    # and a search for just one half would pass with the other half missing.
    check("netserver 401 sign-in", signin, ssize,
          must_contain=("class=brand", "class=lock", ">drum", "wise</span>",
                        "f.woff", "Try again", "admin"))

    portal = (SRC / "web" / "portal_page.h").read_text()
    inner = portal.split('R"HTML(')[1].rsplit(')HTML"', 1)[0]
    # The portal is served straight from PROGMEM, so there is no buffer to burst.
    # The only limit is flash, and 1.875 MB per slot makes that a non-issue --
    # but an unbalanced tag here breaks setup for every customer, so it is parsed.
    print(f"  {'portal (PROGMEM, no buffer)':<26} {len(inner):>5} bytes")
    try:
        Strict().feed(inner)
    except Exception as e:
        FAILED.append(f"portal page does not parse: {e}")
    for needle in ("certbox", "barfill", "id=\"fp\"", "mkW", "mkD",
                   "function mark()", "id=\"ambientTemp\"",
                   "id=\"ambientHumidity\"", "ambient_valid",
                   "id=\"tempUnit\"", "Fahrenheit", "laundryTempUnit",
                   "9/5+32", "id=\"lockoutEnabled\"",
                   "id=\"lockoutMinutes\"", "progressive sign-in delays"):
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
