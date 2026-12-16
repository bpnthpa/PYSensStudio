/*
 * app.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "app.h"
#include "sensor/sensor.h"
#include "serial/serial.h"

typedef enum AppState {
  APP_STATE_INIT,
  APP_STATE_IDLE,
  APP_STATE_COMMAND,
  APP_STATE_STREAM,
} AppState_t;

static AppState_t app_state = APP_STATE_INIT;
static UART_HandleTypeDef *app_uart_handle = NULL;
static I2C_HandleTypeDef *app_i2c_handle = NULL;

static uint16_t command_length = 0;

AppError_t app_init(UART_HandleTypeDef *huart, I2C_HandleTypeDef *hi2c) {
  app_uart_handle = huart;
  app_i2c_handle = hi2c;

  if (serial_init(app_uart_handle) != SERIAL_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  if (sensor_init(app_i2c_handle) != SENSOR_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  app_state = APP_STATE_IDLE;
  return APP_ERROR_NONE;
}

static int command_ready = 0;
static uint8_t rx_buf[256];

void app_run(void) {
  while (1) {
    switch (app_state) {
    case APP_STATE_INIT:
      return; // ran before initialization
      break;
    case APP_STATE_IDLE:
      serial_read( rx_buf, sizeof rx_buf);
      __WFI();
      if (command_ready) {
        app_state = APP_STATE_COMMAND;
      }
      break;
    case APP_STATE_COMMAND:
      if (serial_write(rx_buf, command_length) != command_length) {
        return; // handle error
      }
      command_length = 0;
      command_ready = 0;
      app_state = APP_STATE_IDLE;
      break;
    case APP_STATE_STREAM:
      break;
    default:
      break;
    }
  }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
  //if (huart != app_uart_handle) {
  //  return;
  //}
  command_length = Size;
  command_ready = 1;
}
