#include <stdio.h>

#include "sensor.h"
#include "serial/serial.h"


#define SENSOR_TIMEOUT 10


typedef struct {
  const char *name;
  uint8_t address; /* 7-bit */
  uint8_t who_am_i_reg;
  uint8_t who_am_i_value;
} sensor_desc_t;

static const sensor_desc_t sensors[SENSOR_COUNT] = {
    [SENSOR_LSM6DSO16IS] = {"LSM6DSO16IS", 0x6A, 0x0F, 0x22},
    [SENSOR_LSM6DSV16X] = {"LSM6DSV16X", 0x6B, 0x0F, 0x70},
};

static uint32_t s_present; /* bit n set = sensor n found and verified */
static I2C_HandleTypeDef *sensor_i2c_handle;

SensorError_t sensor_init(I2C_HandleTypeDef *hi2c) {
  if (hi2c == NULL)
    return SENSOR_ERROR_INIT;
  sensor_i2c_handle = hi2c;
  if (sensor_scan() != SENSOR_ERROR_NONE) {
    return SENSOR_ERROR_SCAN;
  }
  serial_printf("Sensor scan success!\r\n");
  return SENSOR_ERROR_NONE;
}

SensorError_t sensor_scan(void) {
  if (sensor_i2c_handle == NULL)
    return SENSOR_ERROR_INIT;

  s_present = 0;

  for (sensor_id_t id = 0; id < SENSOR_COUNT; id++) {
    const sensor_desc_t *s = &sensors[id];
    uint8_t value;

    if (sensor_read(id, s->who_am_i_reg, &value, 1) != SENSOR_ERROR_NONE) {
      serial_printf("%s: no answer at 0x%02X\r\n", s->name, s->address);
      continue;
    }
    if (value != s->who_am_i_value) {
      serial_printf("%s: wrong ID at 0x%02X, got 0x%02X, expected 0x%02X\r\n",
                    s->name, s->address, value, s->who_am_i_value);
      continue;
    }

    s_present |= 1UL << id;
    serial_printf("%s: found at 0x%02X\r\n", s->name, s->address);
  }

  return (s_present == (1UL << SENSOR_COUNT) - 1) ? SENSOR_ERROR_NONE
                                                  : SENSOR_ERROR_SCAN;
}

int sensor_is_present(sensor_id_t id) {
  return (id < SENSOR_COUNT) && (s_present & (1UL << id));
}

SensorError_t sensor_read(sensor_id_t sensor_id, uint8_t reg, uint8_t *data,
                          uint16_t length) {
  if (sensor_i2c_handle == NULL) {
    return SENSOR_ERROR_INIT;
  }
  if (HAL_I2C_Mem_Read(sensor_i2c_handle, sensors[sensor_id].address << 1, reg,
                       I2C_MEMADD_SIZE_8BIT, data, length,
                       SENSOR_TIMEOUT) != HAL_OK) {
    return SENSOR_ERROR_READ;
  }
  return SENSOR_ERROR_NONE;
}
SensorError_t sensor_write(sensor_id_t sensor_id, uint8_t reg, uint8_t *data,
                           uint16_t length) {
  if (sensor_i2c_handle == NULL) {
    return SENSOR_ERROR_INIT;
  }
  if (HAL_I2C_Mem_Write(sensor_i2c_handle, sensors[sensor_id].address << 1, reg,
                        I2C_MEMADD_SIZE_8BIT, data, length,
                        SENSOR_TIMEOUT) != HAL_OK) {
    return SENSOR_ERROR_WRITE;
  }
  return SENSOR_ERROR_NONE;
}