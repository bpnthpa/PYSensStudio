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
#include <stdlib.h>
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

typedef struct cmd {
  const char *name;
  const char *usage;
  const char *help;
  void (*handler)(const char *);
} cmd_t;

static void cmd_help(void);
static void cmd_write(const char *);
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
  int len = 0;
  do {
    len += serial_read(buf + len, sizeof(buf) - len);
  } while (buf[len - 1] != '\n');
  buf[len] = '\0';

  char *command = strtok((char *)buf, " \t\r\n");
  for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++) {
    if (strcmp(command, commands[i].name) == 0) {
      if (commands[i].handler) {
        commands[i].handler(strtok(NULL, ""));
        return;
      }
    }
  }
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
}

void cmd_help(void) {
  printf("AVAILABLE COMMANDS:\r\n");
  for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++)
    printf("%-6s %-16s %s\r\n", commands[i].name, commands[i].usage,
           commands[i].help);
}

void cmd_start(void) {}
void cmd_stop(void) {}

int parse_long(const char *str, long *value) {
  if (!str || !value) {
    return -1;
  }
  char *endptr;
  *value = strtol(str, &endptr, 0);
  if (endptr == str || *endptr != '\0') {
    return -1;
  }
  return 0;
}

void cmd_write(const char *args) {
  if (!args) {
    printf("ERROR: Missing arguments\r\n");
    return;
  }
  char *address_str = strtok((char *)args, " \t\r\n");
  char *value_str = strtok(NULL, " \t\r\n");
  if (!address_str || !value_str) {
    printf("ERROR: Invalid arguments: %s\r\n", args);
    return;
  }

  long laddress, lvalue;
  if (parse_long(address_str, &laddress) || parse_long(value_str, &lvalue)) {
    printf("ERROR: Invalid numbers: %s\r\n", args);
    return;
  }

  //printf("Writing value %ld to address %ld\r\n", lvalue, laddress);
  printf("OK\r\n");
  return;

  if (sensor_write_register((uint8_t)laddress, (uint8_t)lvalue) !=
      SENSOR_ERROR_NONE) {
    printf("ERROR: Failed to write to sensor\r\n");
  } else {
    printf("OK\r\n");
  }
}
