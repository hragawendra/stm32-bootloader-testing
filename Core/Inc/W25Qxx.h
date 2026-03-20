#ifndef INC_W25QXX_H_
#define INC_W25QXX_H_

#include <stdint.h>

/*
 * Why no #include "main.h" here?
 *
 * A header file should declare the interface only.
 * It should not pull in hardware-specific headers unless
 * absolutely necessary. Anyone who reads this header
 * should see clean function signatures with standard types.
 *
 * The .c file includes main.h because it needs HAL.
 * The .h file only needs stdint.h for uint8_t, uint32_t.
 */

/* Chip initialization — call once at boot loader startup */
void W25Q_Reset(void);

/* Communication verification — should return 0xEF4017 for W25Q64 */
uint32_t W25Q_ReadID(void);

/* Read operations */
void W25Q_FastRead(uint32_t addr, uint8_t *buf, uint32_t len);

/* Write operations */
void W25Q_Write(uint32_t addr, const uint8_t *buf, uint32_t len);

/* Erase operations */
void W25Q_EraseSector(uint32_t addr);
void W25Q_EraseRange(uint32_t start_addr, uint32_t size);

#endif
