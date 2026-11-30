# Compile-only stubs for the Arduino / ESP-IDF surface

These exist so `netserver.h`'s `#ifdef ARDUINO` block and `portal.h` can be
type-checked by a PC compiler. They are NOT a simulator: nothing here runs, and
several functions return obviously fake values.

## Why this matters

Those two files hold the HTTP endpoints -- every route the customer's browser
touches. Before these stubs, no compiler had ever read them. A typo there
survived the entire 327-assertion suite and surfaced only after flashing.

## The one rule

**Signatures must match the real API.** A permissive stub is worse than none: if
`send_P` took varargs, calling it wrongly would compile here and fail on device,
and the check would be actively misleading. Where a real signature is known, it is
reproduced exactly -- including `ssize_t` vs `size_t`, and const-ness.

If you add a stub, copy the signature from the real header rather than from the
call site you are trying to satisfy.

## The trap that actually bit

`HTTPMethod` and `httpd_method_t` are BOTH `typedef enum http_method` on the ESP32
core, so `HTTP_GET` is one shared symbol. Declaring two separate enums here -- the
obvious thing to do -- produced a clash that does not exist on the real toolchain,
and the tempting "fix" was to change `src/`. That would have been damage caused
entirely by a bad stub. Hence `http_parser.h`, and hence the rule above.

## Coverage

Before: 11 of 18 headers were read by a compiler. `netserver.h` only above its
`#ifdef ARDUINO`; `portal.h`, `ota.h`, `settings.h`, `power.h`, `burst.h`,
`provision.h` and `main.cpp` not at all.

After: **18 of 18, plus `main.cpp`.**

## Verified by breaking it

The check was confirmed to FAIL on: a misspelled `configTime`, a wrong method name
on the battery gauge, a broken `RTC_DATA_ATTR`, a typo'd `httpd_resp_set_type`, a
renamed font-length constant, an endpoint pointed at a missing handler, and a
`send_P` call missing its cast.

One earlier "negative test" reported a MISS and was itself wrong -- it patched a
symbol that does not appear in `main.cpp`, so it changed nothing. An assertion you
have not watched fail is not evidence, and neither is a negative test you have not
checked actually edits something.

## What the host CANNOT check

`uint32_t` is `unsigned int` on x86-64 and `long unsigned int` on riscv32. So the
`-Wformat` warnings the real toolchain reported for `%u` with a `uint32_t` **cannot
be reproduced here at all** -- on this host that code is correct and silent.

Verified, not assumed: a `printf("%u", (uint32_t)v)` test compiles warning-free
with `-Wall -Wformat` on the build box.

The fix is `%lu` with an explicit `(unsigned long)` cast, which is right on both.
Note that changing `%u` to `%lu` *alone* would be wrong here -- it would warn on
any target where `uint32_t` is `unsigned int`. The cast is what makes it portable.

Consequence: a clean run of this check does not mean a clean `pio run`. Type
widths, ABI and linking all differ. Treat it as a fast pre-filter, not a substitute.

## It links now, and that was not optional

`-fsyntax-only` missed a real bug that `pio run` caught:

    src/core/settings.h  declared  extern Settings settings;
    nothing anywhere  defined  it

Every translation unit saw the declaration and compiled. 327 assertions passed.
The stub type-check passed. It failed only when `ld` went looking for storage:
`undefined reference to laundry::settings`.

A syntax check cannot catch a missing definition. That is what a linker is for.
So `stubs.cpp` provides definitions and both firmware targets are LINKED.

Confirmed by deleting the fix again: the old `-fsyntax-only` check passed the bug
straight through; the linking check produces the same error the real toolchain did.

### Why the globals are defined in compile_firmware.cpp, not in stubs.cpp

`laundry::settings` is firmware state, not a platform stub. Putting it in
`stubs.cpp` would satisfy the missing-definition bug for the FIRMWARE too, and
this check would go permanently blind to the exact class of error that prompted
it. So each target defines its own, and the two are linked separately.
