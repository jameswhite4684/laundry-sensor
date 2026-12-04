# Configurable login lockout — persisted, disable-able, hardened by default

**Status:** ready to implement. Follow-up to #25. #25 added a login lockout but
(a) reversed the original progressive-delay anti-DoS design with no escape hatch,
and (b) left the duration runtime-only (resets to 5 min on every reboot, so a
battery unit that reboots each wake never keeps a configured value).

## Decision
Keep the lockout and ship it **hardened by default** (enabled, 3-attempt
threshold), but make it **configurable to the point the owner can disable it** —
because at a public laundromat anyone can trip three bad logins and lock the
owner out, which is the exact owner-DoS the original progressive-delay design
deliberately avoided. And the configuration must **persist** across reboots.

## Design

### Two persisted settings (src/core/settings.h)
- `bool lockoutEnabled` — default **true** (hardened out of the gate).
- `uint8_t lockoutMinutes` — default **5**, range **1–60** (reuse the existing
  `parseSecurityTimeoutMinutes` validation).
Keep the threshold fixed at `AUTH_LOCKOUT_THRESHOLD = 3` for now (can be exposed
later if wanted). **Bump `SETTINGS_VERSION`** and migrate: existing settings get
`lockoutEnabled = true`, `lockoutMinutes = 5`.

### Behavior
- **lockoutEnabled = true (default):** the #25 behavior — 3 consecutive failures
  -> locked out for `lockoutMinutes`. The lockout *state* stays runtime-only
  (clearing on reboot is correct); only the *configuration* persists.
- **lockoutEnabled = false:** fall back to the **original progressive delay** —
  restore the pre-#25 `authThrottleMs` formula (`over * AUTH_THROTTLE_STEP_MS`,
  capped at `AUTH_THROTTLE_MAX_MS`; it's in git history before #25). So disabling
  the lockout never means *zero* protection: it reverts to the no-DoS throttle the
  original design chose on purpose. The owner trades "lock the attacker out" for
  "never lock myself out," while still slowing brute force.

### Persistence
Both settings live in the NVS settings blob, so a configured value survives the
reboot a battery unit does every wake. This is the main fix over #25.

### UI
On the Security (or Settings) page and the setup portal: an enable/disable toggle
plus the duration field (reuse the existing security-timeout input). Grey out or
hide the duration when disabled.

### Docs
Restore the original "why not a lockout" reasoning in the `netserver.h` comment
that #25 overwrote, updated to the new model: lockout on by default for
hardening; disabling reverts to progressive delay; so there is always protection
and the owner-DoS is strictly opt-in.

## Tests
- `lockoutEnabled = true`: 3 failures -> `authLockoutActive` true for the
  duration, then clears.
- `lockoutEnabled = false`: `authThrottleMs` returns the progressive delay and
  `authLockoutActive` is never true.
- Settings round-trip: save both, reload, values persist; migration from the old
  `SETTINGS_VERSION` yields enabled / 5 / threshold 3.
- `parseSecurityTimeoutMinutes` bounds (already covered).
- Build C6 in battery and mode-0.

## Do not
- Do not leave the duration runtime-only — it must persist, or battery units
  never keep it.
- Do not make "disabled" mean no throttling at all — fall back to progressive
  delay.
