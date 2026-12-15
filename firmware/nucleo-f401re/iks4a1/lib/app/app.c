/*
 * app.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "app.h"
#include "comm/comm.h"

static AppState_t appState = APP_STATE_INIT;
static UART_HandleTypeDef *app_uart_handle = NULL;
static I2C_HandleTypeDef *app_i2c_handle = NULL;

AppError_t app_init(UART_HandleTypeDef *huart, I2C_HandleTypeDef *hi2c) {
  app_uart_handle = huart;
  app_i2c_handle = hi2c;
  appState = APP_STATE_COMMAND;

  comm_init(app_uart_handle);
  
  return APP_ERROR_NONE;
}


