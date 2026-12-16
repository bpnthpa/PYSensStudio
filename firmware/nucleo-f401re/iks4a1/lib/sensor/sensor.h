#ifndef SENSOR_H
#define SENSOR_H

#include "stm32f4xx_hal.h"


typedef enum {
    SENSOR_ERROR_NONE = 0,
    SENSOR_ERROR_INIT,
    SENSOR_ERROR_READ,
    SENSOR_ERROR_WRITE,
    SENSOR_ERROR_SCAN
} SensorError_t;

typedef enum {
    SENSOR_LSM6DSO16IS
} SensorId_t;

typedef struct {
    SensorId_t id;
    uint8_t address;
    uint8_t who_am_i;
} Sensor_t;




SensorError_t sensor_init(I2C_HandleTypeDef *hi2c);
SensorError_t sensor_read(SensorId_t sensor_id, uint8_t *data, uint16_t length);
SensorError_t sensor_write(SensorId_t sensor_id, uint8_t *data, uint16_t length);
SensorError_t sensor_scan(void);
#endif // SENSOR_H