#ifndef INC_BL_DEBUG_H_
#define INC_BL_DEBUG_H_

#include "main.h"
#include "usart.h"   /* for huart2 declaration */
#include <stdio.h>   /* for snprintf */

/* Error codes
 * Distinct values so callers know exactly which check failed.
 * These are always defined, regardless of debug mode.
 */
#define BL_OK             0
#define BL_ERR_BAD_MAGIC  1
#define BL_ERR_RESET_VEC  2
#define BL_ERR_BAD_SIZE   3
#define BL_ERR_CRC        4
#define BL_ERR_ERASE      5
#define BL_ERR_WRITE      6

/* Logging macro
 * When BL_DEBUG_ENABLE is defined: formats and sends over UART2.
 * When not defined: expands to nothing — zero code, zero RAM.
 */
#ifdef BL_DEBUG_ENABLE

  #define BL_LOG(fmt, ...)                                            \
      do {                                                            \
          static char _bl_buf[128];                                   \
          int _n = snprintf(_bl_buf, sizeof(_bl_buf),                \
                            fmt, ##__VA_ARGS__);                      \
          if (_n > 0) {                                               \
              HAL_UART_Transmit(&huart2,                              \
                                (uint8_t *)_bl_buf,                   \
                                (uint16_t)_n,                         \
                                200);                                 \
          }                                                           \
      } while(0)

#else

  #define BL_LOG(fmt, ...)   (void)(fmt)

#endif /* BL_DEBUG_ENABLE */

#endif
