#ifndef INC_FLASH_OPERATIONS_H_
#define INC_FLASH_OPERATIONS_H_

#include <stdint.h>
#include "stm32f4xx_hal.h"

/*
 * Why return HAL_StatusTypeDef instead of int?
 *
 * All HAL functions return HAL_StatusTypeDef.
 * Returning the same type lets callers write:
 *
 *   if (flash_erase_app() != HAL_OK)
 *
 * instead of translating between error code systems.
 * Consistent types reduce mistakes at call sites.
 */

uint32_t flash_read_ota_flag(void);
HAL_StatusTypeDef flash_erase_app_region(void);
HAL_StatusTypeDef flash_erase_header_sector(void);
HAL_StatusTypeDef flash_write_word(uint32_t addr, uint32_t data);
HAL_StatusTypeDef flash_write_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len);

#endif
