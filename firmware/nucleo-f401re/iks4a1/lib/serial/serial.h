#ifndef LIB_SERIAL_SERIAL_H
#define LIB_SERIAL_SERIAL_H

#include "stm32f4xx_hal.h"
#include <stdio.h>

#define panic(...)                                                             \
  {                                                                            \
    serial_printf(__VA_ARGS__);                                                \
    while (1) {                                                                \
    }                                                                          \
  }

typedef enum SerialError {
  SERIAL_ERROR_NONE = 0,
  SERIAL_ERROR_UNKNOWN = -1
} SerialError_t;

SerialError_t serial_init(UART_HandleTypeDef *);

size_t serial_write(const uint8_t *buf, size_t len);
size_t serial_read(uint8_t *buf, size_t len);
#define serial_printf(...) printf(__VA_ARGS__)

#endif // LIB_SERIAL_SERIAL_H