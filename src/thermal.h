// thermal.h - LIS3DH temperature channel, and an alarm that does not pretend.
//
// WHY THIS EXISTS
// ---------------
// ENCLOSURE.md, open item 1: this design puts a LiPo in a sealed box bonded to
// an appliance panel that gets warm, on a board that charges whenever USB is
// connected. Charging a LiPo above roughly 45 C is the actual hazard, and
// nothing gates it.
//
// WHAT THIS CAN AND CANNOT DO -- READ BEFORE TRUSTING IT
// -----------------------------------------------------
// It can SENSE. It cannot PREVENT. The charger-disable on this Feather is a
// solder jumper on the underside of the board; there is no GPIO. So nothing
// here is an interlock, and ENCLOSURE.md is right that an interlock which
// cannot interlock is worse than none.
//
// It is weaker than that again, and this is the part that decided the design:
//
//   THE LIS3DH TEMPERATURE CHANNEL IS NOT FACTORY-TRIMMED.
//
// The datasheet gives roughly one count per degree with an UNSPECIFIED offset.
// Two chips at the same temperature read different numbers, and the same chip
// gives no absolute value at all. It measures CHANGE. Anything in this file
// that looked like degrees Celsius would be fabricated, and a fabricated
// temperature attached to a fire-safety warning is worse than no warning --
// people act on numbers.
//
// So: counts, everywhere, named counts. The alarm says "much warmer than this
// unit has ever been", which is true and useful, and never "it is 48 C", which
// would not be.
//
// WHAT WOULD MAKE IT ABSOLUTE
// ---------------------------
// A calibrated sensor on the 4-pin connector's spare signals, or the one-time
// thermometer reading ENCLOSURE.md section 3 already calls for at the mounting
// spot. That measurement is what actually sizes this risk; this file only tells
// you when to go and take it.
//
// THE OPERATING RULE STILL BEATS THE CODE
// ---------------------------------------
// Do not charge a unit sitting on a hot appliance. Free, effective today, and
// not superseded by anything here.

#pragma once

// Talks to the LIS3DH over Wire directly, taking the address like burst.h does,
// rather than through Adafruit_LIS3DH. Two reasons, both discovered the hard
// way: the installed library version exposes no public register write, and
// power.h's readReg() lives inside #if MOTION_WAKE_PIN >= 0, so depending on it
// would silently break any build without the INT wire.
#include <Arduino.h>
#include <Wire.h>

#include "config.h"

namespace laundry {

// TEMP_CFG_REG. Both bits are required: ADC_EN powers the converter, TEMP_EN
// routes the internal sensor to ADC channel 3. Setting only TEMP_EN returns a
// plausible, constant, meaningless number -- which is the worst outcome for a
// value nobody can sanity-check by eye.
static const uint8_t LIS3DH_TEMP_CFG_REG = 0x1F;
static const uint8_t LIS3DH_TEMP_CFG_ENABLE = 0xC0;  // ADC_EN | TEMP_EN

// How many counts above the coldest-ever reading counts as "hot". Measured at
// roughly one count per degree (30 counts for a blow dryer, 28 Sep 2026), so
// this is about 25 C of rise over the coldest ambient the unit has seen.
//
// Sanity-check against the hazard: LiPo charging becomes risky above about 45 C.
// A laundry room that gets down to 18-20 C overnight puts the trigger at roughly
// 43-45 C, which is the right neighbourhood -- not by design, but worth knowing
// the arithmetic lands there.
//
// Deliberately coarse. The sensor is uncalibrated, the reference is a running
// minimum rather than a known temperature, and the cost of a false alarm on a
// fire-safety warning is that people stop reading them. A conservative
// threshold that fires rarely and means something beats a tight one that cries
// wolf about a sunny afternoon.
#ifndef THERMAL_RISE_ALARM_COUNTS
#define THERMAL_RISE_ALARM_COUNTS 25
#endif

// Re-arm hysteresis, so a reading hovering at the threshold cannot alternate
// alarm/clear on every wake and notify forever off the battery it is warning
// about. Same reasoning as the battery alert latches in power.h.
#ifndef THERMAL_CLEAR_COUNTS
#define THERMAL_CLEAR_COUNTS 18
#endif

// OUT_ADC3_L. Bit 7 of the register address requests auto-increment, which is
// what allows both halves to come back from one read.
static const uint8_t LIS3DH_OUT_ADC3_L = 0x2C;

// CTRL_REG4. READ ONLY -- kept for the boot diagnostic, which prints it so the
// accelerometer's range bits can be confirmed. Nothing in this file writes it;
// see thermalBegin() below for what happened the one time something did.
static const uint8_t LIS3DH_CTRL_REG4 = 0x23;

// DOES NOT TOUCH CTRL_REG4. It set the BDU bit there until 27 Sep 2026, and
// that was a mistake that cost an evening.
//
// The reasoning for BDU was sound in isolation: it holds a register pair still
// until both halves are read, protecting a slow value like temperature from
// tearing. What it ignored is that CTRL_REG4 is the ACCELEROMETER'S control
// register, and BDU governs the acceleration output registers too.
//
// With it set, DW-01's sample burst read this:
//
//     [burst] 0..4  x=0.3138 y=0.3138 z=9.7282   dev=0.0000
//     [burst] 5..7  x=0.0000 y=0.0000 z=6.2763   dev=-3.45
//
// x exactly equal to y to four decimals -- two independent axes do not do that
// -- and then the whole block latching to a second frozen value. The step
// between those two states produced an RMS of 2.43 where the real figure is
// about 0.04. The adaptive noise floor learned 2.43, the threshold became four
// times it, and no dryer could ever clear the bar.
//
// A temperature channel that is only logged and never alarmed on does not get
// to reconfigure the sensor the whole product depends on. Tearing on that value
// costs one odd row in a log. This cost every cycle the fleet would detect.
inline void thermalBegin(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(LIS3DH_TEMP_CFG_REG);
  Wire.write(LIS3DH_TEMP_CFG_ENABLE);
  Wire.endTransmission();

  // LET THE CONVERTER RUN BEFORE ANYONE READS IT.
  //
  // The ADC converts at the accelerometer's output data rate -- 50 Hz here, so
  // 20 ms per conversion -- and the output registers hold whatever was in them
  // until the first one completes. Reading microseconds after enabling returns
  // that stale content, which looks like a plausible temperature and is not one.
  //
  // This was measured, not assumed: four boots 53 seconds apart reported -7, -5,
  // -3 and -11 counts. An 8-count spread, with 8 "degrees" of swing in under a
  // minute, from a chip epoxied to a case sitting still on a desk.
  delay(60);  // three conversion periods, once per boot
}

// Raw counts from ADC channel 3. Returns INT16_MIN if the bus does not answer,
// so a failed read is distinguishable from a cold one -- a silent 0 would be
// taken as the coldest reading ever seen and would poison the reference.
//
// The ADC registers are LEFT-JUSTIFIED: in normal (10-bit) mode the value sits
// in the top bits of the 16-bit word, so it must be shifted down before it means
// anything. Unshifted it still moves in the right direction, 64x too large, and
// would "work" against a threshold badly enough to survive testing.
inline int16_t thermalReadOnce(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write((uint8_t)(LIS3DH_OUT_ADC3_L | 0x80));
  if (Wire.endTransmission() != 0) return INT16_MIN;
  if (Wire.requestFrom(addr, (uint8_t)2) != 2) return INT16_MIN;
  const uint8_t lo = Wire.read();
  const uint8_t hi = Wire.read();
  return (int16_t)((uint16_t)lo | ((uint16_t)hi << 8));
}

// The 10-bit interpretation: left-justified, so shift down to get counts.
inline int16_t thermalCountsFromRaw(int16_t raw16) { return (int16_t)(raw16 >> 6); }

// One register, for diagnostics. Returns 0xFF if the bus does not answer.
inline uint8_t thermalReadReg(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return 0xFF;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return 0xFF;
  return Wire.read();
}

// NEVER READ ONE HALF OF THE PAIR WHILE BDU IS SET.
//
// This function used to fetch OUT_ADC3_H on its own, and that is a trap I walked
// straight into. Block Data Update exists to hold a register pair still until
// BOTH halves have been read -- so reading only the high byte leaves the pair
// LOCKED, and every later read returns the same frozen content.
//
// On this board it is worse than a transient bug. The LIS3DH sits on always-on
// power and does NOT reset when the ESP32 does (see the i2cBusRecover note in
// main.cpp), so a lock taken on one boot survives every subsequent reset. That
// is consistent with what DW-01 logged on 27 Sep: a diagnostic reporting
// counts 13 alongside hi=-5, two numbers that cannot describe the same sample,
// from a register that had stopped updating.
//
// So the high byte is now extracted from the SAME two-byte read, and there is no
// path in this file that reads half a pair.
inline int8_t thermalHighByte(int16_t raw16) {
  return (int8_t)((uint16_t)raw16 >> 8);
}

// AVERAGED, because one sample of this channel is not a measurement.
//
// A 10-bit converter at roughly one count per degree has no headroom to spare,
// and the observed sample-to-sample scatter is several counts. Samples are
// spaced by more than one conversion period; reading faster than the ODR just
// returns the same register contents and averages nothing.
//
// Four samples over ~100 ms. Enough to pull the scatter down to a degree or two,
// cheap enough to run on every wake.
// MEASURED 28 Sep 2026, DW-01, and this settles the polarity and the scale.
//
//     room        hi=31   |  blow dryer   hi=1   |  cooled again   hi=31
//
// Two facts, both the opposite of what was assumed while the register was frozen
// behind BDU:
//
//   1. THE CHANNEL WORKS. It moved 30 counts and came back. The earlier verdict
//      of "does not respond to heat" was measured through the lock.
//
//   2. IT READS INVERTED. Hotter gives a LOWER number. Everything downstream --
//      a reference that is the coldest reading seen, an alarm on a RISE -- is
//      written for the opposite convention and could never have fired, however
//      hot the unit got. It would have looked installed and been incapable.
//
// So the sign is flipped HERE, once, at the boundary. Downstream code then means
// exactly what it says, and there is one place to be wrong instead of five.
//
// The returned value is -(high byte), so it is in DEGREES-ISH: the datasheet
// gives roughly 1 count per degree for the 8-bit temperature, and room
// temperature on this unit sits near -31. The >>6 form is not used because its
// low two bits come from OUT_ADC3_L and carry nothing for temperature -- it is
// the same number multiplied by four, with four times the false precision.
inline int16_t thermalReadCounts(uint8_t addr, int8_t* hiOut = nullptr) {
  int32_t sum = 0;
  int n = 0;
  int16_t last = 0;
  for (int i = 0; i < 4; ++i) {
    const int16_t s = thermalReadOnce(addr);
    if (s != INT16_MIN) {
      sum += thermalHighByte(s);
      last = s;
      ++n;
    }
    if (i < 3) delay(25);
  }
  if (!n) return INT16_MIN;
  // Raw, un-negated, for the diagnostic line -- so a reading printed here can
  // still be compared against a datasheet or a register dump.
  if (hiOut) *hiOut = thermalHighByte(last);
  return (int16_t)(-(sum / n));
}

// Feed a fresh reading into the running minimum. Returns the delta in counts
// above that reference, or 0 when no reference exists yet.
//
// The reference ratchets DOWN only. A unit first powered on beside a warm dryer
// starts with a pessimistic floor and quietly corrects itself the first time the
// room is cold -- which is the right direction to be wrong in, because it makes
// the alarm harder to trigger rather than easier.
inline int thermalUpdate(int16_t counts, bool& haveRef, int16_t& refCounts) {
  if (counts == INT16_MIN) return 0;  // bus error, not a reading

  if (!haveRef) {
    refCounts = counts;
    haveRef = true;
    return 0;
  }

  // THE FLOOR CREEPS DOWN BY ONE COUNT AT A TIME. This is a correction, and the
  // bug it fixes was mine.
  //
  // "Coldest reading ever seen" was described as being wrong in the safe
  // direction. Against a NOISY signal it is the opposite: a running minimum
  // walks down to the bottom of the noise band and stays there, because only the
  // low excursions are ever recorded. Every spurious low sample permanently
  // lowers the bar for the alarm, so the warning gets easier to trigger the
  // longer a unit runs -- which is precisely the false-alarm behaviour that
  // destroys trust in a safety message.
  //
  // Rate-limiting the descent to one count per wake makes a single bad sample
  // worth one count instead of all of them, while genuine cooling -- which lasts
  // across many wakes -- still pulls the reference down within a few hours.
  if (counts < refCounts) {
    --refCounts;
    return 0;
  }
  const int delta = (int)counts - (int)refCounts;
  return delta > 127 ? 127 : delta;  // clamped to the int8 the log stores
}

}  // namespace laundry
