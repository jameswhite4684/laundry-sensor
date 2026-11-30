#!/usr/bin/env bash
# Run before pushing, especially before making a repo public.
#
# Catches the two mistakes that are unrecoverable once published:
#   1. a firmware signing key committed to history
#   2. real WiFi / MQTT / ntfy credentials left in config.h defaults
#
# Deleting a key in a later commit does not help. It stays in the history, in
# every clone, and in every fork. This script exists because the cost of the
# mistake is "generate a new key and physically reflash every unit you shipped".

set -uo pipefail
cd "$(dirname "$0")/.." || exit 1

RED=$'\033[31m'; GRN=$'\033[32m'; YEL=$'\033[33m'; OFF=$'\033[0m'
fail=0
warn=0

say_fail() { echo "${RED}  FAIL${OFF}  $1"; fail=$((fail+1)); }
say_warn() { echo "${YEL}  WARN${OFF}  $1"; warn=$((warn+1)); }
say_ok()   { echo "${GRN}  ok${OFF}    $1"; }

echo
echo "Checking for secrets before publish"
echo "-----------------------------------"

# --- 1. signing keys on disk, tracked by git ------------------------------
found_keys=$(find . -type f \( -name '*.pem' -o -name '*.key' -o -name '*signing_key*' \) \
             -not -path './.git/*' 2>/dev/null)
if [ -n "$found_keys" ]; then
  while IFS= read -r k; do
    [ -z "$k" ] && continue
    if git ls-files --error-unmatch "$k" >/dev/null 2>&1; then
      say_fail "TRACKED BY GIT: $k  -- remove with: git rm --cached '$k'"
    else
      say_ok "present but untracked: $k"
    fi
  done <<< "$found_keys"
else
  say_ok "no key files in the working tree"
fi

# --- 2. keys anywhere in git history --------------------------------------
if [ -d .git ]; then
  hist=$(git log --all --pretty=format: --name-only 2>/dev/null \
         | sort -u | grep -Ei '\.(pem|key|p12|pfx)$|signing_key' || true)
  if [ -n "$hist" ]; then
    say_fail "key files exist in git HISTORY (not just now):"
    echo "$hist" | sed 's/^/          /'
    echo "          These are unrecoverable once pushed. Rotate the key."
  else
    say_ok "no key files anywhere in git history"
  fi
else
  say_warn "not a git repo yet, history not checked"
fi

# --- 3. real credentials left in config.h --------------------------------
# The placeholders are the safe state. Anything else may be real.
check_placeholder() {
  local macro="$1" placeholder="$2"
  local line
  line=$(grep -E "^#define $macro " src/core/config.h 2>/dev/null || true)
  if [ -z "$line" ]; then
    say_warn "$macro not found in config.h"
    return
  fi
  if echo "$line" | grep -qF "$placeholder"; then
    say_ok "$macro is still the placeholder"
  else
    say_fail "$macro looks REAL -- do not publish a binary or repo with this"
  fi
}
check_placeholder WIFI_SSID     "your-ssid"
check_placeholder WIFI_PASSWORD "your-password"
check_placeholder MQTT_PASSWORD "mqtt-password"
check_placeholder NTFY_TOPIC    "change-me"

# FACTORY_SECRET is the inverse of the others: the placeholder is the UNSAFE
# state for a shipping build, but a real value must never be committed. Both
# directions are a problem, so report each accordingly.
fs=$(grep -E '^#define FACTORY_SECRET ' src/core/config.h 2>/dev/null || true)
if echo "$fs" | grep -q "CHANGE-ME"; then
  if grep -qE '^#define ATTESTATION_ENABLED 1' src/core/config.h 2>/dev/null; then
    say_fail "attestation is ON but FACTORY_SECRET is still the placeholder"
  else
    say_ok "FACTORY_SECRET placeholder (attestation off, fine)"
  fi
else
  if [ -d .git ] && git ls-files --error-unmatch src/core/config.h >/dev/null 2>&1; then
    say_fail "FACTORY_SECRET looks REAL and config.h is tracked by git"
  else
    say_warn "FACTORY_SECRET is set; never commit or publish this file"
  fi
fi

# --- 4. published binaries built from real defaults -----------------------
# A .bin inherits whatever was in config.h at build time. Publishing one built
# with real credentials leaks them to anyone who downloads the update.
bins=$(find . -name '*.bin' -not -path './.git/*' 2>/dev/null | head -5)
if [ -n "$bins" ]; then
  say_warn "binaries present in the tree; confirm they were built from placeholders:"
  echo "$bins" | sed 's/^/          /'
fi

echo
if [ "$fail" -gt 0 ]; then
  echo "${RED}  $fail problem(s) must be fixed before publishing.${OFF}"
  echo
  exit 1
fi
if [ "$warn" -gt 0 ]; then
  echo "${YEL}  $warn warning(s). Read them, then proceed if you are happy.${OFF}"
  echo
  exit 0
fi
echo "${GRN}  Clean. Safe to publish.${OFF}"
echo
