/*
 * app.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "app.h"
#include "main.h"
#include "sensor/sensor.h"
#include "serial/serial.h"
#include "stm32f4xx_hal_uart.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum AppState {
  APP_STATE_INIT,
  APP_STATE_IDLE,
  APP_STATE_STREAMING,
} AppState_t;

static AppState_t app_state = APP_STATE_INIT;
static UART_HandleTypeDef *app_uart_handle = NULL;
static I2C_HandleTypeDef *app_i2c_handle = NULL;

static uint8_t rx_buf[256];
static uint8_t tx_buf[256];

static uint8_t buf[256];
static int data_ready = 0;

typedef struct cmd {
  const char *name;
  const char *usage;
  const char *help;
  void (*handler)(void *);
} cmd_t;

static void cmd_help(void *);
static void cmd_write(void *);
static void cmd_delay(void *);
static void cmd_start(void *);
static void cmd_stop(void *);
static void cmd_ready(void *);
static void cmd_ping(void *);

static void handle_command(void);
static void send_data(void);

// clang-format off
/* @formatter:off */
static const cmd_t commands[] = {
    { "HELP",  "",                  "Print this message",         cmd_help  },
    { "READY", "",                  "Check if ready",             cmd_ready },
    { "PING", "",                   "Ping the device",            cmd_ping  },
    { "WRITE", "<reg> <value>",     "Write one register",         cmd_write },
    { "DELAY", "<ms>",              "Delay  milliseconds",        cmd_delay },
    { "START", "",                  "Start streaming",            cmd_start },
    { "STOP",  "",                  "Stop streaming",             cmd_stop  },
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
  cmd_help("");

  app_state = APP_STATE_IDLE;
  return APP_ERROR_NONE;
}

void app_run(void) {
  while (1) {
    if (serial_read_ready()) {
      handle_command();
    }
    switch (app_state) {
    case APP_STATE_INIT:
      return; // ran before initialization
      break;
    case APP_STATE_IDLE:
      __WFI();
      break;
    case APP_STATE_STREAMING:
      if (data_ready) {
        send_data();
        data_ready = 0;
      } else {
        __WFI();
      }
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
  // handle unknown command
  printf("UNKNOWN: %s\r\n", command);
}

void cmd_ready(void *args) { printf("OK\r\n"); }

void cmd_ping(void *args) { printf("PONG\r\n"); }

void cmd_help(void *args) {
  printf("AVAILABLE COMMANDS:\r\n");
  for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++)
    printf("%-6s %-16s %s\r\n", commands[i].name, commands[i].usage,
           commands[i].help);
}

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

void cmd_write(void *args) {
  char *args_str = (char *)args;
  if (!args_str) {
    printf("ERROR: Missing arguments\r\n");
    return;
  }
  char *address_str = strtok(args_str, " \t\r\n");
  char *value_str = strtok(NULL, " \t\r\n");
  if (!address_str || !value_str) {
    printf("ERROR: Invalid arguments: %s\r\n", args_str);
    return;
  }

  long laddress, lvalue;
  if (parse_long(address_str, &laddress) || parse_long(value_str, &lvalue)) {
    printf("ERROR: Invalid numbers: %s\r\n", args_str);
    return;
  }

  // printf("Writing value %ld to address %ld\r\n", lvalue, laddress);
  uint8_t value = (uint8_t)lvalue;
  if (sensor_write(SENSOR_LSM6DSO16IS, (uint8_t)laddress, &value, 1) !=
      SENSOR_ERROR_NONE) {
    printf("ERROR: Failed to write to sensor\r\n");
  } else {
    printf("OK\r\n");
  }
}

void cmd_delay(void *args) {
  char *delay_str = strtok((char *)args, " \t\r\n");
  if (!delay_str) {
    printf("ERROR: Missing delay argument\r\n");
    return;
  }
  long ldelay;
  if (parse_long(delay_str, &ldelay)) {
    printf("ERROR: Invalid delay: %s\r\n", delay_str);
    return;
  }
  HAL_Delay(ldelay);

  printf("OK\r\n");
}

void cmd_start(void *args) {
  (void)args;
  printf("OK\r\n");
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);
  if (HAL_GPIO_ReadPin(LSM6DSO16IS_INT1_GPIO_Port, LSM6DSO16IS_INT1_Pin) ==
      GPIO_PIN_SET) {
    data_ready = 1; /* already high: data waiting */
  }
  app_state = APP_STATE_STREAMING;
}
void cmd_stop(void *args) {
  (void)args;
  HAL_NVIC_DisableIRQ(EXTI0_IRQn);
  printf("OK\r\n");
  app_state = APP_STATE_IDLE;
}

void send_data(void) {
  if (sensor_write(SENSOR_LSM6DSO16IS, 0x01, (uint8_t[]){0x80}, 1) || // ISPU
      sensor_read(SENSOR_LSM6DSO16IS, 0x10, buf, 17) || // quaternion,accuracy
      sensor_write(SENSOR_LSM6DSO16IS, 0x01, (uint8_t[]){0x40},
                   1) ||                                    // SENSOR_HUB
      sensor_read(SENSOR_LSM6DSO16IS, 0x02, buf + 17, 6) || // mag
      sensor_write(SENSOR_LSM6DSO16IS, 0x01, (uint8_t[]){0x00}, 1) || // MAIN
      sensor_read(SENSOR_LSM6DSO16IS, 0x22, buf + 17 + 6, 12) ||
      0 // gyro acc
  ) {
    sensor_write(SENSOR_LSM6DSO16IS, 0x01, (uint8_t[]){0x00}, 1);    /* back to main */
    return;
  }

  memcpy(buf + 17 + 6 + 12, "\r\n", 2);
  serial_write(buf, 17 + 6 + 12 + 2);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
  if (app_state == APP_STATE_STREAMING) {
    data_ready = 1;
  }
}