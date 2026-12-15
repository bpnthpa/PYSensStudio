#ifndef LIB_COMM_COMM_H
#define LIB_COMM_COMM_H

#include "stm32f4xx_hal.h"

typedef enum CommError {
  COMM_ERROR_NONE = 0,
  COMM_ERROR_UNKNOWN = -1
}CommError_t;


CommError_t comm_init(UART_HandleTypeDef *);

#endif // LIB_COMM_COMM_H