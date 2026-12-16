#include "sensor.h"

I2C_HandleTypeDef *sensor_i2c_handle = NULL;

SensorError_t sensor_init(I2C_HandleTypeDef *hi2c) {
  // Initialize the sensor with the provided I2C handle
  sensor_i2c_handle = hi2c;
  return SENSOR_ERROR_NONE;
}


