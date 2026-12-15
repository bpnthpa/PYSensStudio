/*
 * log.c
 *
 *  Created on: Dec 14, 2026
 *      Author: bipin
 */

#include "log.h"
#include "main.h"
#include <stdarg.h>

#define MAX_LOG_BUF_SIZE 256
static char logOut[MAX_LOG_BUF_SIZE];


// int _write(int file, char *ptr, int len){}
// int _read(int file, char *ptr, int len){}

int log0f(const char *__restrict fmt, ...) {

#ifdef DEBUG
  {
    if (!(ITM->TCR & ITM_TCR_ITMENA_Msk) || !(ITM->TER & 1UL))
      return 0; /* no trace active: skip formatting */

    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(logOut, MAX_LOG_BUF_SIZE, fmt, args);
    va_end(args);

    if (len < 0)
      return len; /* format error */
    if (len >= MAX_LOG_BUF_SIZE)
      len = MAX_LOG_BUF_SIZE - 1; /* text was cut off */

    for (int i = 0; i < len; ++i)
      ITM_SendChar(logOut[i]);

    return len;
  }
#endif /* DEBUG */

  return 0; /* if DEBUG is not defined, do nothing */
}
