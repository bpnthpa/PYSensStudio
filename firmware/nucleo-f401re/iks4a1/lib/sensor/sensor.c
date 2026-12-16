#include "sensor.h"
#include <stdio.h>

#define SENSOR_TIMEOUT 10

typedef enum LSM6DSO16IS_Register {
    WHO_AM_I = 0x0F,
} LSM6DSO16IS_Register_t;

Sensor_t sensors[] = {
    {.id = SENSOR_LSM6DSO16IS, .address = 0x6A, .who_am_i = 0b00100010}
};


I2C_HandleTypeDef *sensor_i2c_handle = NULL;

SensorError_t sensor_init(I2C_HandleTypeDef *hi2c) {
  // Initialize the sensor with the provided I2C handle
  sensor_i2c_handle = hi2c;

  if (sensor_scan() != SENSOR_ERROR_NONE) {
    return SENSOR_ERROR_SCAN;
  }

  return SENSOR_ERROR_NONE;
}

SensorError_t sensor_scan() {
  if (sensor_i2c_handle == NULL) {
    return SENSOR_ERROR_INIT;
  }
  for (int i = 0; i < sizeof(sensors) / sizeof(Sensor_t); i++) {
    uint8_t who_am_i;
    uint8_t address, who_am_i_reg, who_am_i_expected;
    const char *name;
    switch (sensors[i].id) {
    case SENSOR_LSM6DSO16IS:
        name = "LSM6DSO16IS";
      address = sensors[i].address << 1;
      who_am_i_reg = WHO_AM_I;
      who_am_i_expected = sensors[i].who_am_i;
      break;
    default:
      return SENSOR_ERROR_INIT;
      break;
    }
    address = sensors[i].address << 1;
    if (HAL_I2C_Mem_Read(sensor_i2c_handle, address, who_am_i_reg,
                         I2C_MEMADD_SIZE_8BIT, &who_am_i, 1,
                         SENSOR_TIMEOUT) != HAL_OK) {
      printf("Failed to read sensor %s: address 0x%02X\n", name, address);
      return SENSOR_ERROR_READ;
    }

    if (who_am_i != who_am_i_expected) {
        printf("Invalid who_am_i from sensor %s: address 0x%02X, got 0x%02X, expected 0x%02X\n", name, address, who_am_i, who_am_i_expected);
      return SENSOR_ERROR_SCAN;
    }
    else{
        printf("Found sensor %s : address 0x%02X, who_am_i 0x%02X\n", name, address, who_am_i);
    }
  }
  return SENSOR_ERROR_NONE;
}

SensorError_t sensor_read(SensorId_t sensor_id, uint8_t *data,
                          uint16_t length) {
  if (sensor_i2c_handle == NULL) {
    return SENSOR_ERROR_INIT;
  }
  if (HAL_I2C_Master_Receive(sensor_i2c_handle, sensors[sensor_id].address << 1,
                             data, length, SENSOR_TIMEOUT) != HAL_OK) {
    return SENSOR_ERROR_READ;
  }
  return SENSOR_ERROR_NONE;
}
SensorError_t sensor_write(SensorId_t sensor_id, uint8_t *data,
                           uint16_t length) {
  if (sensor_i2c_handle == NULL) {
    return SENSOR_ERROR_INIT;
  }
  if (HAL_I2C_Master_Transmit(sensor_i2c_handle,
                              sensors[sensor_id].address << 1, data, length,
                              SENSOR_TIMEOUT) != HAL_OK) {
    return SENSOR_ERROR_WRITE;
  }
  return SENSOR_ERROR_NONE;
}