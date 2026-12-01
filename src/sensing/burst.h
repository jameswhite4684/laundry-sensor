// burst.h - High-rate accelerometer capture via the LIS3DH hardware FIFO.
//
// Cycle detection is happy at 50 Hz. Mechanical diagnosis is not: bearing and
// roller defect frequencies live between roughly 90 and 300 Hz, so we need to
// sample at over 600 Hz to see them without aliasing.
//
// WHY THE FIFO AND NOT JUST FASTER POLLING
// ----------------------------------------
// At 1344 Hz the sample interval is 744 us. A single I2C read of one sample
// costs 200-300 us, so polling would work only barely, and any WiFi or MQTT
// interrupt would introduce timing jitter. Jitter is poison for an FFT: it
// smears real peaks and invents fake ones, and it does so silently.
//
// The LIS3DH has a 32-sample hardware FIFO. It timestamps nothing, but it does
// sample at an exact hardware-clocked rate, so we can read 32 samples at a time
// whenever we get around to it and the spacing within the burst stays perfect.
//
// The Adafruit library does not expose the FIFO, so this talks to the registers
// directly. It also avoids that library's confusingly-named data rate constant:
// ODR code 0b1001 is 5.376 kHz in low-power mode but 1.344 kHz in
// high-resolution mode, and we want the latter.

#pragma once

#include <Arduino.h>
#include <Wire.h>

namespace laundry {

// LIS3DH register map (subset)
static const uint8_t LIS_CTRL_REG1 = 0x20;
static const uint8_t LIS_CTRL_REG4 = 0x23;
static const uint8_t LIS_CTRL_REG5 = 0x24;
static const uint8_t LIS_OUT_X_L = 0x28;
static const uint8_t LIS_FIFO_CTRL_REG = 0x2E;
static const uint8_t LIS_FIFO_SRC_REG = 0x2F;

// ODR = 0b1001 with LPen = 0 -> 1344 Hz in high-resolution mode.
static const uint8_t LIS_ODR_1344_HR = 0x90;
static const float BURST_SAMPLE_RATE_HZ = 1344.0f;

// +/-4g, high resolution (12-bit, left justified) => 2 mg per digit.
static const float LIS_MG_PER_DIGIT_4G = 2.0f;
static const float G_TO_MS2 = 9.80665f;

class BurstCapture {
 public:
  explicit BurstCapture(uint8_t address) : addr_(address) {}

  void setAddr(uint8_t address) { addr_ = address; }

  // Capture `n` samples of vibration magnitude (m/s^2) at 1344 Hz.
  //
  // Returns the number of samples actually written. Restores the previous data
  // rate before returning, so normal cycle detection resumes unaffected.
  //
  // Blocks for roughly n / 1344 seconds -- 0.76 s for 1024 samples. That is
  // acceptable because it runs while the machine is loudly running, where a few
  // dropped 50 Hz windows cannot change the cycle-detection outcome.
  uint16_t capture(float* out, uint16_t n) {
    const uint8_t savedCtrl1 = read8(LIS_CTRL_REG1);
    const uint8_t savedCtrl5 = read8(LIS_CTRL_REG5);

    // High resolution on, +/-4g, block data update on.
    write8(LIS_CTRL_REG4, 0x98);
    // All three axes on at 1344 Hz.
    write8(LIS_CTRL_REG1, LIS_ODR_1344_HR | 0x07);
    // Enable the FIFO, then put it in Stream mode (FM = 0b10).
    write8(LIS_CTRL_REG5, savedCtrl5 | 0x40);
    write8(LIS_FIFO_CTRL_REG, 0x80);

    // Let the new rate settle and the FIFO begin filling.
    delay(5);
    // Discard whatever was captured during the rate change.
    flushFifo();

    uint16_t got = 0;
    const uint32_t deadline = millis() + (uint32_t)(n * 1000UL / 1344UL) + 250UL;

    while (got < n && millis() < deadline) {
      const uint8_t src = read8(LIS_FIFO_SRC_REG);
      uint8_t available = src & 0x1F;
      if (src & 0x40) available = 32;  // overrun, FIFO is full

      if (available == 0) {
        delayMicroseconds(500);
        continue;
      }
      for (uint8_t i = 0; i < available && got < n; ++i) {
        int16_t x, y, z;
        if (!readSample(x, y, z)) break;
        const float k = LIS_MG_PER_DIGIT_4G * 0.001f * G_TO_MS2;
        const float fx = (x >> 4) * k;
        const float fy = (y >> 4) * k;
        const float fz = (z >> 4) * k;
        // Magnitude keeps the result independent of how the board is stuck on.
        out[got++] = sqrtf(fx * fx + fy * fy + fz * fz);
      }
    }

    // Restore: FIFO off, bypass mode, previous data rate.
    write8(LIS_FIFO_CTRL_REG, 0x00);
    write8(LIS_CTRL_REG5, savedCtrl5 & ~0x40);
    write8(LIS_CTRL_REG1, savedCtrl1);
    delay(5);

    return got;
  }

 private:
  uint8_t addr_;

  void write8(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr_);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
  }

  // Full STOP between the address write and the read, NOT a repeated start.
  //
  // endTransmission(false) is legal I2C and the LIS3DH is perfectly happy with
  // it, but the Arduino-ESP32 3.x i2c-ng driver is not, and reports the failure
  // as ESP_ERR_INVALID_STATE. The same change was already made to readReg() in
  // power.h; these two call sites were the last ones left.
  //
  // Changed pre-emptively rather than to fix an observed fault. The
  // ESP_ERR_INVALID_STATE line that appears on every boot turned out to be the
  // MAX17048 soft reset NACK -- documented as expected in README.md -- not this.
  // Worth not re-litigating: an evening was lost to reading that line as the
  // cause of a motion-wake failure it had nothing to do with.
  uint8_t read8(uint8_t reg) {
    Wire.beginTransmission(addr_);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return 0;
    if (Wire.requestFrom(addr_, (uint8_t)1) != 1) return 0;
    return Wire.read();
  }

  // Auto-increment requires the MSB of the sub-address to be set.
  //
  // Full STOP rather than a repeated start, for the reason spelled out on
  // read8() above. This one runs 1024 times per burst, so it was by far the
  // largest source of the ESP_ERR_INVALID_STATE that poisoned the rest of boot.
  bool readSample(int16_t& x, int16_t& y, int16_t& z) {
    Wire.beginTransmission(addr_);
    Wire.write(LIS_OUT_X_L | 0x80);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(addr_, (uint8_t)6) != 6) return false;
    const uint8_t xl = Wire.read(), xh = Wire.read();
    const uint8_t yl = Wire.read(), yh = Wire.read();
    const uint8_t zl = Wire.read(), zh = Wire.read();
    x = (int16_t)((uint16_t)xh << 8 | xl);
    y = (int16_t)((uint16_t)yh << 8 | yl);
    z = (int16_t)((uint16_t)zh << 8 | zl);
    return true;
  }

  void flushFifo() {
    for (uint8_t i = 0; i < 34; ++i) {
      if ((read8(LIS_FIFO_SRC_REG) & 0x1F) == 0) break;
      int16_t x, y, z;
      if (!readSample(x, y, z)) break;
    }
  }
};

}  // namespace laundry
