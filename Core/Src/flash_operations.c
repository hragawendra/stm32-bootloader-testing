#include "main.h"
#include "flash_operations.h"
#include "flash_layout.h"
#include <string.h>

uint32_t flash_read_ota_flag(void)
{
	return *(volatile uint32_t*) APP_HEADER_ADDR;
}

HAL_StatusTypeDef flash_erase_app_region(void)
{
	FLASH_EraseInitTypeDef erase_cfg = { 0 };
	uint32_t bad_sector = 0;

	erase_cfg.TypeErase = FLASH_TYPEERASE_SECTORS;
	erase_cfg.VoltageRange = FLASH_VOLTAGE_RANGE_3;
	erase_cfg.Sector = APP_FIRST_SECTOR;
	erase_cfg.NbSectors = APP_NB_SECTORS;

	return HAL_FLASHEx_Erase(&erase_cfg, &bad_sector);
}

HAL_StatusTypeDef flash_erase_header_sector(void)
{
	FLASH_EraseInitTypeDef erase_cfg = { 0 };
	uint32_t bad_sector = 0;

	erase_cfg.TypeErase = FLASH_TYPEERASE_SECTORS;
	erase_cfg.VoltageRange = FLASH_VOLTAGE_RANGE_3;
	erase_cfg.Sector = APP_HDR_SECTOR;
	erase_cfg.NbSectors = 1U;

	return HAL_FLASHEx_Erase(&erase_cfg, &bad_sector);
}

HAL_StatusTypeDef flash_write_word(uint32_t addr, uint32_t data)
{
	return HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint64_t) data);
}

HAL_StatusTypeDef flash_write_buffer(uint32_t dst_addr, const uint8_t *src, uint32_t len)
{
	HAL_StatusTypeDef status = HAL_OK;
	uint32_t i = 0;

	while (i < len && status == HAL_OK)
	{
		uint32_t word = 0xFFFFFFFFU;
		uint32_t bytes_to_copy = (len - i >= 4U) ? 4U : (len - i);

		memcpy(&word, &src[i], bytes_to_copy);

		status = flash_write_word(dst_addr, word);
		dst_addr += 4U;
		i += bytes_to_copy;
	}

	return status;
}
