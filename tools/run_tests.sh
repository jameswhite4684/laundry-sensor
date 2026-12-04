#!/usr/bin/env bash
# Run everything: C++ suites, the JavaScript suite, and the page-size guard.
#
# WHY THIS EXISTS
# ---------------
# There was no runner. Suites were compiled and executed by hand, which worked
# fine for the C++ files because they are obvious, and failed silently for
# test_name_preview.js -- a valid, passing test of live portal logic that nothing
# had executed in weeks. It was only found during a cleanup pass, and the tempting
# fix was to delete it as dead weight. It was not dead. It was unrun.
#
# So: one command, and anything added to test/ is picked up automatically.
#
# Three files in test/ are deliberately NOT suites:
#   replay.cpp       a CLI tool -- takes a recorded CSV and replays it offline
#   dump_logos.cpp   prints macro expansions for tools/check_page_sizes.py
#   dump_pages.cpp   prints whole pages for tools/preview_pages.sh
# All are still compiled here, because a suite that will not build is a failure
# whether or not it is meant to be run. They must not be RUN, though: they exit 0
# after printing HTML, so the runner would score them as passing suites with no
# assertions and quietly inflate the totals.
#
# Usage:  bash tools/run_tests.sh

set -u
cd "$(dirname "$0")/.."

BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT

pass=0
fail=0
total=0
NOT_SUITES="replay dump_logos dump_pages"

# Firmware type-check. Built separately from the suites because it needs -DARDUINO
# and the stub include path. It also runs a focused check of the HTTPS TLS policy.
#
# WHY IT EXISTS: netserver.h hides its implementation behind #ifdef ARDUINO and
# portal.h includes <Arduino.h> unconditionally, so before this the ENTIRE HTTP
# surface -- every route the browser touches, digest auth, the OTA handler -- had
# never been read by a compiler. The suite passed with all of it unverified, and a
# typo only showed up after flashing.
#
# IT LINKS, it does not merely parse. That distinction is not academic:
#
#   src/core/settings.h declared  extern Settings settings;
#   nothing anywhere defined it
#
# -fsyntax-only passed. All 327 assertions passed. `pio run` failed with
# "undefined reference to `laundry::settings'" only when ld looked for the
# storage. A syntax check CANNOT catch a missing definition; that is a linker's
# job. So both targets are linked against test/stubs/stubs.cpp, and an undefined
# reference fails here instead of on hardware.
#
# Linked separately because each supplies its own main(): the firmware borrows the
# Arduino core's via arduino_main.cpp, compile_firmware has its own.
printf '\n  Firmware link check (Arduino stubs)\n'
STUBS="test/stubs/stubs.cpp"
for spec in "main src/main.cpp test/stubs/arduino_main.cpp" \
            "compile_firmware test/compile_firmware.cpp"; do
  set -- $spec; n=$1; shift
  if g++ -std=c++17 -DARDUINO=200 -I test/stubs -I src -Wall \
         -o "$BUILD/fw-$n.elf" "$@" "$STUBS" 2>"$BUILD/fw-$n.err"; then
    w=$(grep -c 'warning:' "$BUILD/fw-$n.err" || true)
    printf '  %-22s ok    links, %s warning(s)\n' "$n" "$w"
    pass=$((pass + 1))
  else
    printf '  %-22s FAILED\n' "$n"
    grep -mE6 'error:|undefined reference' "$BUILD/fw-$n.err" 2>/dev/null \
      | head -6 | sed 's/^/      /' \
      || grep -m6 -e 'error:' -e 'undefined reference' "$BUILD/fw-$n.err" | sed 's/^/      /'
    fail=$((fail + 1))
  fi
done
if "$BUILD/fw-compile_firmware.elf"; then
  printf '  %-22s ok    TLS 1.3 policy\n' "firmware TLS policy"
  pass=$((pass + 1))
  total=$((total + 1))
else
  printf '  %-22s FAILED\n' "firmware TLS policy"
  fail=$((fail + 1))
fi

printf '\n  C++ suites\n'
for f in test/*.cpp; do
  b=$(basename "$f" .cpp)
  # Needs the Arduino stubs; handled above.
  [ "$b" = "compile_firmware" ] && continue

  if [ "$b" = "test_hourly_history" ] || [ "$b" = "test_settings_api" ] || \
     [ "$b" = "test_feedback" ]; then
    compile=(g++ -std=c++17 -O1 -DARDUINO=200 -I test/stubs -I src \
             -o "$BUILD/$b" "$f" test/stubs/stubs.cpp)
  else
    compile=(g++ -std=c++17 -O1 -I src -o "$BUILD/$b" "$f")
  fi
  if ! "${compile[@]}" 2>"$BUILD/$b.err"; then
    printf '  %-22s BUILD FAILED\n' "$b"
    head -3 "$BUILD/$b.err" | sed 's/^/      /'
    fail=$((fail + 1))
    continue
  fi

  # Compile-only targets: building them is the test.
  case " $NOT_SUITES " in
    *" $b "*) printf '  %-22s builds (not a suite)\n' "$b"; continue ;;
  esac

  if "$BUILD/$b" >"$BUILD/$b.out" 2>&1; then
    n=$(grep -oE '[0-9]+ (checks|assertions|notifications checked)' \
        "$BUILD/$b.out" | grep -oE '^[0-9]+' | tail -1)
    [ -z "$n" ] && n=$(grep -cE '\[(PASS|ok|OK)\]' "$BUILD/$b.out")
    printf '  %-22s ok    %4s checks\n' "$b" "${n:-?}"
    pass=$((pass + 1))
    total=$((total + ${n:-0}))
  else
    printf '  %-22s FAILED\n' "$b"
    grep -iE 'fail' "$BUILD/$b.out" | head -4 | sed 's/^/      /'
    fail=$((fail + 1))
  fi
done

printf '\n  JavaScript suites\n'
for f in test/*.js; do
  [ -e "$f" ] || continue
  b=$(basename "$f" .js)
  if ! command -v node >/dev/null 2>&1; then
    printf '  %-22s SKIPPED (node not installed)\n' "$b"
    continue
  fi
  if node "$f" >"$BUILD/$b.out" 2>&1; then
    n=$(grep -cE '\[PASS\]' "$BUILD/$b.out")
    printf '  %-22s ok    %4s checks\n' "$b" "$n"
    pass=$((pass + 1))
    total=$((total + n))
  else
    printf '  %-22s FAILED\n' "$b"
    grep -iE 'fail' "$BUILD/$b.out" | head -4 | sed 's/^/      /'
    fail=$((fail + 1))
  fi
done

printf '\n  Page size guard\n'
PAGE_PYTHON=
if python3 --version >/dev/null 2>&1; then
  PAGE_PYTHON=python3
elif python --version >/dev/null 2>&1; then
  PAGE_PYTHON=python
fi

if [ -z "$PAGE_PYTHON" ]; then
  printf '  check_page_sizes FAILED (Python not found)\n'
  fail=$((fail + 1))
elif "$PAGE_PYTHON" tools/check_page_sizes.py >"$BUILD/pages.out" 2>&1; then
  grep -E 'bytes|parse' "$BUILD/pages.out" | sed 's/^/  /'
  pass=$((pass + 1))
else
  printf '  check_page_sizes FAILED\n'
  grep -iE 'FAIL|OVERFLOW' "$BUILD/pages.out" | head -6 | sed 's/^/      /'
  fail=$((fail + 1))
fi

printf '\n  ----------------------------------------\n'
if [ "$fail" -eq 0 ]; then
  printf '  %d suites, %d assertions, all passing\n\n' "$pass" "$total"
  exit 0
fi
printf '  %d suites passing, %d FAILING, %d assertions\n\n' "$pass" "$fail" "$total"
exit 1
