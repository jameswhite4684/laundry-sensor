# drumwise Laundry Sensor — customer setup

What a customer does with a unit you shipped them, and how it works underneath.

---

## What the customer experiences

1. Peel the tab, or press reset. A slow-blinking LED means "not set up yet".
2. On any phone, open Wi-Fi settings and join **`drumwise-setup-a4b3c2`**.
3. The setup page opens by itself. No app, no cable, no typing an IP address.
4. Pick their Wi-Fi, type the password, name the machine, tap **Save**. The
   sensor tests the Wi-Fi connection before saving; if it cannot connect, the
   portal stays open and the existing settings are left unchanged.
5. After a successful test, the hotspot vanishes — which confirms the settings
   were saved and the sensor is restarting.

Two minutes, no instructions needed beyond a card in the box.

There is deliberately **no account and no cloud sign-up**. Notifications go to
the free ntfy app via a random topic the device generates, or to their own MQTT
broker. Nothing to register, nothing that can be discontinued later.

---

## Why a captive portal and not the alternatives

| Approach | Why not |
|---|---|
| **Improv over BLE** | Slicker, and can flash firmware from a web page. But in practice it is desktop Chrome/Edge only, which silently excludes any customer whose only computer is an iPhone. |
| **Mobile app** | Two app stores, two review processes, two codebases, and an app that must be maintained forever for a device that gets configured once. |
| **Pre-configured at the factory** | Means asking for their Wi-Fi password by email before shipping. Nobody should say yes to that. |
| **Captive portal** | Works on every phone and laptop ever made. No app, no cable, no browser requirement. |

### How the page opens by itself

Phones test for internet access when joining a network by fetching a known URL
and checking for an exact response. iOS requests `/hotspot-detect.html` and wants
the literal word `Success`; Android fetches `/generate_204` and wants a 204
status; Windows uses `/ncsi.txt`. Answering all of those with a **redirect**
instead is what makes the OS conclude "this network needs me to log in" and pop
the browser open unprompted.

`portal.h` handles all of those paths explicitly, plus a DNS server that resolves
every hostname to the device. That handling is the difference between setup Just
Working and a support call that begins "type one nine two dot one six eight".

---

## The calibration readout

The setup page carries a live vibration display — current reading, trigger level,
a bar, and the detected state, polled once a second.

This is the part that makes the product beat a $20 vibration sensor, so it is
worth understanding why. An off-the-shelf sensor gives you four fixed
sensitivity levels and no feedback; you pick one, wait three days, and find out
whether you guessed right. Here the customer starts a load, watches the number
rise, and can see immediately whether the sensor is mounted somewhere that
actually moves.

The portal keeps sampling at the full 50 Hz the whole time it is open,
specifically so that readout is real rather than decorative.

The one setting worth their attention is **"wait this long after the machine
stops"**, defaulted to 6 minutes. `test/sim_detector.cpp` shows why: at 3 minutes
a single wash cycle produces three false "done" alerts, because washers go quiet
for up to 270 seconds mid-cycle during soak and fill. The page says as much in
plain language rather than exposing a number called `quietConfirmSec`.

---

## Recovery

**Hold the BOOT button while powering on.** Settings are wiped and the portal
reopens.

This is the only recovery path a customer has if they mistype a Wi-Fi password,
so it deliberately depends on nothing else working — no serial console, no
network, no app. `PIN_FACTORY_RESET` is GPIO9, the BOOT button on the Adafruit
ESP32-C6 Feather and most C3/C6 boards.

---

## What changed structurally

Settings moved out of compile-time `#define` and into NVS. `config.h` is now the
table of **defaults** baked into the image; `settings.h` holds the live values a
customer can change.

```
config.h      compile-time defaults, your factory settings
     ↓  (first boot, or after factory reset)
settings.h    live values in NVS  ←→  portal.h  ←→  the customer's browser
     ↓
detector.h / health.h / power.h read the live values
```

**Device identity is not customer-configurable.** `nodeId` is derived from the
MAC address, so one firmware image serves every unit you ship. Two units bought
together would otherwise both be `dryer`, collide on MQTT topics, and silently
overwrite each other's state — a support nightmare that presents as a hardware
fault. The customer sets a display *name*; the device keeps a stable unique id
forever.

MQTT topics are therefore built at boot (`buildTopics()`) rather than being
string literals. Home Assistant discovery went from seven near-identical
copy-pasted blocks to one `discoverEntity()` helper, which removed a whole class
of bug where one entity inherits another's `unique_id`.

---

## What the customer can and cannot change

| Configurable in the portal | Fixed in firmware |
|---|---|
| Wi-Fi network and password | Device id, MQTT topic structure |
| Machine name | Sampling rate, FFT parameters |
| Washer or dryer | Health-monitoring thresholds |
| Home or laundromat duty cycle | Warm-up period, persistence gates |
| ntfy topic, MQTT broker details | Burst capture rate |
| Trigger level (auto or manual) | |
| Quiet period before "done" | |

Health-monitoring internals are deliberately withheld. A customer who mis-sets
those gets false fault alerts and reasonably blames the product — and the whole
argument in `HEALTH.md` for keeping advisories quiet and warnings rare falls apart
if the thresholds are user-editable.

---

## Battery cost of setup mode

Hosting an access point with a web server costs roughly 120 mA, which on battery
is real money. The portal therefore times out after **10 minutes** if nobody
connects (60 minutes on USB), then deep-sleeps and offers setup again in 5
minutes. A unit that sits in a warehouse unconfigured loses very little charge.

---

## Still to build for a real product

### Built since this list was first written

Left visible rather than deleted, because a stale "still to do" list is worse than
no list — it sends you off to solve something twice.

| Was listed as missing | Now |
|---|---|
| **Firmware updates** | Built. Signed dual-slot OTA with rollback, fleet tooling for 60 units, and a browser upload form on the on-network page. See `OTA.md` |
| **Portal password** | Built. The setup AP is WPA2 with a per-device random password, printed at boot for the label, and it survives factory reset so the label never stops matching the hardware |
| **On-network access** | Built. HTTPS with digest auth and a verifiable certificate fingerprint. See `TLS.md` |

### Genuinely still outstanding

- **TLS certificate validation on outbound notifications.** `pushNotification()`
  still calls `setInsecure()` unless you set `NTFY_ROOT_CA_SET 1`. Note this is the
  *outbound* ntfy connection, which is separate from the inbound server's own
  certificate — that one is done. `SECURITY.md` finding 5 has the openssl command.
- **MQTT over TLS.** `SECURITY.md` finding 6. Acceptable on a home LAN, not in a
  laundromat.
- **Portal feedback buttons.** Ground-truth labelling currently requires MQTT,
  which the target customer does not have. `DATA.md` covers why that is backwards.
- **A packaging insert.** The whole flow depends on the customer knowing to look
  for a Wi-Fi network called `drumwise-setup-…`, and on reading the certificate
  fingerprint from the setup page before they meet the browser warning. That is one
  card in the box, and it is the highest-leverage documentation in the product.
