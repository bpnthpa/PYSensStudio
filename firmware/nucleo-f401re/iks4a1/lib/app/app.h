/*
 * app.h
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#ifndef LIB_APP_APP_H_
#define LIB_APP_APP_H_

#include "stm32f4xx_hal.h"

typedef enum AppState {
  APP_STATE_INIT,
  APP_STATE_COMMAND,
  APP_STATE_STREAM,
  APP_STATE_ERROR
} AppState_t;


typedef enum AppError {
  APP_ERROR_NONE,
  APP_ERROR_INIT,
  APP_ERROR_COMMAND,
  APP_ERROR_STREAM
} AppError_t;

 AppError_t app_init(UART_HandleTypeDef *huart, I2C_HandleTypeDef *hi2c);
 void app_run(void);

#endif /* LIB_APP_APP_H_ */

  