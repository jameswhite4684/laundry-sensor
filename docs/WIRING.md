# Wiring blueprint — one drumwise sensor

Pin map for the **Adafruit ESP32-C6 Feather (PID 5933)** build. The source of
truth for assignments is `src/core/config.h`; this file reads from it. Companion
to `PARTS.md` (what to buy), `CABLES.md` (harness cut lengths), `ENCLOSURE.md`
(geometry). Board pinout confirmed against Adafruit's published pinout, Dec 2026.

## Buses & power

- **I2C** — `SDA = GPIO19`, `SCL = GPIO18`; also on the STEMMA QT port. Addresses
  in use: **0x18** LIS3DH accelerometer, **0x36** MAX17048 fuel gauge (onboard).
  Every other I2C address is free.
- **STEMMA QT power gate** — `GPIO20` (`QT_RAIL_ENABLE`). **Off (`=0`) in this
  build**: the accelerometer is fed from always-on 3.3 V via board mod 2, not the
  switched QT rail. See the power caveat under *Expansion* before chaining a new
  QT device.
- **Battery** — LiPo on the JST-PH 2.0 `BAT` jack; charge over USB-C.
- **Charger disable** — a cuttable solder trace on the Feather underside, **no
  GPIO**. Firmware can warn on charge temperature but cannot cut the charger.
- **No VBUS-sense pin** to an ADC; external power is inferred from fuel-gauge
  charge rate (see `docs/power-source-and-mode-spec.md`).

## Pin map

Legend — **USED**: assigned by this build · *strap*: strapping pin, must sit at
its default level at reset (avoid for anything driven at boot) · **LP**:
low-power/RTC range GPIO0-7, can wake from deep sleep · **ADC**: analog-capable.

| Silk | GPIO | ADC | LP | strap | Status / function |
|---|---|---|---|---|---|
| A0  | 1  | Y | Y |      | **USED** — LIS3DH INT -> motion wake (soldered wire) |
| A1  | 4  | Y | Y | strap | free |
| A2  | 6  | Y | Y |      | free (shares GPIO6 net with IO6) |
| A3  | 5  | Y | Y | strap | free (shares GPIO5 net with IO5) |
| A4  | 3  | Y | Y |      | free |
| A5  | 2  | Y | Y |      | free |
| SCK | 21 | - | - |      | free (SPI CLK) |
| MO  | 22 | - | - |      | free (SPI MOSI) |
| MI  | 23 | - | - |      | free (SPI MISO) |
| RX  | 17 | - | - |      | free (UART0 RX) |
| TX  | 16 | - | - |      | free (UART0 TX) |
| IO0 | 0  | - | Y |      | free (LP; also HW SPI CS) |
| IO7 | 7  | - | Y |      | free (LP; JTAG TDO) |
| IO8 | 8  | - | - | strap | free |
| IO9 | 9  | - | - | strap | **USED** — BOOT button -> maintenance / factory reset (NeoPixel shares this pin; unused here) |
| 14  | 14 | - | - |      | free |
| 15  | 15 | - | - | strap | **USED** — onboard red LED (`PIN_LED`, active HIGH) |
| SCL | 18 | - | - |      | **USED** — I2C clock (+ QT) |
| SDA | 19 | - | - |      | **USED** — I2C data (+ QT) |
| --  | 20 | - | - |      | **USED** — QT / NeoPixel power gate (no header pin) |

**Used GPIOs: 1, 9, 15, 18, 19, 20.** Everything else on the header is free.
(GPIO5 and GPIO6 each appear on two header pins — same electrical net.)

## Connectors (one unit)

| Connector | Type | Carries | Where |
|---|---|---|---|
| STEMMA QT | JST-SH 1.0 4-pin | I2C (SDA/SCL/3V3/GND) to LIS3DH | bottom half |
| INT wire | 1 soldered wire | LIS3DH INT -> A0 (GPIO1) | bottom half |
| Battery | JST-PH 2.0 2-pin | LiPo +/- | lid -> bottom (only cable crossing the joint) |
| Leak pigtail | XH-3 (3x26 AWG) | leak signal / power / GND -> header | bottom half; **leak GPIO still unpicked** |
| USB-C | - | 5 V flash + charge | USB end |

Three **interdependent** board mods (full procedure in `PARTS.md`): (1) INT wire
to A0, (2) QT red conductor moved to always-on 3.3 V, (3) LIS3DH breakout's `On`
LED removed. All three or none — a subset gives a unit that reports motion-wake
active but never wakes, or drains a 2000 mAh pack in ~2 months.

## Expansion — wiring additional sensors / connectors

**Easiest: more I2C on the STEMMA QT chain.** Daisy-chain from the LIS3DH
breakout's second QT port — no soldering, just a QT cable. Any address except
0x18 / 0x36 (e.g. an SHT4x temp/humidity at 0x44). **Battery caveat:** because
the QT red line is tied to always-on 3.3 V here (mod 2), a chained device is
*always powered* and adds idle draw — fine on a mains/mode-0 unit, a real cost on
battery. On a mains unit you can re-enable `QT_RAIL_ENABLE` and feed the switched
rail instead.

**Must wake the unit from deep sleep -> needs an LP pin (GPIO0-7).** Free LP
pins: **GPIO0, A5 (2), A4 (3), A2 (6), IO7 (7)**; LP-but-strapping GPIO4/5 only if
the sensor leaves them at their reset level. GPIO1 is taken by the accel INT.

**Analog sensor (e.g. resistive water/leak) -> needs an ADC pin.** Free ADC +
LP + non-strapping: **A5 (GPIO2), A4 (GPIO3), A2 (GPIO6)**. (A1/A3 are ADC but
strapping.)

**Leak sensor (planned, cable A):** `CABLES.md` requires an LP pin 0-7, not
GPIO1. Best pick: **A4 (GPIO3)** or **A5 (GPIO2)** — LP, ADC, non-strapping, near
the header's analog end for the shortest pigtail.

**External maintenance trigger (planned):** a signal that forces a bonded
wall-mounted unit into maintenance mode without the internal BOOT button — any
free digital GPIO; a plain momentary-to-GND input with an internal pull-up.

**Digital-only, no wake/analog:** SCK/MO/MI (21/22/23), RX/TX (16/17), GPIO14,
IO0, IO7, IO8.

**Avoid driving at boot:** strapping pins **GPIO4, 5, 8, 9, 15**.

## Overview

```
                +----------------------------------+
      USB-C ----| USB              ESP32-C6        |
   LiPo -JST----| BAT              Feather 5933    |
                |                                  |
   I2C bus -----| SDA(19) SCL(18) --- STEMMA QT ---|---> LIS3DH 0x18 ---+
   (+ onboard   |                                  |                    | chain
    MAX17048    | A0(1) <-- soldered INT wire -----|--------------------+ more
    0x36)       |                                  |                      I2C
   BOOT/maint --| IO9(9)                           |                      here
   leak sig ----| A4(3) or A5(2) <-- XH-3 pigtail -|---> leak sensor (floor)
                |                                  |
   free: A1 A2 A3 SCK MO MI RX TX 14 IO0 IO7 IO8   |
                +----------------------------------+
```

> Provisional items to confirm on a physical board (from `CABLES.md`): JST-PH and
> STEMMA QT socket positions, and the final leak-sensor GPIO. Update this file
> when the leak pin is picked.
