// i2cbus.h - Freeing an I2C bus that a slave is holding hostage.
//
// WHY THIS EXISTS
// ---------------
// I2C has no reset line. A slave that is halfway through clocking out a byte
// when the master vanishes just... stays there. It holds SDA low waiting for the
// clocks that will finish the byte, and because a master needs a HIGH SDA to
// generate a START condition, the entire bus is now unusable. Every address
// fails, including addresses belonging to devices that are perfectly healthy.
//
// The master vanishing mid-byte is not exotic. It is what happens on every
// firmware upload, every OTA update, every watchdog reset and every crash.
//
// WHY IT DID NOT MATTER UNTIL NOW
// -------------------------------
// The LIS3DH used to be fed from the Feather's switched STEMMA QT rail, so it
// lost power on every deep sleep and every reset and came back with its state
// machine reset. The bug was there the whole time; a power cycle was silently
// papering over it several times an hour.
//
// Moving the sensor to always-on 3.3 V -- which motion wake REQUIRES, since a
// sensor with no power cannot raise an interrupt -- removed that accident. The
// symptom appeared immediately and looked exactly like a hardware fault:
//
//   FATAL: no LIS3DH found at I2C address 0x18
//
// after a flash that changed nothing near I2C, on a unit that had been working
// minutes earlier, and it cleared only when the battery was physically
// disconnected. In the field that is a unit that a firmware update bricked until
// somebody opens the enclosure.
//
// THE RECOVERY
// ------------
// Pulse SCL up to nine times with SDA released. Nine is not arbitrary: eight
// walks the slave past the end of the byte it thinks it is sending, and the
// ninth covers the ACK bit it is waiting to see. Then issue a STOP by hand so
// the slave's state machine ends the transfer rather than sitting halfway
// through the next one.
//
// Both lines are driven ONLY low and otherwise released to the pull-ups, which
// is how open-drain works. Driving an I2C line high risks a short against a
// device holding it low.

#pragma once

#include <Arduino.h>
#include <Wire.h>  // readReg/configureForSampling, moved here 1 Nov 2026

#include <stdint.h>

namespace laundry {

struct I2cRecovery {
  bool wasStuck;    // SDA was being held low before we did anything
  bool recovered;   // SDA is free now. Meaningless unless wasStuck.
  uint8_t pulses;   // How many clocks it took, for the log
};

// Release a line: high comes from the pull-ups, never from us.
inline void i2cRelease(int pin) { pinMode(pin, INPUT_PULLUP); }

// Drive a line low. Write BEFORE switching to OUTPUT: setting the direction
// first can briefly present whatever was left in the output register, and a
// glitch high on a bus another device is holding low is exactly what open-drain
// exists to avoid.
inline void i2cDriveLow(int pin) {
  digitalWrite(pin, LOW);
  pinMode(pin, OUTPUT);
}

// Call BEFORE Wire.begin(). Safe to call when nothing is wrong -- it costs a few
// microseconds and returns immediately with wasStuck = false.
//
// The ~5 us half-period below is about 100 kHz, deliberately slower than the
// 400 kHz the bus runs at afterwards. Recovery is a once-per-boot operation
// against a device in an unknown state; there is nothing to gain by hurrying it,
// and the internal pull-ups are weak (~45 kOhm) so the rising edges need time.
inline I2cRecovery i2cBusRecover(int sdaPin, int sclPin) {
  i2cRelease(sdaPin);
  i2cRelease(sclPin);
  delayMicroseconds(5);

  if (digitalRead(sdaPin) == HIGH) return I2cRecovery{false, true, 0};

  uint8_t pulses = 0;
  while (pulses < 9 && digitalRead(sdaPin) == LOW) {
    i2cDriveLow(sclPin);
    delayMicroseconds(5);
    i2cRelease(sclPin);
    delayMicroseconds(5);
    ++pulses;
  }

  const bool freed = digitalRead(sdaPin) == HIGH;

  // Manual STOP: SDA released from low to high while SCL is high. Without it a
  // slave can consider itself still addressed and swallow the next START.
  i2cDriveLow(sdaPin);
  delayMicroseconds(5);
  i2cRelease(sclPin);
  delayMicroseconds(5);
  i2cRelease(sdaPin);
  delayMicroseconds(5);

  return I2cRecovery{true, freed, pulses};
}


// ---------------------------------------------------------------------------
// LIS3DH register access and sampling configuration
// ---------------------------------------------------------------------------
//
// MOVED HERE FROM power.h ON 1 NOV 2026, because power.h is included only when
// POWER_MODE == 1 and these are needed in both modes. The mode-0 build had not
// been compiled since 28 Sep, so a call added on the 27th sat broken for five
// weeks and only surfaced when a mains build was next attempted.
//
// None of this is power management. It is I2C plumbing, and it belongs with the
// bus recovery code rather than behind a power-mode switch.

// Read one register. Uses a full stop between the address write and the read
// rather than a repeated start: the ESP32 Arduino 3.x i2c-ng driver is fussy
// about endTransmission(false), and the LIS3DH is perfectly happy with either.
inline uint8_t readReg(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return 0xFF;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return 0xFF;
  return Wire.available() ? Wire.read() : 0xFF;
}

// Soft-reboot the LIS3DH's digital block: CTRL_REG5 bit 7 (BOOT) reloads the
// internal trim registers from flash and resets the state machine.
//
// The documented recovery for a part that answers on I2C, accepts and verifies
// configuration, and produces no conversions -- which is precisely what DW-01
// did from 3 Oct 2026, with a solid 3.306 V on VIN and STATUS_REG reading 0x00.
//
// The chip is on always-on power and does NOT reset when the ESP32 does, so
// there was previously no way to clear a stuck state short of unplugging the
// battery. Everything else in this project can be power-cycled; this part
// cannot, which makes it the one piece of hardware that can stay broken across
// every reboot and every reflash. A week of silent non-detection is what that
// costs.
inline void accelReboot(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x24);  // CTRL_REG5
  Wire.write(0x80);  // BOOT
  Wire.endTransmission();
  delay(10);         // datasheet allows ~5 ms; be generous, it runs rarely
}

// Returns false if the sensor did not end up configured the way it was asked.
//
// WRITES ARE CHECKED AND READ BACK, because for a week they were neither.
//
// DW-01 ran from 3 to 10 Oct 2026 detecting nothing at all: every wake logged
// thr 0.080, the configured FLOOR, meaning the measured noise floor was zero,
// meaning the burst saw nothing plausible on any wake for seven days. The giveaway
// was in the boot line all along -- ctrl4=98. Bit 7 is BDU, the bit removed from
// thermalBegin() on 28 Sep after it froze the output registers. The LIS3DH runs
// on always-on power and does NOT reset when the ESP32 does, so it had been
// carrying that bit ever since, and the writes below that should have cleared it
// were not landing.
//
// Three writes, three ignored return codes, in a file whose own comment reads
// "CHECK THE RETURN VALUES. All of them" after the same mistake cost two
// evenings. The I2C driver reports ESP_ERR_INVALID_STATE when it is wedged, and
// there is a NACK on this bus at every boot from the fuel gauge.
//
// So: check every write, read the registers back, and say so loudly when the
// sensor is not in the state the detector assumes. A silent misconfiguration
// here produces a device that looks perfectly healthy and cannot detect
// anything.
// ---------------------------------------------------------------------------
// Sampling configuration -- THE ONE THE DETECTOR NEEDS
// ---------------------------------------------------------------------------
//
// configureMotionInterrupt() below sets the sensor up for SLEEP: 10 Hz,
// low-power (8-bit), and filtered data in the output registers. Those are the
// right settings for a chip whose only job is to notice movement and pull a pin.
// They are catastrophic for the chip whose job is to measure how hard a dryer is
// shaking, and nothing ever put it back.
//
// Found 27 Sep 2026 from a raw sample dump on DW-01:
//
//     [burst] 0..4  x=0.0000 y=0.3138 z=9.7282   dev=0.0000
//     [burst] 5..7  x=0.0000 y=0.3138 z=6.2763   dev=-3.44
//
// Two separate faults in those eight lines:
//
//   FDS (CTRL_REG2 bit 3) puts HIGH-PASS FILTERED data in the output registers,
//   and configureMotionInterrupt() deliberately resets that filter by reading
//   REFERENCE. So the burst sampled the filter's settling transient. It is
//   deterministic, which is why those figures repeated byte-for-byte across
//   different builds -- the clue that finally gave it away.
//
//   LOW-POWER MODE is 8-bit. At +/-4g that is 32 mg per count, or 0.3138 m/s^2 --
//   exactly the granularity visible above. The detector's run threshold is
//   0.080 m/s^2. The sensor could not resolve a quarter of one bit of it, so a
//   dryer producing tenths was quantised into invisibility.
//
// This predates everything else looked at today and is why a battery unit has
// never recorded a cycle. POWER_MODE 0 was affected too -- its 0.038 "idle RMS"
// was quantisation noise on filtered data, which is why the two modes could
// never be reconciled.

// Returns false if the sensor did not end up configured the way it was asked.
//
// WRITES ARE CHECKED AND READ BACK, because for a week they were neither.
//
// DW-01 ran from 3 to 10 Oct 2026 detecting nothing at all: every wake logged
// thr 0.080, the configured FLOOR, meaning the measured noise floor was zero,
// meaning the burst saw nothing plausible on any wake for seven days. The giveaway
// was in the boot line all along -- ctrl4=98. Bit 7 is BDU, the bit removed from
// thermalBegin() on 28 Sep after it froze the output registers. The LIS3DH runs
// on always-on power and does NOT reset when the ESP32 does, so it had been
// carrying that bit ever since, and the writes below that should have cleared it
// were not landing.
//
// Three writes, three ignored return codes, in a file whose own comment reads
// "CHECK THE RETURN VALUES. All of them" after the same mistake cost two
// evenings. The I2C driver reports ESP_ERR_INVALID_STATE when it is wedged, and
// there is a NACK on this bus at every boot from the fuel gauge.
//
// So: check every write, read the registers back, and say so loudly when the
// sensor is not in the state the detector assumes. A silent misconfiguration
// here produces a device that looks perfectly healthy and cannot detect
// anything.

inline bool configureForSampling(uint8_t addr) {
  bool allOk = true;
  auto w = [&](uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    if (Wire.endTransmission() != 0) {
      allOk = false;
      Serial.printf("[accel] WRITE FAILED reg %02X = %02X\n", reg, val);
    }
  };
  // SOFTWARE POWER-CYCLE FIRST: ODR to zero, then back up.
  //
  // This sensor has no other reset. DW-01 has the red QT conductor moved to
  // always-on 3.3 V so the part can hold the interrupt line through deep sleep,
  // and the unrecorded consequence is that it NEVER power-cycles -- not on
  // reset, not on reflash, not on sleep. Any register left wrong stays wrong
  // forever.
  //
  // DW-02, still on the switchable QT rail, loses power every sleep and comes
  // back at factory defaults every wake. On 10 Oct 2026 the two units ran the
  // same binary minutes apart: DW-02 read a clean 10.07 m/s^2, DW-01 read zero
  // on every axis. The firmware had been silently relying on a power cycle that
  // the battery-life mod removes.
  //
  // Dropping ODR to 0 puts the digital block in power-down, which is the closest
  // thing to a reset available over I2C.
  w(0x20, 0x00);
  delay(5);

  // FIFO BACK TO BYPASS. Default is 0x00; DW-01 was found at 0x80 -- STREAM
  // mode. Nothing in this project writes this register, but health.h captures
  // 1024-sample bursts at 1344 Hz through the FIFO and never restores bypass.
  // On a part that power-cycles that is harmless; on DW-01 it persisted, and a
  // stuck FIFO is the one anomaly left when every other register reads correct
  // and STATUS_REG still says no new data.
  w(0x2E, 0x00);  // FIFO_CTRL_REG: bypass
  w(0x24, 0x00);  // CTRL_REG5: FIFO_EN off, latch off.
                  // configureMotionInterrupt() re-arms the latch after the burst.

  w(0x20, 0x47);  // CTRL_REG1: 50 Hz, NORMAL mode (LPen=0), XYZ enabled
  w(0x23, 0x18);  // CTRL_REG4: +/-4g, HR=1 (12-bit, 2 mg/count), BDU CLEAR
  w(0x21, 0x00);  // CTRL_REG2: FDS off -- RAW acceleration in the outputs.
                  // The software high-pass in detector.h removes gravity, which
                  // is what it was written to do; the hardware filter here only
                  // ever existed to keep gravity from latching the interrupt.

  // Mode and rate changes need a conversion before the outputs mean anything,
  // and the datasheet says to discard the first samples after switching out of
  // low-power mode. Two periods at 50 Hz.
  delay(40);

  // READ BACK. A write that returned success into a driver that is not actually
  // talking to the part still leaves the part unconfigured.
  const uint8_t r1 = readReg(addr, 0x20);
  const uint8_t r4 = readReg(addr, 0x23);
  const uint8_t r2 = readReg(addr, 0x21);
  if (r1 != 0x47 || r4 != 0x18 || r2 != 0x00) {
    allOk = false;
    Serial.printf("[accel] CONFIG MISMATCH ctrl1=%02X(want 47) "
                  "ctrl4=%02X(want 18) ctrl2=%02X(want 00)\n", r1, r4, r2);
  }

  // CONFIGURED IS NOT THE SAME AS CONVERTING, and that distinction cost a week.
  //
  // STATUS_REG bit 3 (ZYXDA) says a new sample is available. Registers that
  // verify perfectly while this bit never sets is the exact failure DW-01 had:
  // the detector trusted a sensor that had stopped measuring, and reported a
  // perfectly still machine for seven days.
  //
  // Poll it for a few conversion periods before believing the part is working.
  // ASK FOR A SENSIBLE SAMPLE, NOT FOR A STATUS BIT.
  //
  // The first version of this polled STATUS_REG's ZYXDA bit, and passed while
  // the part was producing x=0 y=0 z=-0.0785 -- because readReg() returns 0xFF
  // on a failed read and 0xFF & 0x08 is true, so a dead bus reads as "data
  // ready". A health check that a broken device passes is worse than none: it
  // is what let this sit silently for a week.
  //
  // So read the outputs and check the magnitude. A sensor sitting anywhere on
  // earth measures one g. Anything far from that is not a reading, whatever the
  // status bits claim.
  bool converting = false;
  for (int i = 0; i < 10 && !converting; ++i) {
    const uint8_t xl = readReg(addr, 0x28), xh = readReg(addr, 0x29);
    const uint8_t yl = readReg(addr, 0x2A), yh = readReg(addr, 0x2B);
    const uint8_t zl = readReg(addr, 0x2C), zh = readReg(addr, 0x2D);
    // 12-bit left-justified in HR mode, 2 mg per count.
    const float x = ((int16_t)((uint16_t)xl | (xh << 8)) >> 4) * 0.002f;
    const float y = ((int16_t)((uint16_t)yl | (yh << 8)) >> 4) * 0.002f;
    const float z = ((int16_t)((uint16_t)zl | (zh << 8)) >> 4) * 0.002f;
    const float g = sqrtf(x * x + y * y + z * z);
    if (g > 0.6f && g < 1.6f) converting = true;
    else delay(10);
  }
  if (!converting) {
    allOk = false;
    // ctrl2 included because FDS (bit 3) routes high-pass filtered data to the
    // outputs, and filtered data at rest is ~0 on every axis -- indistinguishable
    // from a dead part unless you print this register.
    Serial.printf("[accel] NOT CONVERTING: status=%02X ctrl1=%02X ctrl2=%02X "
                  "ctrl4=%02X ctrl5=%02X fifo=%02X who=%02X\n",
                  readReg(addr, 0x27), readReg(addr, 0x20), readReg(addr, 0x21),
                  readReg(addr, 0x23), readReg(addr, 0x24), readReg(addr, 0x2E),
                  readReg(addr, 0x0F));  // WHO_AM_I: 0x33 on a live LIS3DH
  }
  return allOk;
}

}  // namespace laundry
