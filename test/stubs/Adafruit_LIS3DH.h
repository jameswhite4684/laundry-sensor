#pragma once
#include <Adafruit_Sensor.h>
#include <Arduino.h>
#include <Wire.h>
typedef enum { LIS3DH_RANGE_2_G = 0, LIS3DH_RANGE_4_G = 1,
               LIS3DH_RANGE_8_G = 2, LIS3DH_RANGE_16_G = 3 } lis3dh_range_t;
typedef enum { LIS3DH_DATARATE_1_HZ = 1, LIS3DH_DATARATE_10_HZ = 2,
               LIS3DH_DATARATE_25_HZ = 3, LIS3DH_DATARATE_50_HZ = 4,
               LIS3DH_DATARATE_100_HZ = 5, LIS3DH_DATARATE_200_HZ = 6,
               LIS3DH_DATARATE_400_HZ = 7, LIS3DH_DATARATE_POWERDOWN = 0,
               LIS3DH_DATARATE_LOWPOWER_1K6HZ = 8,
               LIS3DH_DATARATE_LOWPOWER_5KHZ = 9 } lis3dh_dataRate_t;
typedef enum { LIS3DH_MODE_NORMAL = 0, LIS3DH_MODE_LOW_POWER = 1,
               LIS3DH_MODE_HIGH_RESOLUTION = 2 } lis3dh_mode_t;
#define LIS3DH_REG_CTRL1 0x20
#define LIS3DH_REG_CTRL3 0x22
#define LIS3DH_REG_CTRL5 0x24
#define LIS3DH_REG_INT1THS 0x32
#define LIS3DH_REG_INT1DUR 0x33
#define LIS3DH_REG_INT1CFG 0x30
#define LIS3DH_REG_INT1SRC 0x31
class Adafruit_LIS3DH : public Adafruit_Sensor {
 public:
  Adafruit_LIS3DH(TwoWire* = &Wire) {}
  bool begin(uint8_t = 0x18, uint8_t = 0) { return true; }
  void setRange(lis3dh_range_t) {}
  lis3dh_range_t getRange() { return LIS3DH_RANGE_4_G; }
  void setDataRate(lis3dh_dataRate_t) {}
  lis3dh_dataRate_t getDataRate() { return LIS3DH_DATARATE_50_HZ; }
  void setPerformanceMode(lis3dh_mode_t) {}
  void read() {}
  bool getEvent(sensors_event_t*) override { return true; }
  void getSensor(void*) {}
  void writeRegister8(uint8_t, uint8_t) {}
  uint8_t readRegister8(uint8_t) { return 0; }
  void setClick(uint8_t, uint8_t, uint8_t = 10, uint8_t = 20, uint8_t = 255) {}
  uint8_t getClick() { return 0; }
  int16_t x, y, z;
  float x_g, y_g, z_g;
};
