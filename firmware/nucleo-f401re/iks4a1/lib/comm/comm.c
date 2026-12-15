#include "comm.h"

static UART_HandleTypeDef *comm_uart_handle;

CommError_t comm_init(UART_HandleTypeDef *huart) {
  comm_uart_handle = huart;
  return COMM_ERROR_NONE;
}


int __io_putchar(int ch) {
 // if (comm_uart_handle == NULL) {
 //   return -1;
 // }
  HAL_UART_Transmit(comm_uart_handle, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
  return ch;
}

int __io_getchar(void) {
 // if (comm_uart_handle == NULL) {
 //   return -1;
 // }
  uint8_t ch;
  HAL_UART_Receive(comm_uart_handle, &ch, 1, HAL_MAX_DELAY);
  return ch;
}
