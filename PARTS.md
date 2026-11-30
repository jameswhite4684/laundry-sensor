# Parts list — one battery-powered WiFi 6 unit

Everything for a single sensor. Prices are US, checked August 2026, excluding
shipping and tax — verify before ordering.

---

## First, an honest note on WiFi 6

For this application WiFi 6 buys you **nothing** in throughput. The sensor sends
a few dozen bytes per load. A 2014 ESP8266 would move the data fine.

Two things about the ESP32-C6 *are* genuinely worth having, and neither is speed:

- **Target Wake Time (TWT)**, a WiFi 6 power-saving feature that lets the device
  negotiate scheduled wake windows with the router instead of listening
  constantly. This matters for a battery build.
- **An 802.15.4 radio** alongside WiFi, which gives you Thread and Zigbee. That
  is the route to a Matter device that Apple Home, Google Home and Alexa handle
  natively — the "sell into an ecosystem" path in `BUSINESS.md`, and the
  strongest structural answer to how SmartDry died.

So: buy the C6 for the radio flexibility and the low-power silicon, not for the
6.

---

## The build

| # | Part | Why this one | Price | Link |
|---|---|---|---|---|
| 1 | **Adafruit ESP32-C6 Feather** (PID 5933) | WiFi 6 + BLE 5 + 802.15.4. Built-in LiPo charger, built-in MAX17048 fuel gauge, 17 µA deep sleep, STEMMA QT port | $14.95 | [adafruit.com/product/5933](https://www.adafruit.com/product/5933) |
| 2 | **Adafruit LIS3DH accelerometer** (PID 2809) | Hardware FIFO for the 1344 Hz diagnostic burst, motion-wake interrupt, STEMMA QT | $4.95 | [adafruit.com/product/2809](https://www.adafruit.com/product/2809) |
| 3 | **STEMMA QT / Qwiic cable, 50 mm** (PID 4399) | The entire I²C wiring harness. One click at each end | $0.95 | [adafruit.com/product/4399](https://www.adafruit.com/product/4399) |
| 4 | **LiPo battery 2000 mAh** (PID 2011) | JST-PH 2-pin, plugs straight into the Feather | $12.50 | [adafruit.com/product/2011](https://www.adafruit.com/product/2011) |
| 5 | **USB-C cable** | Flashing and recharging | ~$5 | any |
| 6 | **Neodymium magnets, 10 mm** ×2 | Mounting. Or 3M VHB tape | ~$2 | any |

**Total: about $41.** Roughly $60 with a printed enclosure and shipping.

Everything except the magnets comes from one Adafruit order, which is worth
something on its own — no waiting on three suppliers.

### Why this costs more than the $15 build in README.md

The generic ESP32-C3 build is cheaper and works, but on battery you would have
to add a charge controller, a fuel gauge, and the wiring for both. By the time
you do, the Feather is cheaper and smaller. Buying the integration is the right
call here.

---

## Optional: the wire that turns 5 months into nearly 3 years

Skip this and the sensor polls on a timer. Add it and the accelerometer wakes
the chip only when the machine actually moves.

| Solder-free (timer poll) | One soldered wire (motion wake) |
|---|---|
| Idle current ~295 µA | Idle current ~20 µA |
| **~5 months** on 2000 mAh | **~2.8 years** on 2000 mAh |
| Zero tools | Soldering iron, one joint |

That is **about 6.7× the runtime**, not 4×. The idle current falls by nearly 15×,
but battery life does not scale with idle alone — the active periods are unchanged
and they set the floor. 6.7× is the number that survives the arithmetic.

One wire from the LIS3DH **INT** pad to the Feather's **A0** pin. `MOTION_WAKE_PIN`
is already set to match, so no config change is needed either way.

> **The INT wire alone is not enough.** It is the first of three modifications,
> and the ~2.8 year figure above requires all of them. The other two — permanent
> sensor power, and removing the breakout's power LED — are in
> [Permanent sensor power](#permanent-sensor-power-and-the-led-that-comes-with-it)
> below. Fitting only the INT wire gets you a unit that never wakes on motion at
> all; fitting the first two gets you one that wakes correctly and flattens the
> pack in about two months.

> **A0 is GPIO1 on this board, not GPIO0.** The variant header settles it:
> `static const uint8_t A0 = 1;`. GPIO0 is broken out separately as `IO0` and is
> A6/SS. This page previously said A0 was GPIO0 while the firmware watched
> GPIO0 — so a wire soldered exactly as instructed reported "no INT wire" and
> silently ran at 5 months instead of 2.8 years. Fixed; if you built a unit
> before this note, reflash rather than resoldering.

### What happens if you skip it

Nothing bad, and you do not need to change any settings. The firmware **detects at
boot whether the wire is there** and tells you which mode you are in:

```
[power] no INT wire on GPIO1 -- timer polling only
[power] this works fine; expect ~5 months on a 2000mAh pack.
[power] solder LIS3DH INT to that pin for ~2-3 years instead.
```

versus, with the wire:

```
[power] motion wake active on GPIO1 (INT wire detected)
[power] expect roughly 2-3 years on a 2000mAh pack
```

Detection is deterministic, not a guess: the firmware briefly disables the
accelerometer's interrupt high-pass filter so that gravity alone (~1000 mg)
exceeds a 32 mg threshold, forcing INT to assert. If the pin goes high, the wire
is connected.

**This check exists because skipping the wire used to break things silently.** The
wake pin is configured to wake on a HIGH level, and an unconnected pin floats — it
drifts high on coupled noise and wakes the chip continuously, which would turn a
2.8-year battery into a few days while the device carried on working perfectly.
That is close to undiagnosable from the symptoms. The pin is now pulled down so a
missing wire reads LOW, and GPIO wake is only armed once the wire is confirmed.

So: skip it freely, recharge twice a year, and add it later if you get bored of
that. Nothing else changes.

You will also want a **header strip** (comes with the LIS3DH) or just tack the
wire directly to the INT pad.

---

## Permanent sensor power, and the LED that comes with it

### Why the INT wire does nothing on its own

The Feather's 17 µA deep sleep comes from a second LDO that cuts power to the
STEMMA QT port and the NeoPixel while the chip is asleep. That is the feature
this board was chosen for.

It is also directly at odds with motion wake. **A sensor with no power cannot
raise an interrupt.** With the LIS3DH fed from the switched rail, the moment the
Feather sleeps the accelerometer dies with it, and the INT line goes and stays
low. The wire is connected, the firmware detects it, the banner says motion wake
is active, and the unit still never wakes on movement — because there is nothing
alive on the other end of the wire to wake it.

So the accelerometer has to sit on a rail that stays up.

### The fix: one wire, no cutting

Move the breakout's 3 V feed off the switched STEMMA rail and onto the Feather's
always-on **3.3 V**:

1. At the **Feather end** of the STEMMA QT cable, extract the **red** pin from
   the connector shell with a pin-extraction tool. The other three stay put, so
   the connector still clicks in and I²C is untouched.
2. Solder that freed red wire into a **3.3V** header hole on the Feather.

One joint, fully reversible, and it leaves both STEMMA connectors intact. The
alternative — cutting the cable, or running a separate flying lead to the
breakout's `Vin` — works too but costs you the connector.

### And now the LED is on all the time

Permanent power means permanent power for everything on the breakout, including
the green **`On`** LED beside the STEMMA connector. It was previously invisible
because it died with the rail on every sleep.

| | Draw |
|---|---|
| LIS3DH, low-power mode at 10 Hz (datasheet Table 12) | **3 µA** |
| The LED indicating it | **~1–2 mA** |

That is on the order of 500× the sensor it advertises, and it runs 24/7. Left in
place it takes a 2000 mAh pack from years to roughly **two months** and undoes
the entire point of the INT wire.

**There is no firmware fix.** The LED is a discrete diode and resistor sitting
across the power rail on Adafruit's PCB. It is not connected to the LIS3DH — not
to a pin, not to a register. The accelerometer does not know it exists, so no
driver, register write, or configuration can turn it off. Nor is there a solder
jumper for it: the only jumper on this board is the `addr` pad on the underside,
which sets the I²C address (0x18 → 0x19) and must be left alone.

It has to come off physically.

### Remove the LED itself — not its series resistor

![Which part to remove](docs/figures/led-removal-target.png)

Verified method:

- Iron at **~400 °C**.
- Approach **from an angle** and push. The part shears off clean, in one go, with
  no damage to the pads.
- Point the tip away from the STEMMA connector body — the plastic will slump if
  you park heat next to it.

> **Take the LED, not the resistor.** The reasoning that says otherwise — that the
> resistor has no polarity and marginally more clearance — sounds good and cost a
> breakout. The resistor sits flush with small pads and no body to push against,
> and the `103` resistor array immediately beside it carries the I²C pull-ups plus
> the `CS` and `SDO` bias. Damage that and the board stops enumerating entirely.
> The LED is a taller part with something to push, which is what makes it come off
> cleanly. Removing either one opens the same circuit, so there is no upside to
> the harder target.

If you do damage the `103` array, the board is usually recoverable without fine
soldering: `CS` → `3Vo` restores I²C mode, `SDO` → `GND` restores address 0x18,
and both are header through-holes. Try `LIS3DH_ADDR 0x19` first — it costs
nothing and tells you whether only the SDO bias was lost.

### The side effect nobody warns you about

Always-on power means the accelerometer no longer resets when the ESP32 does.
That sounds harmless and is not, because **I²C has no reset line.** A slave caught
halfway through clocking out a byte when the master disappears just stays there,
holding SDA low, waiting for clocks that never come. A master needs a high SDA to
issue a START, so the whole bus is dead — every address, including healthy ones.

The master disappearing mid-byte is not exotic. It is what a firmware upload, an
OTA update, a watchdog reset and a crash all look like from the sensor's side.

This was always true. It never showed because the sensor lost power on every
sleep and every reset, and a power cycle was quietly fixing it several times an
hour. The rewire removes that accident, and the symptom is a perfect
impersonation of a hardware fault:

```
FATAL: no LIS3DH found at I2C address 0x18
```

on a unit that worked minutes earlier, after a flash that changed nothing near
I²C, clearing only when the battery is physically disconnected.

**The firmware now clocks the bus free at boot** — nine pulses on SCL with SDA
released, then a manual STOP, before `Wire.begin()`. See `src/sensing/i2cbus.h`. You will
occasionally see it work:

```
[i2c] bus was held low; 4 clocks, released
```

If you are ever stuck without that fix in place, the only manual remedy is to
remove power from the sensor: **unplug USB *and* the battery** for ten seconds.
Resetting the Feather alone will not do it, which is exactly what makes the fault
so convincing.

### Confirming it worked

Flash with the monitor attached. You want all three of these:

```
[accel] LIS3DH ready, +/-4g @ 50Hz
[power] motion wake active on GPIO1 (INT wire detected)
[power] wake #2 (motion)
```

The third line is the one that matters, and it only appears if you move the
sensor while it is asleep. `(timer)` on every wake means the INT path is still
not live. The breakout's green LED should be dark with the board powered.

Then shake it for a few seconds and watch `virtual t` in the sleep line:

```
[power] sleeping 900s (wake #32, virtual t=10s)
```

It should track real time — a dozen seconds of shaking advances it by about a
dozen seconds. If it climbs in 900 s steps per wake you are running firmware
from before the clock rework, and the health baselines built on it are worthless.

---

## Assembly

1. Plug the STEMMA QT cable between the Feather and the LIS3DH. That is the
   entire I²C wiring — no breadboard, no jumpers, no polarity to get wrong.
2. Plug the LiPo into the Feather's JST-PH port.
3. Plug in USB-C, flash, unplug.
4. Magnet or tape the assembly to the machine's **side panel, upper third**.

Steps 1–4 give you a working unit on timer polling, at about 5 months a charge.

For the ~2.8 year figure, all three of the following are required — they are a
set, and doing one or two of them leaves you worse off than doing none. See
[Permanent sensor power](#permanent-sensor-power-and-the-led-that-comes-with-it)
for the detail and the photo.

| # | Modification | Without it |
|---|---|---|
| 1 | Solder LIS3DH **INT** → Feather **A0** | Timer polling only, ~5 months |
| 2 | Move the breakout's power feed to always-on **3.3 V** | INT wire is detected but never fires — the sensor is unpowered while asleep |
| 3 | Remove the breakout's green **`On`** LED | ~1–2 mA continuous, pack flat in ~2 months |

Config is already set for this board:

```c
#define PIN_SDA 19        // Feather C6 STEMMA QT
#define PIN_SCL 18
#define LIS3DH_ADDR 0x18  // Adafruit breakout leaves SDO open
#define PIN_LED 15
#define LED_ACTIVE_LOW 0
#define POWER_MODE 1      // battery
#define MOTION_WAKE_PIN 1 // A0 on this board. Safe with or without the wire
```

Build with:

```bash
pio run -e feather_c6 -t upload -t monitor
```

---

## Toolchain gotcha you will otherwise lose an evening to

The **official** PlatformIO ESP32 platform (`platformio/platform-espressif32`,
latest 6.9.0) is pinned to Arduino-ESP32 core **2.0.17, which has no ESP32-C6
support at all**. Building a C6 target against it fails with confusing errors
about missing board variants, and the obvious fix — bumping the version — does
not exist because PlatformIO indicated they would not add core 3.x support.

The community maintains the **pioarduino** fork, which tracks Arduino-ESP32 3.x
and supports C6, C5, H2 and P4. `platformio.ini` already points at it:

```ini
platform = https://github.com/pioarduino/platform-espressif32/releases/download/54.03.21/platform-espressif32.zip
```

That GitHub URL instead of a version number is correct and intentional. If you
are using the Arduino IDE instead, the official ESP32 board package 3.x supports
C6 directly and this does not apply.

---

## Battery life

Computed from a current budget, not guessed. Assumes 750 ms sampling per wake,
15 s while running, and WiFi brought up only to report. Idle interval is 120 s
without the INT wire and `IDLE_INTERVAL_MOTION_WAKE_SEC` (900 s) with it.

> **These are projections, not measurements, and they have never been checked
> against hardware.** A current budget is still a model: it assumes an active
> current and a sample duration that nobody has put a meter on. Treat the
> multiples as more trustworthy than the absolute years.
>
> They were also wrong for a while in a way arithmetic could not catch. Until
> the idle interval was made conditional on the wire, a wired unit still woke
> every 120 s *and* on motion — so the motion-wake column described behaviour
> the firmware did not have, and the wire bought latency but no battery life.
> Fixed; see `IDLE_INTERVAL_MOTION_WAKE_SEC` in `config.h`.
>
> Phase 0 is where these get validated. Both units report battery on a 12-hour
> heartbeat, so a few weeks of discharge curve will say whether the model holds.
> If a unit is not tracking its predicted budget, the model is wrong somewhere
> and worth chasing before any of these numbers go on a product page.

**With motion wake (the soldered wire):**

| Loads/week | mAh/day | 2000 mAh | 1200 mAh | 500 mAh |
|---|---|---|---|---|
| 3 | 1.29 | **2.8 years** | 20 months | 8 months |
| 7 | 2.37 | 18 months | 11 months | 4.5 months |
| 14 | 4.25 | 10 months | 6 months | 2.5 months |

**Timer polling only (no soldering):**

| Loads/week | mAh/day | 2000 mAh | 1200 mAh | 500 mAh |
|---|---|---|---|---|
| 3 | 7.88 | **5.4 months** | 3.3 months | 1.4 months |
| 7 | 8.96 | 4.8 months | 2.9 months | 1.2 months |
| 14 | 10.85 | 3.9 months | 2.4 months | 1 month |

All figures derated to 65% of nameplate for self-discharge, cold basements,
WiFi retries and capacity fade. They are still estimates from a spreadsheet —
measure your own once it is running. The firmware reports battery percentage
from the MAX17048, so after a month you will have real data.

### Why the duty cycling is safe

Sampling every 15 seconds instead of continuously sounds like it should degrade
detection. It does not. `test/sim_detector.cpp` runs the same washer trace at
1, 5, 15, 30, 60, 120 and 300 second intervals and gets **exactly one cycle at
every one of them**, with latency degrading gracefully:

```
  wake every   finishes  latency
  1            1         +0s
  15           1         +0s
  60           1         +30s
  120          1         +30s
  300          1         +510s
```

At the recommended 15 s running interval there is no latency penalty at all.

---

## Running it on USB instead, or on both

The same unit does both. The Feather powers itself from USB when plugged in and
charges the battery at the same time, so the battery becomes a UPS: unplug it,
move it, plug it back in, nothing is interrupted.

**Leaving USB connected permanently is fine.** The charger is a proper constant
current / constant voltage circuit that terminates when the cell is full — it
does not keep pushing current into a charged battery, so there is no overcharge
risk. Adafruit even provides a "charger disable" solder jumper on the underside
for people running non-rechargeable packs.

The one real effect is slow: lithium cells age faster held at 100% charge,
especially somewhere warm, so a permanently floated battery will lose capacity
over a couple of years more quickly than one that gets cycled. This matters not
at all if you are on USB anyway — you would only notice on the day you unplug it
and discover the runtime is 80% of new. If a unit is going to live on USB
forever, you can simply leave the battery out.

You do **not** need to reflash when moving between the two. With
`USB_AUTODETECT 1` the firmware infers external power from the fuel gauge's
charge direction and polls every 5 seconds while plugged in, dropping back to
the battery intervals when unplugged. Its blind spot is a full battery on USB,
which charges at roughly zero and looks like sitting idle, so the last confident
reading is retained. Worst case is a slightly conservative poll interval, never
a missed load.

**One thing you should change deliberately:** `POWER_MODE`. Leave it at `1` for
normal use in either case. Set it to `0` only while doing calibration or the
head-to-head benchmark, because mains mode streams vibration at 1 Hz, which is
what `replay.cpp` and the Home Assistant comparison chart need. Do not deploy on
battery with `POWER_MODE 0` — continuous sampling with WiFi associated flattens
a 2000 mAh pack in about a day.

## Laundromats and apartment laundry rooms

No outlet needed — the unit is fully battery-only. But a commercial site is a
materially different deployment from a home, and the difference is duty cycle,
not power. A home machine runs 3 loads a week. A laundromat machine runs 10 to
40 loads a *day*, so the sensor spends most of its life in the expensive RUNNING
state instead of cheap idle.

Set `DUTY_PROFILE 1` in `config.h`. That drops the running poll to 30 s and the
sample burst to 400 ms, which costs nothing measurable — 30 s intervals show
zero extra latency in `test/sim_detector.cpp` — and roughly triples runtime.

**Runtime at commercial volumes** (motion wake on, 65% derating):

| Loads/day/machine | Profile | 2000 mAh | 6600 mAh |
|---|---|---|---|
| 10 | home defaults | 2.2 months | 7.3 months |
| 10 | `DUTY_PROFILE 1` | 5.2 months | **17 months** |
| 20 | home defaults | 1.1 months | 3.7 months |
| 20 | `DUTY_PROFILE 1` | 2.7 months | **8.8 months** |
| 40 | `DUTY_PROFILE 1` | 1.4 months | 4.5 months |

For a commercial pilot use the [6600 mAh pack (PID 353, ~$29)](https://www.adafruit.com/product/353)
and budget an annual battery swap folded into other maintenance. Monthly swaps
across 30 machines is not a business, it is a chore.

### The bigger blocker is probably not power

Before worrying about outlets, ask about **WiFi**. Laundromats frequently have
none, or a captive-portal guest network, or a consumer router at the far end of a
concrete building. Thirty sensors on that will not work.

This is where the ESP32-C6's 802.15.4 radio earns its place in the parts list.
Rather than 30 devices fighting for WiFi, run them on **Thread or Zigbee** to a
single gateway you install and control, with one uplink (the owner's DSL, or an
LTE modem you supply). It is also cheaper per report: an 802.15.4 transmission
costs roughly 15 mA for a fraction of a second, against ~120 mA for several
seconds to associate WiFi and complete a TLS handshake. That is the third row of
the table above, worth about another 50% runtime.

That path is not implemented here — the current firmware is WiFi and MQTT — but
it is why this board rather than a WiFi-only one.

### Also ask about power anyway

Commercial machines are usually hardwired, but laundromats generally do have
outlets for card readers, vending machines, signage and lighting. If mains is
reachable, take it: `USB_AUTODETECT` means a plugged-in unit needs no reflash and
the battery becomes a UPS across power cuts. Mixed deployments are fine.

### Turn off the per-load notifications

An owner with 60 machines does not want 60 "load is done" pushes a day. Choosing
**"Many loads a day (laundromat)"** in the setup portal switches finish alerts and
pickup reminders **off by default**, and leaves fault warnings **on**. That is the
whole commercial value: *machine 12 needs attention*, not *machine 12 finished*.

| | Home | Laundromat |
|---|---|---|
| Load finished | push | **silent** |
| Left sitting in the machine | push | **silent** |
| Machine may need attention | push | push |
| Sensor battery low | push | push |

That last row is grouped with fault warnings rather than given its own switch, and
it stays on for commercial sites deliberately. **A flat battery is the only failure
in this firmware that is silent by construction.** Everything else announces
itself — WiFi retries and logs, a bad update rolls back, an unsigned image is
refused — but a dead sensor and an idle machine produce identical output: nothing.
An owner who has silenced cycle alerts still needs to know a unit has stopped
working, or they simply stop hearing from machine 12 and never find out why.

Two stages, at 20% and 10%. Each fires once and latches until the cell is charged
back above 50%, because a fuel gauge wobbles a point or two under a WiFi transmit
and an unlatched check would notify on every wake — a warning about a flat battery,
powered by the battery it is warning about. `test/test_battery.cpp` covers that with
92 assertions, most of them about *not* sending.

Each is an independent checkbox, so a single machine can opt back in if you want
one watched closely.

**Machine status is still published to MQTT either way.** Turning off the pushes
does not turn off the data — the owner's "which machines are in use" dashboard,
and the per-cycle records in `DATA.md`, are unaffected. Residents wanting to know
which machines are free is a status view, not a notification.

### Three site-specific risks to test for

- **Vibration crosstalk.** Commercial machines are bolted in rows, often on a
  shared plinth or slab. Vibration couples between them, and a sensor may
  register its neighbour. The adaptive threshold helps, but validate this early
  by running one machine with sensors on both it and the machine beside it.
- **Tampering and theft.** Sensors on public machines walk off. Plan on mounting
  inside the cabinet or behind a panel, which also removes the LiPo heat concern.
- **Hotter machines.** Commercial dryers run hotter than domestic ones, so the
  LiPo temperature caution below matters more, not less.

### The one big upside

Health monitoring needs 20 cycles of warm-up before it says anything. In a home
that is roughly seven weeks. At 15 loads a day it is **under two days**.

A laundromat is therefore not just a customer, it is the only realistic place to
validate the failure-detection claims in `HEALTH.md` — real failures happen
monthly across 30 machines rather than once every few years. That is the argument
for deploying a commercial pilot in exchange for the data — funded by you, with
the units staying yours. Not sold, not even at cost; see Phase 2 in `ROADMAP.md`.

## Two things to watch

**Heat.** LiPo cells should not be charged or operated hot, and a dryer cabinet
gets warm. Mount on the side panel and keep well away from the exhaust duct.
Put a thermometer where you plan to mount it and run a full hot load before you
commit — if it exceeds about 45 °C, move it lower on the chassis or run that
unit on USB instead. Do not mount a LiPo against the exhaust.

**The C6 has no native USB.** It has a USB-serial bridge for flashing and
console output, which is all this project needs, but it cannot enumerate as a
drive or HID device. If you were hoping for drag-and-drop firmware updates,
that is the S2/S3 family, not the C6.

---

## If you would rather have 5 GHz

The **ESP32-C5** is Espressif's dual-band WiFi 6 part (2.4 **and** 5 GHz), in
mass production, with the ESP32-C5-DevKitC-1 around $15 and boards from Waveshare
and Seeed available.

Only worth it if your laundry room has genuinely bad 2.4 GHz. Bear in mind 5 GHz
has *worse* wall penetration than 2.4 GHz, so for a basement it is often the
wrong direction. There is also no Feather-style C5 board with an integrated
charger and fuel gauge yet, so you would be building the battery circuit
yourself. `platformio.ini` has an `esp32c5` environment ready if you want it.

---

## Shopping list, copy-paste

### Per unit

```
Adafruit 5933  ESP32-C6 Feather - STEMMA QT      $14.95
Adafruit 2809  LIS3DH Triple-Axis Accelerometer  $ 4.95
Adafruit 4210  STEMMA QT cable 100mm             $ 0.95
Adafruit 2011  Lithium Ion Battery 2000mAh       $12.50
Adafruit 4993  Silicone USB-C dust covers        $ 1.50   (one pack covers both units)
                                          total  $33.35 per unit
```

**Order one spare 2809.** The LED removal is rework on a $5 board, and the first
attempt on this project destroyed one by going for the resistor instead of the
LED. A spare costs less than the shipping on a second order, and without it a
slipped iron stops the build for a week.

### Optional per-unit add-on: leak detection

```
Adafruit 4965  Simple Water Detection Sensor     $ 1.95
```

Digital output, goes high when water bridges the traces. Wire it to a **spare LP
GPIO (0-7)** and add that pin to the `ext1` wake bitmask alongside
`MOTION_WAKE_PIN` — `esp_sleep_enable_ext1_wakeup_io()` takes a mask, so one wake
source covers both. Water arrives, pin goes high, the unit wakes immediately and
alerts. No polling, no latency.

**Measure the quiescent draw before committing.** The sensor has to sit on the
always-on 3.3 V rail to be able to wake anything, so it costs current 24/7
against a ~20 uA sleep budget. This is the same shape of trap as the breakout's
indicator LED, which drew 500x the sensor it was indicating.

See `BUSINESS.md` §7c on why this may be the more compelling half of the product:
laundry notification is a convenience, a flood alarm is not.

### Deployment order — 6 units, 3 households

Current build-out. Four tester units go out **without** the INT wire, the 3.3 V
rewire or the LED removal: five months on a charge is ample for a trial, and each
rework is another chance to destroy a breakout. Keep the rework for the two units
where the battery claim is being validated.

| Household | Units | Notes |
|---|---|---|
| You | `f64a80` + `f55fa0` | Full rework. `f55fa0` needs a replacement 2809 — its original shorted 3Vo to GND during LED removal |
| Dusty | washer + dryer | Stock build, timer polling |
| Leny | washer + dryer | Stock build, timer polling |

**Ask both testers to record appliance make, model and loads per week** at
install. That feeds the duty profile in `settings.h`, and it is far easier to
capture then than to reconstruct later.

Two households of unfamiliar appliances is the cheapest available test of whether
the health baselines generalise — the assumption Phase 1 rests on.

### Combined order as placed

```
Adafruit 5933  ESP32-C6 Feather              x6    $ 89.70   4 drumwise + 2 home sensor nodes
Adafruit 2809  LIS3DH                        x7    $ 34.65   5 needed + 2 spare
Adafruit 4210  STEMMA QT cable 100mm         x8    $  7.60
Adafruit 2011  LiPo 2000mAh                  x4    $ 50.00
Adafruit 4885  SHT40 temp/humidity           x2    $ 11.90
Adafruit 4965  Water detection sensor        x1    $  1.95
Adafruit 4026  STEMMA Soil Sensor            x1    $  7.50
Adafruit 4424  JST PH -> JST SH cable        x1    $  0.95
                                                    $204.25  free shipping over $200
```

Batteries force UPS Ground (lithium cells cannot fly), so shipping is $18.69
unless the order clears the free-shipping threshold. **Do not source LiPos
elsewhere to dodge it** — JST-PH polarity is not standardised, and a reversed
pack destroys the board it is plugged into.

**The 4-pin maintenance connector: 2.0 mm JST-PH-compatible, 4P + 4R pair.**
Identified 28 Sep 2026, from a 640-piece assorted 2.0 mm connector kit. It had
previously existed only as measurements in `enclosure/dw-case.scad`.

It is a **CABLE-TO-CABLE pair, not a board header.** The kit's naming:

| Suffix | What it is | Terminals |
|---|---|---|
| `A` | right-angle PCB header | — |
| `W` | straight PCB header | — |
| **`P`** | **plug housing** | female crimps (250 in the kit) |
| **`R`** | **shrouded housing** | male crimps (150 in the kit) |

So `4P` and `4R` mate with each other. They are partners, not alternatives, which
matches the measured geometry: the 4P is the 8.70 x 4.05 female, the 4R is the
10.0 x 5.95 x 4.8 shroud that sits in the case wall.

Wire range **AWG 32-22 (0.03-0.34 mm²)**.

    4P plug housing   8.70 wide x 4.05 high  (height OVER THE LOCKING RIBS)
    4R shroud        10.0 x 5.95 x 4.8       (front section; rear 6.35 behind)
    wall aperture     9.20 x 4.55            (measured + 0.5 clearance each way)

> **SOURCING RISK, and it is not the one first assumed.** Genuine JST PH is a
> BOARD-to-wire series: PHR-xx housings mating with B4B/S4B PCB headers. A
> cable-mount male shrouded housing like the 4R is a kit-vendor convention, so
> "it's JST-PH, it's a commodity" is only half true — the 4P has a genuine
> equivalent and the 4R may not.
>
> The case aperture is cut for that 4R and is moulded into every case printed.
> **Buy spare 4R shrouds now, from this same kit or vendor, enough for all six
> units plus rework.** Clone housings also drift a couple of tenths between
> suppliers, which at a 0.40 mm retaining land is the difference between a press
> fit and a rattle.

**Soil sensor address conflict.** The 4026 is a seesaw board defaulting to
**I2C 0x36**, which is where the Feather's MAX17048 fuel gauge already lives.
Move it with the address jumpers on the back before wiring anything, and write
down which address you chose — nothing in the firmware will tell you.

**Take the 100 mm cable, not the 50 mm.** In the `ENCLOSURE.md` layout the Feather
stands ~15 mm above a sensor bonded to the floor, and 50 mm leaves the cable taut.
A taut cable is a second mechanical path from the board into the accelerometer and
can torque the breakout off its bond line. Same price.

### Not from Adafruit

```
Project box, 82 x 65 x 24 mm internal      see ENCLOSURE.md -- the width is load-bearing
Neodymium bars, 60 x 10 x 3 mm, x4/unit    Ni-plated. Four, not two -- see the shear table
Two-part epoxy                             LIS3DH and magnets to the floor
Foam tape or VHB                           LiPo to the lid. Never rigid adhesive on a pouch cell
M2.5 nylon F-F standoffs, 10 mm, x4/unit   Feather. Epoxy them down, do not screw
M2.5 x 6 mm nylon screws, x4/unit          through the mounting face
USB-C cable
JST-SH pin extraction tool                 to free the red wire for the 3.3V rewire
Soldering iron reaching 400 C              the LED removal needs the heat, not patience
```

### And the one that is not a part

```
ThirdReality vibration sensor              the Phase 0 benchmark
```

Easy to leave out of a parts order because it is not a component, and then Phase 0
stalls on a $20 item after the hardware is already built. `README.md` defines the
whole first phase as a head-to-head against it.

Sources:

- [Adafruit ESP32-C6 Feather product page](https://www.adafruit.com/product/5933) and [pinout guide](https://learn.adafruit.com/adafruit-esp32-c6-feather/pinouts)
- [Adafruit LIS3DH pinout guide](https://learn.adafruit.com/adafruit-lis3dh-triple-axis-accelerometer-breakout/pinouts) (I²C address behaviour)
- [pioarduino platform-espressif32](https://github.com/pioarduino/platform-espressif32) (C6 toolchain)
- [ESP32-C5 mass production and DevKitC-1](https://www.cnx-software.com/2025/04/30/esp32-c5-mass-production-esp32-c5-devkitc-1-board/)
