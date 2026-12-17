#include "serial.h"
#include "stdarg.h"
#include "stdbool.h"
#include "stm32f4xx_hal_uart.h"
#include <string.h>

static UART_HandleTypeDef *serial_uart_handle;

int _write(int file, char *ptr, int len) {
  for (int i = 0; i < len; i++) {
    serial_write((uint8_t *)&ptr[i], 1);
  }
  return len;
}

int _read(int file, char *ptr, int len) {
  serial_read((uint8_t *)ptr, len);
  return len;
}

typedef struct ring_buf_t {
  uint8_t *buffer;
  size_t size;
  size_t head;
  size_t tail;
} ring_buf_t;

static volatile ring_buf_t serial_rx_ring_buf;

static uint8_t *serial_tx_buf;
static size_t serial_tx_len;
static volatile int tx_busy;

SerialError_t serial_init(UART_HandleTypeDef *huart, uint8_t *rx_buffer,
                          size_t rx_len, uint8_t *tx_buffer, size_t tx_len) {
  serial_uart_handle = huart;
  serial_rx_ring_buf.buffer = rx_buffer;
  serial_rx_ring_buf.size = rx_len;
  serial_rx_ring_buf.head = 0;
  serial_rx_ring_buf.tail = 0;

  serial_tx_buf = tx_buffer;
  serial_tx_len = tx_len;
  tx_busy = 0;

  HAL_UARTEx_ReceiveToIdle_DMA(serial_uart_handle, serial_rx_ring_buf.buffer,
                               serial_rx_ring_buf.size);
  serial_printf("Serial initialized\r\n");
  return SERIAL_ERROR_NONE;
}

size_t serial_write(const uint8_t *buf, size_t len) {
  if (serial_uart_handle == NULL) {
    return 0;
  }

  while (tx_busy) {
    __WFI();
  }
  tx_busy = 1;

  memcpy(serial_tx_buf, buf, len);

  if (HAL_UART_Transmit_DMA(serial_uart_handle, serial_tx_buf, len) != HAL_OK) {
    tx_busy = 0;
    return 0;
  }

  return len;
}

size_t serial_read_ready(void) {
  if (serial_uart_handle == NULL) {
    return 0;
  }

  // return (serial_rx_ring_buf.tail + serial_rx_ring_buf.size -
  // serial_rx_ring_buf.head) % serial_rx_ring_buf.size;
  return serial_rx_ring_buf.tail != serial_rx_ring_buf.head;
}

size_t serial_read(uint8_t *buf, size_t len) {
  if (serial_uart_handle == NULL || buf == NULL || len == 0) {
    return 0;
  }

  while (serial_rx_ring_buf.head == serial_rx_ring_buf.tail) {
    __WFI();
  }

  int n = 0;

  while (n < len && serial_rx_ring_buf.head != serial_rx_ring_buf.tail) {
    buf[n++] = serial_rx_ring_buf.buffer[serial_rx_ring_buf.head];
    serial_rx_ring_buf.head =
        (serial_rx_ring_buf.head + 1) % serial_rx_ring_buf.size;
  }
  return n;
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
  if (huart != serial_uart_handle) {
    return;
  }
  // Need handle event errors

  tx_busy = 0;
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
  if (huart != serial_uart_handle) {
    return;
  }

  // Safety: buffer overflow possible
  serial_rx_ring_buf.tail = Size % serial_rx_ring_buf.size;
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
  if (huart != serial_uart_handle) {
    return;
  }

  // restart

  serial_rx_ring_buf.head = 0;
  serial_rx_ring_buf.tail = 0;
  HAL_UARTEx_ReceiveToIdle_DMA(serial_uart_handle, serial_rx_ring_buf.buffer,
                               serial_rx_ring_buf.size);
}
