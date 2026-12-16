/*
 * app.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "app.h"
#include "sensor/sensor.h"
#include "serial/serial.h"
#include "stm32f4xx_hal_uart.h"
#include <string.h>

typedef enum AppState {
  APP_STATE_INIT,
  APP_STATE_IDLE,
  APP_STATE_COMMAND,
  APP_STATE_STREAM,
} AppState_t;

static AppState_t app_state = APP_STATE_INIT;
static UART_HandleTypeDef *app_uart_handle = NULL;
static I2C_HandleTypeDef *app_i2c_handle = NULL;

static uint8_t rx_buf[256];
static uint8_t tx_buf[256];

static uint8_t buf[256];
static int pos = 0;

typedef struct cmd {
  const char *name;
  const char *usage;
  const char *help;
  void (*handler)(void);
} cmd_t;

static void cmd_help(void);
static void cmd_write(void);
static void cmd_start(void);
static void cmd_stop(void);
static void handle_command(void);

// clang-format off
/* @formatter:off */
static const cmd_t commands[] = {
    { "HELP",  "",                 "Print this message",            cmd_help  },
    { "WRITE", "<reg> <value>",    "Write one register",            cmd_write },
    { "START", "",                 "Start streaming",               cmd_start },
    { "STOP",  "",                 "Stop streaming",                cmd_stop  },
};
// clang-format on
/* @formatter:on */

AppError_t app_init(UART_HandleTypeDef *huart, I2C_HandleTypeDef *hi2c) {
  app_uart_handle = huart;
  app_i2c_handle = hi2c;

  if (serial_init(app_uart_handle, rx_buf, sizeof rx_buf, tx_buf,
                  sizeof tx_buf) != SERIAL_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  if (sensor_init(app_i2c_handle) != SENSOR_ERROR_NONE) {
    return APP_ERROR_INIT;
  }

  printf("/********************************************************\r\n");
  printf(" * Welcome\r\n");
  printf(" ********************************************************/\r\n");
  cmd_help();

  app_state = APP_STATE_IDLE;
  return APP_ERROR_NONE;
}

void app_run(void) {
  while (1) {
    switch (app_state) {
    case APP_STATE_INIT:
      return; // ran before initialization
      break;
    case APP_STATE_IDLE:
      if (!serial_read_ready()) {
        __WFI();
      }
      app_state = APP_STATE_COMMAND;
      break;
    case APP_STATE_COMMAND:
      handle_command();
      app_state = APP_STATE_IDLE;
      break;
    case APP_STATE_STREAM:
      break;
    default:
      break;
    }
  }
}

void handle_command(void) {

  do {
    pos += serial_read(buf + pos, sizeof(buf) - pos);
  } while (buf[pos - 1] != '\n');
  buf[pos] = '\0';

  char *command = strtok((char *)buf, " \t\r\n");
  if (strcmp(command, "READY") == 0) {
    // handle READY command
    printf("OK\r\n");
  } else if (strcmp(command, "HELP") == 0) {
    // handle HELP command
    printf("AVAILABLE COMMANDS:\r\n");
    printf("HELP                    Print this message\r\n");
    printf(
        "WRITE <address> <value>  Load a value into the register address\r\n");
    printf("START                   Start streaming\r\n");
    printf("STOP                    Stop streaming\r\n");
  } else {
    // handle unknown command
    printf("UNKNOWN: %s\r\n", command);
  }
  pos = 0; // reset position after handling complete line
}

void cmd_help(void) {
  printf("AVAILABLE COMMANDS:\r\n");
  for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++)
    printf("%-6s %-16s %s\r\n", commands[i].name, commands[i].usage,
           commands[i].help);
}

void cmd_start(void) {}
void cmd_stop(void) {}
void cmd_write(void) {}
