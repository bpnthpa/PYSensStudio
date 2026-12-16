#ifndef SENSOR_H
#define SENSOR_H

#include "stm32f4xx_hal.h"


typedef enum {
    SENSOR_ERROR_NONE = 0,
    SENSOR_ERROR_INIT,
} SensorError_t;


SensorError_t sensor_init(I2C_HandleTypeDef *hi2c);

#endif // SENSOR_H