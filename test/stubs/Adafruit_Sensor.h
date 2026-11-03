#pragma once
#include <Arduino.h>
typedef struct { float x, y, z; } sensors_vec_t;
typedef struct {
  int version; int sensor_id; int type; int reserved0; uint32_t timestamp;
  union { float data[4]; sensors_vec_t acceleration; sensors_vec_t gyro;
          sensors_vec_t magnetic; float temperature; float voltage; };
} sensors_event_t;
class Adafruit_Sensor {
 public:
  virtual bool getEvent(sensors_event_t*) = 0;
  virtual ~Adafruit_Sensor() {}
};
