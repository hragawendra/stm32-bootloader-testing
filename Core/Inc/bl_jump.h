#ifndef INC_BL_JUMP_H_
#define INC_BL_JUMP_H_

#include <stdint.h>

/*
 * bootloader_is_app_valid()
 *
 * Runs four checks against app_header_t in internal flash:
 *   1. Magic number
 *   2. Reset vector address range
 *   3. Firmware size bounds
 *   4. CRC32 integrity
 *
 * Returns BL_OK if all four pass.
 * Returns specific BL_ERR_* code on first failure.
 */
int bootloader_is_app_valid(void);

/*
 * JumpToApplication()
 *
 * Performs clean handover to application:
 *   disable IRQ → stop SysTick → clear NVIC →
 *   deinit peripherals → set MSP → branch to reset handler
 *
 * Never returns.
 */
void JumpToApplication(void);

#endif
