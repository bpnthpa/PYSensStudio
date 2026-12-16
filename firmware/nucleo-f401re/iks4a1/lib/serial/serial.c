#include "serial.h"
#include "stdarg.h"
#include "stdbool.h"

static UART_HandleTypeDef *serial_uart_handle;

SerialError_t serial_init(UART_HandleTypeDef *huart) {
  serial_uart_handle = huart;
  return SERIAL_ERROR_NONE;
}

size_t serial_write(const uint8_t *buf, size_t len) {
  if (serial_uart_handle == NULL) {
    return 0;
  }
  if (HAL_UART_Transmit(serial_uart_handle, (uint8_t *)buf, len,
                        HAL_MAX_DELAY) != HAL_OK) {
    return 0;
  }
  return len;
}

size_t serial_read(uint8_t *buf, size_t len) {
  if (serial_uart_handle == NULL) {
    return 0;
  }
  if (HAL_UART_Receive(serial_uart_handle, buf, len, HAL_MAX_DELAY) != HAL_OK) {
    return 0;
  }
  return len;
}

bool serial_read_ready(void) {
  if (serial_uart_handle == NULL) {
    return false;
  }
  return __HAL_UART_GET_FLAG(serial_uart_handle, UART_FLAG_RXNE) != RESET;
}
