#ifndef SENSOR_H
#define SENSOR_H

#include "stm32f4xx_hal.h"

typedef enum {
  SENSOR_ERROR_NONE = 0,
  SENSOR_ERROR_INIT,
  SENSOR_ERROR_READ,
  SENSOR_ERROR_WRITE,
  SENSOR_ERROR_SCAN,
  SENSOR_ERROR_TIMEOUT
} SensorError_t;

typedef enum {
  SENSOR_LSM6DSO16IS = 0,
  SENSOR_LSM6DSV16X,
  SENSOR_COUNT /* number of sensors, always last */
} sensor_id_t;


SensorError_t sensor_init(I2C_HandleTypeDef *hi2c);
SensorError_t sensor_read(sensor_id_t sensor_id, uint8_t reg, uint8_t *data,
                          uint16_t length);
SensorError_t sensor_write(sensor_id_t sensor_id, uint8_t reg, uint8_t *data,
                           uint16_t length);
SensorError_t sensor_scan(void);
#endif // SENSOR_H