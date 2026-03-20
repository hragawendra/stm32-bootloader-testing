#ifndef INC_FLASH_LAYOUT_H_
#define INC_FLASH_LAYOUT_H_

/*
 * STM32F446RE internal flash sector map
 *
 * CRITICAL DIFFERENCE FROM STM32F103:
 * F103 uses uniform 1KB pages → FLASH_TYPEERASE_PAGES
 * F446RE uses variable sectors → FLASH_TYPEERASE_SECTORS
 *
 * Using the wrong erase type causes HAL_ERROR.
 * Nothing gets erased. Subsequent writes corrupt firmware silently.
 */


/* Bootloader region: sectors 0 + 1 */
#define BL_START_ADDR       0x08000000UL
#define BL_SIZE             (32UL * 1024UL)

/* Application header: sector 2 alone */
#define APP_HEADER_ADDR     0x08008000UL
#define APP_HEADER_SIZE     (16UL * 1024UL)

/* Application firmware: sectors 3 through 7 */
#define APP_START_ADDR      0x0800C000UL
#define APP_MAX_SIZE        (336UL * 1024UL)

/*
 * HAL sector numbers — used in FLASH_EraseInitTypeDef.Sector
 * These map to the physical sector numbers the flash controller uses.
 * FLASH_SECTOR_x is defined in stm32f4xx_hal_flash_ex.h
 */
#define APP_HDR_SECTOR      FLASH_SECTOR_2
#define APP_FIRST_SECTOR    FLASH_SECTOR_3
#define APP_NB_SECTORS      5U

/* External W25Q64 address map */
#define W25Q_NEW_FW_BASE    0x000000UL
#define W25Q_BACKUP_BASE    0x400000UL
#define W25Q_IMG_HDR_OFFSET 0x000000UL
#define W25Q_FW_OFFSET      0x000010UL

#endif
