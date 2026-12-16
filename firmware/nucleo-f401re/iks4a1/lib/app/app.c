/*
 * app.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "app.h"
#include "sensor/sensor.h"
#include "serial/serial.h"


static AppState_t appState = APP_STATE_INIT;
static UART_HandleTypeDef *app_uart_handle = NULL;
static I2C_HandleTypeDef *app_i2c_handle = NULL;

AppError_t app_init(UART_HandleTypeDef *huart, I2C_HandleTypeDef *hi2c) {
  app_uart_handle = huart;
  app_i2c_handle = hi2c;

  if (serial_init(app_uart_handle) != SERIAL_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  if (sensor_init(app_i2c_handle) != SENSOR_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  appState = APP_STATE_COMMAND;
  return APP_ERROR_NONE;
}

void app_run(void) {
  return;
  while (1) {
    switch (appState) {
    case APP_STATE_INIT:
      return; // ran before initialization
      break;
    case APP_STATE_COMMAND:
      
      break;
    case APP_STATE_STREAM:
      break;
    case APP_STATE_ERROR:
      break;
    default:
      break;
    }
  }
}
