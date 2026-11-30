# Security review

Written as an honest assessment, including the things that are still wrong.
Findings are ordered by whether they block shipping.

---

## Your first question: can anyone connect to the device after setup?

**No. After setup the device has no listening services at all.**

Once the customer saves, the access point is torn down (`WiFi.softAPdisconnect`),
the web server is stopped, and the device reboots as an ordinary WiFi *client*.
From then on it only makes **outbound** connections:

| Direction | What | When |
|---|---|---|
| Outbound | HTTPS POST to the notification server | End of a cycle |
| Outbound | MQTT connection to the customer's broker | Only if they configured one |
| Inbound | **nothing** | — |

There is no web server, no telnet, no SSH, no SNMP, no UPnP, no port forwarding,
and no default password on a login prompt, because there is no login prompt. In
battery mode the device is not even powered on most of the time.

This matters directly for your botnet worry — see below.

---

## Can it be recruited into a botnet?

The realistic answer is **no, and the reasons are structural rather than lucky.**

Mass IoT compromise almost always works the same way: the device exposes an
inbound service (telnet, SSH, an HTTP admin panel) with default or hard-coded
credentials, a scanner finds it on the public internet, and it is taken over at
scale. That is how Mirai built its botnet. This device has no inbound service to
find, and nothing to log into.

The other route is a memory-safety bug in code that parses attacker-controlled
network input. So the honest question is: **what network input does this firmware
parse?**

| Input | Parsed by | Exposure |
|---|---|---|
| MQTT message payloads | **nothing** — `onMqttMessage` ignores the payload entirely and switches on topic only | None |
| MQTT topic names | `strcmp` against fixed strings | None |
| HTTP response from ntfy | Status code only, body discarded | Minimal |
| HTTP form fields in the portal | `strlcpy` into fixed buffers, bounds-checked | Setup window only |
| WiFi SSIDs during scan | `jsonEscape()` — see finding 3 | Setup window only |
| TLS / WiFi / TCP internals | Espressif's stack, not this code | Inherited |

The parsing surface is deliberately tiny and uses `strlcpy` with `sizeof()`
throughout rather than `strcpy` or `sprintf`. There is no `malloc` in the hot
path, no JSON parser, no XML, no scripting.

The residual risk is inherited from the ESP-IDF WiFi and TLS stacks, which is
also the risk you cannot avoid on any platform — and is the argument for having a
firmware update path (finding 6).

**Weak SSRF caveat:** the notification host is customer-configurable, so someone
with portal access could point the device at an arbitrary host and port. It would
send a few short HTTPS POSTs per load. There is no amplification and no
reflection, so it is useless as a DDoS tool, but it is worth knowing the primitive
exists.

---

## Findings

### Fixed in this pass

**1. The setup access point was open — FIXED**

Anyone in radio range during the setup window could join and configure the
device. Now WPA2 with a per-device 10-character password, generated on first
boot, stored under its own NVS key so a factory reset does **not** regenerate it
(otherwise the password on the label would stop matching the hardware, which is
unrecoverable). The firmware prints it at boot so it can go on the label:

```
  ---- PRINT THIS ON THE UNIT LABEL ----
   Setup network : drumwise-setup-a4b3c2
   Setup password: kq7mn3xvpr
  --------------------------------------
```

**2. The portal leaked the notification topic — FIXED**

`/api/settings` returned the ntfy topic in plaintext. On the public ntfy.sh
server **the topic name is the entire credential** — anyone holding it can read
every alert and publish fake ones. A single visit to the portal leaked it
permanently. The endpoint now returns `hasNtfy: true/false` and never the value.
WiFi and MQTT passwords were never returned.

**3. SSID JSON escaping was incomplete — FIXED**

SSIDs are chosen by whoever is broadcasting them, which includes an attacker
parking a rogue AP nearby. The old code escaped only quotes and backslashes, so a
raw newline or control byte in an SSID could break out of the JSON string and
inject structure into a document the setup page parses. Now control characters
are `\uXXXX`-escaped and non-ASCII bytes are dropped rather than risking a
malformed UTF-8 sequence. `test/test_jsonescape.cpp` covers nine cases including
structure injection, embedded NUL and raw newline:

```bash
g++ -std=c++17 -O2 test/test_jsonescape.cpp -o /tmp/esc && /tmp/esc
```

Note the setup page renders SSIDs via `textContent`, never `innerHTML`, so this
was not exploitable as XSS — but the JSON injection was real.

**4. The MQTT acknowledge topic was unlimited — FIXED**

`laundry/<id>/health_ack` discards learned health baselines. Anyone able to
publish to the broker could spam it and permanently prevent health monitoring
from completing warm-up — silently turning off the feature you are selling, while
the device looked healthy. Now rate-limited to one acknowledgement per 10 minutes.

### Still outstanding

**5. TLS certificate validation is off by default — NOT FIXED, needs your decision**

`pushNotification()` calls `setInsecure()` unless you set `NTFY_ROOT_CA_SET 1`.
The connection is encrypted but **not authenticated**, so an attacker positioned
to intercept traffic (compromised router, ARP spoofing on the LAN, hostile ISP)
can read alert contents and learn the ntfy topic.

Fix before selling anything:

```bash
openssl s_client -showcerts -connect ntfy.sh:443 </dev/null
```

Take the last certificate in the chain, paste it into `NTFY_ROOT_CA` in
`config.h`, set `NTFY_ROOT_CA_SET 1`. I deliberately did not ship a pre-filled
certificate — a hard-coded root that later rotates becomes silently broken
notifications, and that should be a decision you made and dated.

**Better answer for a product:** self-host ntfy with your own certificate, or use
ntfy access tokens instead of relying on topic secrecy. Both remove the
"topic name is the password" problem entirely.

**6. MQTT is plaintext on port 1883 — NOT FIXED**

Broker credentials cross the LAN in the clear, and MQTT is the one bidirectional
channel. Acceptable on a home LAN; not acceptable in a laundromat where you do
not control the network. Move to TLS on 8883 and treat inbound acknowledgements
as untrusted regardless.

**7. No firmware signing, no flash encryption — NOT FIXED**

This is your firmware-tampering question, and the answer is that **nothing
currently prevents it.** With physical access and a USB cable, anyone can:

- read the entire flash, including the customer's WiFi password and ntfy topic
  stored in NVS **in plaintext**
- write arbitrary firmware

The ESP32-C6 supports two mitigations, both off by default:

| Feature | What it does | The catch |
|---|---|---|
| **Secure Boot v2** | Bootloader verifies an RSA-3072 signature on the app; unsigned images refuse to boot | Permanent. Burns eFuses. Lose the signing key and you can never update the device again |
| **Flash Encryption** | AES-XTS encrypts flash, including NVS, keyed per-device | Permanent. Complicates OTA. A mistake here bricks the board |

Both are **irreversible eFuse operations**. Practise on a board you are willing
to destroy.

How much this matters depends on deployment:

- **Home units** — physical access means someone already inside the house. Low
  priority.
- **Laundromat units on public machines** — physical extraction is a realistic
  threat, and what you are protecting is *your customer's WiFi password*. Flash
  encryption is close to mandatory here.

Also consider disabling UART download mode after production, which stops flash
readout entirely. Same permanence warning.

**8. No firmware update path — NOT FIXED**

You chose pre-flashed hardware without OTA. Combined with finding 5 and the
inherited TLS/WiFi stack risk, this means a vulnerability found in ESP-IDF next
year cannot be patched on deployed units.

For home units that is defensible. For a laundromat fleet you cannot easily
revisit it is not. **If you add OTA, the images must be signed** — an unsigned
OTA endpoint is a remote code execution feature, strictly worse than no updates
at all.

---

---

## Second audit — the OTA and portal-upload additions

Reviewing the code added for firmware updates. Four findings, all fixed.

**9. The portal upload bypassed the battery guard — FIXED**

The network update path refuses below 40% battery. The portal upload, added
later, did not check at all — so the browser was a way around a guard that exists
to stop a fleet update turning into 60 service calls. The same rule now applies to
both paths, with the battery reading passed in from one place rather than
duplicated.

**10. Firmware upload was reachable before setup — FIXED**

`/api/update` was live during first-time setup, not just maintenance. An
unconfigured unit sitting on a warehouse shelf broadcasting its setup AP has no
reason to accept firmware. Now refused unless the device is configured and in
maintenance mode.

**11. Downgrade attack, newly reachable — FIXED**

Signature checking stops anyone installing firmware you did not write. It does
**not** stop them installing an old build of *yours*. This was a footnote when
updates were MQTT-only; once the portal accepts customer uploads it became a real
path: reach a maintenance window, upload last year's signed image, get its known
bugs back.

Fixed with a monotonic version floor in NVS. If the device boots into a build
older than the highest it has ever run, it rolls back to the previous slot. The
check runs after boot rather than mid-install because parsing a version out of a
half-written partition is fragile, and rollback is machinery that already exists
and is already tested. `test/test_version.cpp` covers the comparison, including
`1.10.0` correctly beating `1.9.0`.

**12. Unattested hardware could take updates — FIXED**

See the next section. Both update paths now refuse on hardware that was not
provisioned by you.

### Also reviewed and deliberately not changed

- **No CSRF tokens on the portal.** A cross-origin page could in principle POST
  to `192.168.4.1/api/save`. But the device is AP-only during setup with no
  internet route, so the customer cannot simultaneously be browsing a hostile
  site. Real but not reachable.
- **No size cap on the upload.** Bounded by the OTA partition; `Update` fails
  when the slot is full. Hardware is the limit.
- **`millis()` comparison for the post-update reboot delay.** Wraps at 49 days;
  the portal session is 20 minutes. Not worth the complexity.
- **Fleet topic `laundry/all/ota` is open to anyone with broker access.** They can
  still only install images you signed, and downgrade is now blocked. Residual
  impact is forcing a mass reboot, which MQTT TLS (finding 6) would close.

---

## Preventing the firmware from running on third-party hardware

Your signed binary will run on any ESP32-C6 anyone buys. If someone resells those
as your product, you inherit the support burden and the reputation.

### What is implemented

`src/security/provision.h` — a per-device token, `HMAC-SHA256(FACTORY_SECRET, MAC)`
truncated to 16 hex characters, written to NVS at production time by
`tools/provision.py`. Checked on every boot with a constant-time compare, so the
token cannot be probed a character at a time across repeated boots.

```bash
FACTORY_SECRET='...' python3 tools/provision.py --mac A4:C1:38:2B:7F:90
#   token : 716948eb37070335
```

Set `ATTESTATION_ENABLED 1` to turn it on. It is off by default because it is
useless until you have changed `FACTORY_SECRET`, and `check_no_secrets.sh` fails
the build if you enable it while the placeholder is still in place.

### Be clear-eyed about what this achieves

**The factory secret has to live inside the firmware to be verified.** So anyone
who dumps flash from one genuine unit recovers it and can then mint tokens for any
MAC. This is a speed bump, not a wall, and it would be dishonest to sell it as
more.

What it does buy:

- A casual cloner who flashes your published `.bin` gets a device that refuses
  updates and reports itself as `unattested` over MQTT
- Every unit you sold is individually identifiable
- It costs one production step and no hardware

### It fails soft, on purpose

An unattested device **keeps detecting laundry**. What it loses is updates, and it
publishes its status to `laundry/<id>/attestation` so a fleet owner can see clones
in their own dashboard.

Two reasons, and the second matters more:

1. A hard refuse-to-boot means any bug in this check bricks a paying customer's
   hardware. The check is not worth that risk.
2. The commercial leverage you actually want is *"clones do not get updates or
   support"*, not *"clones stop working"*. The second makes you the villain of a
   forum thread and invites someone to patch the check out and publish the patch.

### The version that actually resists cloning

The ESP32-C6 has the right primitive: burn a 256-bit key into an eFuse block with
purpose `HMAC_UP` and **read protection**. Software can then ask the hardware to
compute HMACs with that key but can never read it, so a flash dump yields nothing.

```bash
espefuse.py burn_key BLOCK_KEY0 device_key.bin HMAC_UP
```

Trade-offs before you do it:

- The burn is **permanent**. A wrong key means that unit can never attest —
  though unlike a Secure Boot mistake it stays reflashable.
- You must keep a per-device key database, and losing it is unrecoverable.
- Production gains a step and a database to protect.

Worth it when you are selling in volume and clones are demonstrably costing you
money. Not worth it for the first hundred units. Details at the bottom of
`provision.h`.

### Does any of this need internet? No. Deliberately.

The check is `HMAC(secret, MAC)` computed on the device and compared to a value in
its own flash. It works in a basement with the router unplugged, and it works in
ten years when you have moved on to something else.

**A phone-home license server would be strictly worse**, and this is the one
recommendation in this document I would argue for hardest. It buys revocation and
unit counting. It costs the single property that makes this product defensible:
that it keeps working with no vendor alive behind it.

Look at what that trade actually does:

| | Offline attestation (built) | Phone-home license check |
|---|---|---|
| Works with no internet | Yes | No |
| Works if you stop trading | Yes | **No — every unit stops** |
| Server to run forever | None | Yes |
| Revocation | Yes, via the firmware deny-list | Yes, immediate |
| Unit counting / abuse detection | No | Yes |

The second row is the whole conversation. `BUSINESS.md` opens with SmartDry
bricking its entire installed base when the servers went off, and every design
decision since has been aimed at not repeating it. Adding a license check to stop
cloning would reintroduce that exact failure mode — to solve a problem that costs
you far less than losing your customers' trust would.

There is also a practical irony: a phone-home check is *easier* to defeat than the
offline one. Block the domain in a hosts file or a firewall rule and the device
either fails open (useless) or fails closed (and now genuine customers with flaky
internet are filing support tickets).

### Revocation without a server

The gap in offline attestation is normally revocation — you cannot un-bless a unit
you already blessed. Solved here by putting the deny-list **inside the firmware**:

```c
#define REVOKED_DEVICE_IDS { "2b7f90", "a11ce3" }
```

Because the image is signed, nobody can strip an entry from the list, and shipping
a release is how the list is updated. A revoked unit keeps working until it takes
an update, at which point it will refuse further ones.

Slower than a server, needs no infrastructure, and cannot expire.
`test/test_revocation.cpp` covers eight cases including prefix and superstring
near-misses and the empty-list sentinel.

### What the device does still use the internet for

Worth separating clearly, since none of it is attestation:

| Purpose | Needs internet? | Offline alternative |
|---|---|---|
| Cycle detection | **No** | It is all on-device |
| Attestation / revocation | **No** | — |
| ntfy phone notifications | Yes | MQTT to a local broker instead |
| Fetching an update from a URL | Yes | Portal upload, or a laptop serving the file on the LAN |

A unit with MQTT to a local broker and no internet at all is fully functional,
including health monitoring and fleet updates.

### What none of this can do

If you publish the source, someone can build their own from it — and that is the
deal you made by publishing. Attestation protects the *"genuine hardware, gets
updates and support"* boundary, not the idea.

---

## Priorities

**Before you give a unit to anyone but yourself**

1. Pin the notification server's root CA (finding 5) — one paste into `config.h`
2. Print the setup-AP password on each unit's label

**Before you sell one**

3. MQTT over TLS, or document loudly that it is LAN-only (finding 6)
4. Decide on flash encryption; mandatory for commercial siting (finding 7)
5. Signed OTA, or accept that units are unpatchable forever (finding 8)
6. Consider ntfy access tokens or self-hosting so topic secrecy stops being the
   only control

**Nice to have**

7. Rate-limit the portal's `/api/save` against brute-force over WPA2
8. Restrict the configurable notification host to `https://` on port 443
9. Rate-limit failed digest attempts on the network server. The password is
   random so online guessing is hopeless, but the failures should be visible
10. Set `NETSERVER_ENABLED 0` for any unit that will never be collected from over
    the LAN. The smallest attack surface is the one that is not compiled in

---

## Third audit — the on-network HTTPS server

This addition **invalidates a claim made below**, so it is recorded before the
list rather than after it.

### The claim that is no longer true

> *No inbound services after setup. The single most important property, and the
> reason the botnet answer is "no".*

That was accurate when every endpoint lived in the access-point portal. It is not
accurate now. A mains-powered, configured unit listens on TCP 443.

Why the change was made anyway: `DATA.md` advertised bulk HTTP collection against
LAN addresses where nothing was listening, so a documented feature did not exist;
and an iPhone's captive-portal browser cannot reliably upload files or download
anything, which broke firmware installation and CSV export on half of all phones.

### What the property actually is now

| | Inbound listener |
|---|---|
| Battery unit (`POWER_MODE 1`) | **None.** Deep sleep cannot hold a socket, so the original property survives intact for the product's normal configuration |
| Mains unit, unconfigured | None — setup AP only |
| Mains unit, configured | **HTTPS on 443, LAN scope** |

So the honest statement is: *no inbound services on battery, and on mains an
authenticated TLS service reachable only from the local network.*

### Is it recruitable?

Still no, and for a reason stronger than the absence of a socket:

- **Every endpoint requires digest authentication** against a per-device random
  password. There are no unauthenticated routes, not even `/`.
- **Firmware is signature-checked at `Update.end(true)`.** An attacker who defeats
  authentication entirely still cannot install code. This is the load-bearing
  control, and it is the reason TLS here buys confidentiality rather than
  integrity.
- **Nothing is parsed before authentication.** The upload handler does not call
  `Update.begin()` until the credentials verify, so a malformed body from an
  unauthenticated peer reaches no parser.

### Brute force, and the finding that came out of asking about it

The question was whether a CAPTCHA would help. It would not, and cannot: CAPTCHAs
need internet access and third-party JavaScript, and the credential prompt here is
browser chrome that cannot host a challenge. But working out what *would* help
surfaced a real problem.

**Online guessing was never the threat.** A TLS handshake on a C6 caps an attacker
near two attempts a second. Even the original 10-character password was millions of
years at that rate.

**The offline attack was the problem.** Digest's documented weakness is that a
captured challenge/response pair can be attacked away from the device, and MD5 runs
at roughly 100 billion hashes a second on one modern GPU:

| Password | Bits | Offline, one GPU |
|---|---|---|
| 10 chars × 31 symbols — **as originally shipped** | 49.5 | **about one hour** |
| 16 chars × 31 symbols — now | 79.3 | infeasible |

Capturing the exchange still requires defeating TLS: being on the LAN, running a
MITM, and having the customer click through a substituted certificate on first use.
`fleet_collect.py` pins the fingerprint, so the scripted path was already closed.
But "narrow window plus one GPU-hour" is not a margin worth defending, and the fix
cost nothing — no units have shipped and no labels are printed.

`AP_PASSWORD_LEN` now lives in `config.h`, and `test/test_auththrottle.cpp` asserts
a floor of 72 bits, so shortening it fails the suite rather than quietly halving
the margin.

This also revises a claim made in `digest.h`. It said the random password means
"there is no dictionary to run", which is true and beside the point — a full
keyspace search at 49.5 bits does not need a dictionary.

### Failed-login throttling, and what it is actually for

Added, but honestly: it is defence in depth, not the control. Three failures are
free (a customer mistyping 16 characters is normal), then a 500 ms step per failure
capped at 5 s, forgotten after 60 s of quiet.

**Progressive delay, not lockout.** A lockout hands an attacker a denial of service
— a few deliberate bad guesses and the owner cannot get in either. The cap matters
for the same reason: an unbounded delay would let someone park requests and hold
connection slots open.

The genuinely useful part is the log line. A burst of failures is how an owner finds
out somebody is trying, and there was nowhere else that would ever surface it.

### New surface this genuinely adds

Recorded honestly rather than dismissed:

1. **The TLS server stack.** mbedTLS server-side is considerably more code than
   the client path already in use. A remote pre-auth vulnerability there would
   bypass everything above, and patching depends on the platform bump in
   `platformio.ini`.
2. **Hand-written MD5 in `digest.h`.** Written to keep the module PC-testable.
   Tested against the full RFC 1321 vector set plus the RFC 2617 worked example,
   including the multi-block and padding-boundary cases — but it is new
   cryptographic code, which always deserves suspicion.
3. **Handshake denial of service.** TLS handshakes are expensive. Anyone on the
   LAN can force them repeatedly. Cost is a sluggish sensor, not a compromised
   one, and `lru_purge_enable` bounds the connection table.

### The one thing that must not happen

**Do not port-forward 443 to a sensor.** Every argument above depends on LAN
scope. Exposed to the internet this becomes a self-signed TLS service with digest
auth facing the entire scanning population of the internet, and the threat model
in this document no longer applies. There is no legitimate reason to do it — the
remote path is the customer's own MQTT broker or ntfy, both outbound.

### Certificate lifecycle

Generated once, ECDSA P-256, fixed 2020–2050 validity, never rotated except on
factory reset. The reasoning is in `webcert.h` and the customer-facing version is
in `TLS.md`; the short form is that trust-on-first-use derives all of its value
from the certificate being stable, and scheduled renewal would train customers to
click through the exact warning that is meant to alert them.

---

## What is already right

Worth stating, because these are decisions that are hard to retrofit:

- **No inbound services on battery units**, and on mains only an authenticated,
  LAN-scoped one. See the third audit above — this was previously an unqualified
  claim and is now a narrower one.
- **No cloud, no accounts, no vendor backend.** Nothing to breach, nothing to
  shut down, no customer database to lose. See `BUSINESS.md` on SmartDry.
- **No hard-coded or default credentials anywhere.** Every secret is either
  per-device generated or customer-supplied.
- **Passwords are never read back** over any interface.
- **Inbound MQTT payloads are never parsed** — the handler switches on topic and
  ignores content, so there is no injection surface.
- **`strlcpy` with `sizeof()` throughout**, no `strcpy`/`sprintf`, no heap
  allocation in the sampling path.
- **Detection is entirely local.** Losing the network costs you the notification,
  not the function.
