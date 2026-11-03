# Firmware updates

---

## First: the USB stick idea will not work, and here is why

Plugging a thumb drive into a sensor so it flashes itself is a good instinct, but
it is **not possible on this hardware.**

The ESP32-C6's USB peripheral is USB-Serial-JTAG — **device mode only**. It can
present itself *to* a computer as a serial port, which is how you flash it today.
It has no USB **host** controller, so it cannot enumerate, power, or read a mass
storage device. No firmware fixes that.

Making it possible would mean an ESP32-S2/S3 (which have USB-OTG, though host
mode there is fiddly and power-hungry) or a separate USB host chip. Both cost
more, draw more, need a connector exposed on every enclosure, and would still be
slower than the network. It is the wrong direction.

**A USB cable from a laptop does work, without any manual boot dance.** esptool
can put the C6 into download mode over USB-Serial-JTAG by itself — no holding
BOOT, no jumper. So flashing is genuinely just "plug in, run command". At 60
machines it is still one cable and one crouch behind an appliance per unit, call
it an hour. Which is exactly why the network path exists.

---

## Can a customer update their own device? Yes — but this needed fixing

It did not work before. The portal only opened when a device had **never been
configured**, so the only other way in was factory reset — which wipes the WiFi
settings. A customer wanting to install an update had to destroy their
configuration and set the whole device up again. Unacceptable, and the kind of
flaw that only shows up when you walk through the customer's actual sequence.

The button now has two tiers:

| Action | Result |
|---|---|
| Hold BOOT briefly at power-on | **Maintenance mode.** Portal opens, every setting kept, firmware upload offered. |
| Hold BOOT for 8+ seconds | **Factory reset.** Settings wiped. Recovery only. |

The firmware blinks the LED while you hold and prints a countdown to serial, so
the two are distinguishable without guessing.

### What the customer does

1. Download the update file you published (on their phone is fine).
2. Hold BOOT, power-cycle the sensor, release.
3. Join `drumwise-setup-xxxxxx`, the page opens itself.
4. Under **Firmware**, choose the file, press Install. A progress bar runs.
5. The page stops responding — which is the confirmation it worked.

Settings survive. No reconfiguration, no MQTT broker required, no internet needed
at the device end. This is the update path for a home customer who only uses ntfy
notifications and has no MQTT at all.

If they wander off mid-maintenance, the portal times out after 20 minutes and the
sensor resumes normal operation rather than sitting in a dead state.

The uploaded file still has to carry a valid signature, so a customer cannot be
tricked into installing something hostile by being emailed a file.

---

## The three paths, by fleet size

| Units | Method | Effort | Physical access |
|---|---|---|---|
| 1 | Portal upload — hold BOOT, join setup AP, choose file | 2 min | Reach the button |
| 1–5 | USB cable + `pio run -t upload` | 1 min each | Cable per unit |
| **60** | **`tools/fleet_ota.py`** — one MQTT publish | **one command** | **none** |

For a laundromat:

```bash
python3 tools/fleet_ota.py firmware.bin \
    --broker 10.0.0.5 --version 1.2.0 --user mqtt-user --password secret
```

That script serves the image over HTTP from your laptop, publishes one retained
command to `laundry/all/ota`, and then reports which units check in. Nobody moves
a machine.

---

## Why plain HTTP is not a mistake

The image is **signed**, and the device verifies the signature before installing
it. So the transport does not need to be trusted at all — a unit handed a
tampered image rejects it and keeps running the old firmware.

That decoupling is the whole design:

```
  TRUSTED            NOT TRUSTED
  ┌──────────┐       ┌────────────────────────────┐
  │ your     │       │ HTTP server on a laptop    │
  │ signing  │──────▶│ the laundromat's WiFi      │──▶ device verifies
  │ key      │       │ an MQTT broker you borrowed│    signature, then
  └──────────┘       └────────────────────────────┘    installs or refuses
```

Consequences worth noticing:

- **No cloud service to operate.** No TLS certificate to renew, no server to keep
  alive, no thing that can be shut down and brick the product. Contrast with
  SmartDry in `BUSINESS.md`.
- **A 404 is harmless.** No updates available just means no updates. The sensor
  keeps detecting laundry indefinitely.
- **You can hand a customer a `.bin` by email** and it is still safe.

The MD5 in the command is **integrity, not security** — it catches truncated
downloads and the wrong file being served. Do not confuse the two.

---

## Setting up signing

One-time. Generate a key and keep it somewhere you will not lose it:

```bash
espsecure.py generate_signing_key --version 2 ota_signing_key.pem
```

Enable verification in the build so unsigned images are rejected. In
`platformio.ini`:

```ini
board_build.app_signing_key = ota_signing_key.pem
build_flags =
    ${env.build_flags}
    -DCONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT=1
    -DCONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT=1
```

This is signature verification **without** Secure Boot, which is the right first
step: OTA images must be signed, but you have not burned any eFuses, so a mistake
is still recoverable over USB. Turning on full Secure Boot v2 later makes the
*bootloader* enforce it too — at which point unsigned firmware will not boot at
all, and the operation is permanent.

Sign a build:

```bash
espsecure.py sign_data --version 2 --keyfile ota_signing_key.pem \
    --output firmware-signed.bin .pio/build/feather_c6/firmware.bin
```

`fleet_ota.py` warns if the image you hand it looks unsigned, because discovering
that after publishing to 60 machines is a bad afternoon.

---

## Who needs the signing key

**Only you. Nobody else, ever.**

This is asymmetric signing, so the two halves have completely different
distribution rules:

| | Where it lives | Who sees it |
|---|---|---|
| **Private key** | Your machine, plus offline backups | You alone |
| **Public key** | Compiled into the firmware on every unit | Everyone, harmlessly |

You sign once. What you distribute is the **signed binary**, which is already
self-authenticating — the proof travels with the file.

### Two different questions that "can I publish it?" runs together

Earlier in this document I said publishing the signed binary is safe. That answer
was about **security**, and it is still true: a published image cannot be used to
attack your existing units, because it cannot be modified and cannot be forged.

It is *not* an answer about **commerce**. Publishing the binary is exactly what
lets someone flash it to a $7 board and sell it as your product. Those are
different problems with different answers, and conflating them would mean
following security advice into a business mistake.

| Question | Answer |
|---|---|
| Can a published binary be weaponised against my units? | No. Signature holds. |
| Can a published binary be flashed to third-party hardware? | **Yes, and nothing in cryptography prevents it.** |

If you only care about the first, publish freely. If you care about the second,
see "Controlling who gets the binary" below.

### So can you post updates publicly? Yes, if you want to.

Put the signed `.bin` on GitHub Releases, a website, Dropbox, anywhere. A
customer, a technician, a laundromat owner or a stranger can all download it and
push it to devices, and none of them need the key or can do any harm with the file:

- **They cannot modify it.** Change one byte and the signature no longer
  verifies, and every device refuses it.
- **They cannot forge a new one.** Producing a valid signature requires the
  private key.
- **They cannot transplant the signature** onto different firmware. The signature
  is computed over the content, not attached to it as a label.

A signature is a *proof*, not a secret. Publishing it is what it is for.

That is exactly why the fleet script serves over plain HTTP: whoever runs it needs
the file, not your trust.

---

## Controlling who gets the binary

Start from the uncomfortable fact: **a binary you hand someone is a binary they
have.** No cryptography prevents code from running on hardware its owner controls.
So the goal is not "impossible", it is "not worth their time".

Ranked by actual effectiveness, which is not the order people usually try:

### 1. Do not publish the binary. Publish the source instead.

The highest-leverage move, and free. Distribute builds only to people who bought
hardware — an emailed file, a gated download, or just running `fleet_ota.py`
yourself as part of a service contract.

You can still be an open project. Publish the **source**, keep the **signed
build** private. Anyone can compile it, but their build is not signed with your
key, so it cannot OTA onto genuine units, and they had to do real work to get
there. That filters out essentially all casual cloning while keeping the goodwill
and the free code review.

Note this composes with attestation rather than replacing it: attestation only has
teeth once obtaining the binary is itself a step.

### 2. Make a clone visibly second-class

Already built (`ATTESTATION_ENABLED`). A cloner's device refuses updates and
reports `unattested`. If they resell it, *their* customers hit the wall and
complain to *them*. That is the outcome you want — the support cost lands on the
person who caused it.

### 3. Sell hardware a generic board is not

The cheap version of a moat: put something on your board that a bare dev kit does
not have and check for it. A specific resistor divider on an ADC pin costs pennies
and means a cloner has to replicate hardware, not just flash a file. The serious
version is a crypto element (ATECC608) or the read-protected eFuse HMAC key in
`SECURITY.md`.

### 4. Flash encryption

This is what makes attestation actually hold, because it closes the "dump one
unit, recover the factory secret" hole — a dump yields ciphertext. Same permanence
caveat as Secure Boot: it is an irreversible eFuse burn. Worth revisiting when you
do the commercial batch.

### 5. Licensing

Not technical, and often the most effective against the threat that actually costs
money. A licence forbidding commercial redistribution gives you takedown leverage
against someone selling clones on a marketplace, which is where real revenue is
lost. Crypto does not get a listing removed; a rights complaint does.

### Which threat are you actually defending against?

Worth separating, because the answers differ sharply:

| Who | Harm | What works |
|---|---|---|
| Hobbyist flashing it for their own dryer | ~None. Arguably marketing. | Nothing, and do not bother |
| Someone reselling clones as your product | Real: support load, reputation | Don't publish the binary, plus licensing, plus attestation |
| Competitor extracting your approach | Real but slow | Almost nothing — they would reverse-engineer regardless |

### The reframe worth sitting with

Your moat is not the binary. `HEALTH.md` says the failure-detection claims are
unvalidated simulation, and `BUSINESS.md` says a laundromat deployment is the only
realistic way to get real failure data.

**That dataset is the asset.** Someone with your `.bin` still has no validated
thresholds across appliance models, no failure history, and no support
relationship. Protecting the binary is worth some effort; it is worth much less
effort than getting the data that a clone cannot copy.

---

### Where the private key should live

- **Not in the git repo.** Committing a signing key to a public repository is the
  classic unrecoverable mistake — easy to make, because the key naturally sits
  right next to `platformio.ini` and `git add -A` does not ask questions. The
  supplied `.gitignore` excludes `*.pem`, `*.key` and `*signing_key*`, and
  `tools/check_no_secrets.sh` fails loudly if one is tracked **or present anywhere
  in history**. Deleting it in a later commit does not help: it stays in every
  clone and fork.
- **Not on the laptop you carry to laundromats.** That is the machine most likely
  to be lost or stolen.
- **Two offline backups, in different places.** An encrypted USB stick in a safe,
  or a password manager entry with the file attached. This is a small file you
  will need in three years.
- **If you ever hire anyone**, they get signed binaries or a build server that
  holds the key — never the key itself.

### Do not publish a binary built with your own credentials

A subtle consequence of `config.h` holding compile-time defaults: whatever is in
it at build time is baked into the image. Build with your real WiFi password
still in `WIFI_SSID`/`WIFI_PASSWORD` and publish that `.bin`, and you have handed
your network credentials to everyone who downloads the update.

Always build release images from the placeholder values. `check_no_secrets.sh`
checks this too:

```bash
bash tools/check_no_secrets.sh
```

```
  FAIL  TRACKED BY GIT: ./ota_signing_key.pem
  FAIL  key files exist in git HISTORY (not just now)
  FAIL  WIFI_PASSWORD looks REAL -- do not publish a binary or repo with this
```

### How bad is losing the key?

This depends entirely on a decision you have not made yet, which is a good reason
to make it deliberately:

| Configuration | Lose the key → |
|---|---|
| **Signed app verification only** (recommended first step) | Recoverable. Reflash over USB with firmware carrying a new public key. Painful — physical access to every unit — but not fatal. |
| **Secure Boot v2 burned into eFuses** | **Permanent.** Those units can never accept new firmware again, by design. |

---

## Can Secure Boot v2 be turned on later, over the air?

**No. Plan on it being impossible, and decide per production batch instead.**

This is worth being precise about, because "we'll add it in a year" is a
comfortable answer that would leave you stuck.

Enabling Secure Boot v2 needs two things that OTA cannot do:

1. **Burning eFuses** — the key digest and the `SECURE_BOOT_EN` bit. One-way,
   physical, permanent.
2. **Replacing the bootloader** with a signed one. The bootloader lives in its own
   partition, outside `ota_0`/`ota_1`. `esp_ota_write()` only ever touches the
   inactive *app* slot, by design — the whole rollback guarantee depends on it not
   being able to reach the bootloader.

Could firmware technically do both itself, via `esp_efuse` and raw flash writes?
Yes, and you should not. A failure or power loss part-way through leaves a device
with Secure Boot enabled and an unbootable or unsigned bootloader — and because
Secure Boot also locks down download mode, there is no USB recovery. That is a
permanently dead unit with no path back, times however many were in the batch.
Espressif does not support this flow, and rightly.

### What to do instead

You are pre-flashing every unit anyway, so this costs you almost nothing:

| Batch | Configuration | Rationale |
|---|---|---|
| First batch | Signed app verification only | Rejects unsigned OTA. Mistakes recoverable over USB. Learn your key handling on units where a slip is survivable. |
| Later batches | Add Secure Boot v2 at flash time | Once key custody and backups are proven. |

Units already in the field keep signed-app verification, which is genuinely most
of the benefit: **they still refuse any firmware you did not sign.** What they
lack is protection against someone with physical access and a USB cable
reflashing them entirely. For a home unit that is a low-value attack. For a
laundromat unit on a public machine it matters more — which is an argument for
enabling it on the commercial batch specifically.

Secure Boot v2 holds up to three key digests in eFuse, so rotation is possible —
but only if you provision the extra digests *before* burning. That is another
decision that cannot be deferred.

**The honest summary:** signature verification is a software setting you can add
or change with an update. Secure Boot is a hardware commitment made once, at the
bench, with a cable in your hand.

---

## Rollback

`partitions_ota.csv` gives two app slots. Updates are written to the slot that is
*not* running, then the bootloader is repointed.

A freshly installed image starts in `PENDING_VERIFY`. If nothing marks it valid,
the **next boot reverts to the previous slot automatically.** So a build that
crashes on startup costs a reboot, not a site visit.

The important detail: `otaConfirmHealthy()` is called only **after** the
accelerometer has answered and the network has come up — not at the top of
`setup()`. Confirming immediately is a common mistake that reduces rollback to
decoration, because a build that dies later would still be kept.

Enable it in the build:

```ini
build_flags = -DCONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1
```

---

## Battery interaction

Two behaviours that matter for a battery fleet:

**Units below 40% charge refuse the update** and take it after their next charge.
Half-writing a slot on a dying battery repeatedly is how a fleet update becomes
60 service calls.

**Battery units act on the command at their next wake, not immediately.** The
command is published retained, so a sleeping unit picks it up whenever it next
connects. For a laundromat where machines run constantly that is a few hours.
Plan a rollout as an afternoon, not a minute.

The cost of an update itself is negligible — the measured image is **1.216 MB**
(~1,274,700 bytes, from `pio run -e feather_c6`), and moving that over WiFi is
under 1 mAh against a 2000 mAh pack.

For reference, the same build uses **67.1% of one 1.875 MB OTA slot** and 16.8% of
RAM. Both slots are the same size, so that percentage is also the ceiling for any
future image — see `partitions_ota.csv`.

---

## What is protected against

| Attempt | Result |
|---|---|
| Publish a command pointing at attacker firmware | Image rejected — no valid signature |
| Tamper with the image in transit | Rejected — signature fails |
| Serve a truncated file | Rejected — MD5 mismatch |
| `file://` or `ftp://` URL in the command | Rejected — scheme allow-list |
| Newline or space smuggled into the URL | Rejected — control characters refused |
| Oversized payload | Rejected — bounded copy, 511-byte cap |
| Replay a retained command forever | Ignored — version already applied is recorded in NVS |
| Trigger an update on a flat battery | Refused below 40% |
| Ship firmware that crashes on boot | Bootloader reverts to the previous slot |

`test/test_otaparse.cpp` covers twelve of these cases. The OTA command is the
**only** MQTT payload this firmware parses at all — every other topic switches on
topic name and ignores content — so it gets the strictest handling in the codebase.

---

## Still missing

- **The partition table cannot be changed over the air.** A unit flashed without
  `partitions_ota.csv` can never receive a wireless update. Ship it from unit one;
  this is the one decision you cannot defer.
- **No staged rollout.** `--target <deviceid>` updates one unit, `all` updates
  everything. There is no "10% first" mechanism. For 60 machines, update one, wait
  a day, then do the rest.
- **No eFuse anti-rollback counter.** Downgrade protection *does* exist — a
  monotonic version floor in NVS, `ANTI_DOWNGRADE 1` by default, implemented in
  `provision.h` and covered by `test/test_version.cpp`. A device that boots a build
  older than the highest it has ever run rolls back. It also survives a factory
  reset, which deliberately does not clear the floor.
  What it cannot survive is a **full flash erase over USB**, which resets NVS and
  therefore the floor. That needs physical access and a cable, so it is not the
  remote attack the floor was added to close — but it is the difference between
  this and a burned eFuse counter, which nothing can reset. See `SECURITY.md`
  finding 11.
- **MQTT is still plaintext** by default (`SECURITY.md`, finding 6). An attacker
  on the network cannot install firmware, but can see that an update is happening
  and where it is served from.
