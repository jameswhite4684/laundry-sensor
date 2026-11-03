#!/usr/bin/env bash
# Render the device's web pages to preview/*.html so they can be opened in a
# browser before anything ships.
#
# WHY
# ---
# Judging a brand change by reading C string literals does not work, and the
# alternative -- flash a sensor, join its access point, look at a phone -- is a
# slow loop for a design review. This builds the same macros with the same
# compiler and writes real HTML.
#
# PREVIEWING A CHANGE WITHOUT TOUCHING src/
# -----------------------------------------
# Pass an include directory to build against a candidate copy of the headers:
#
#     cp -r src preview/candidate
#     # edit preview/candidate/logo.h
#     bash tools/preview_pages.sh preview/candidate
#
# src/ is untouched, so nothing is committed until the preview is approved.
#
# DARK MODE
# ---------
# Each page is written twice. The -dark.html copy is not a hand-written second
# theme: the script finds the @media(prefers-color-scheme:dark) block in the real
# CSS and hoists its contents so they apply unconditionally. The dark values are
# therefore always the ones the device actually uses -- a duplicated theme would
# drift the first time someone edited only one of them.
#
# Usage:  bash tools/preview_pages.sh [include-dir]     (default: src)
set -eu
cd "$(dirname "$0")/.."
INC="${1:-src}"
OUT=preview
[ -d "$INC" ] || { echo "no such include dir: $INC"; exit 1; }

mkdir -p "$OUT"
rm -f "$OUT"/*.html

TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
if ! g++ -std=c++17 -I "$INC" test/dump_pages.cpp -o "$TMP/dump" 2>"$TMP/err"; then
  echo "dump_pages.cpp will not compile against $INC:"
  head -20 "$TMP/err" | sed 's/^/    /'
  exit 1
fi
"$TMP/dump" > "$TMP/all"

# The pages ask for the font at an absolute /f.woff, which is right on the device
# but resolves to the filesystem root under file://. Copy it next to the previews
# and make the reference relative, so the preview shows the real typeface rather
# than silently falling back to system-ui -- which is the entire thing being judged.
if [ -f brand/font/drumwise-subset.woff ]; then
  cp brand/font/drumwise-subset.woff "$OUT/f.woff"
fi

python3 - "$TMP/all" "$OUT" <<'PY'
import re, sys, pathlib
raw = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
out = pathlib.Path(sys.argv[2])

def force_dark(html):
    """Hoist the dark media block so it applies with no OS toggle.

    Derived from the page's own CSS rather than restated, so the preview cannot
    disagree with the firmware. Brace-matched because the block contains nested
    rules and a regex would stop at the first '}'.
    """
    key = "@media(prefers-color-scheme:dark){"
    i = html.find(key)
    if i < 0:
        key = "@media (prefers-color-scheme: dark) {"
        i = html.find(key)
        if i < 0:
            return html, False
    j = i + len(key); depth = 1
    while j < len(html) and depth:
        if html[j] == "{": depth += 1
        elif html[j] == "}": depth -= 1
        j += 1
    inner = html[i + len(key): j - 1]
    return html[:i] + inner + html[j:], True

pages = re.split(r"\n<<<PAGE:([^>]+)>>>\n", raw)[1:]
for name, html in zip(pages[0::2], pages[1::2]):
    html = html.replace("url(/f.woff)", "url(f.woff)")   # file:// has no site root
    (out / f"{name}-light.html").write_text(html, encoding="utf-8")
    dark, ok = force_dark(html)
    (out / f"{name}-dark.html").write_text(dark, encoding="utf-8")
    print("  %-22s %6d bytes   dark: %s" % (name, len(html),
                                            "forced" if ok else "NO MEDIA BLOCK FOUND"))

# Cache-bust every link. The filenames never change between runs, so a browser
# will happily re-serve a previous render -- and the resulting "you fixed it but
# it still looks wrong" is indistinguishable from a real bug. The stamp is shown
# too, so a stale tab is obvious at a glance.
import time
stamp = time.strftime("%H:%M:%S")
v = str(int(time.time()))
idx = ["<!DOCTYPE html><meta charset=utf-8><title>drumwise page preview</title>",
       "<style>body{font:15px/1.6 system-ui;margin:2rem;max-width:40rem}",
       "a{display:block;padding:6px 0}h2{font-size:15px;margin:1.4rem 0 .2rem}",
       "code{background:#eee;padding:1px 5px;border-radius:3px}</style>",
       "<h1>drumwise device pages</h1>",
       f"<p>Built <code>{stamp}</code> by tools/preview_pages.sh from the real ",
       "headers. Links carry a cache-buster; if a page looks stale, check this ",
       "timestamp against the run that produced it.</p>",
       "<p>The -dark copies hoist each page's own dark rules, so no OS toggle ",
       "is needed.</p>"]
for name in pages[0::2]:
    idx.append(f"<h2>{name}</h2>")
    idx.append(f'<a href="{name}-light.html?v={v}">light</a>')
    idx.append(f'<a href="{name}-dark.html?v={v}">dark</a>')
(out / "index.html").write_text("".join(idx), encoding="utf-8")
print("  build stamp %s" % stamp)
PY
echo
echo "  open $OUT/index.html"
