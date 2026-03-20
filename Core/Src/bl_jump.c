#include "main.h"
#include "bl_jump.h"
#include "bl_debug.h"
#include "flash_layout.h"
#include "app_header.h"
#include "crc32.h"
#include "spi.h"
#include "usart.h"

/* ── Application validation ─────────────────────────────────── */
int bootloader_is_app_valid(void)
{
    const app_header_t *hdr =
        (const app_header_t *)APP_HEADER_ADDR;

    /* Guard 1: magic */
    if (hdr->magic != APP_MAGIC)
    {
        BL_LOG("[VAL] FAIL guard 1: magic=0x%08lX\r\n", hdr->magic);
        return BL_ERR_BAD_MAGIC;
    }
    BL_LOG("[VAL] Guard 1 (magic) OK\r\n");

    /* Guard 2: reset vector */
    uint32_t reset_vec  = *(volatile uint32_t *)(APP_START_ADDR + 4U);
    uint32_t reset_addr = reset_vec & ~1U;

    if (reset_addr < APP_START_ADDR ||
        reset_addr > (APP_START_ADDR + APP_MAX_SIZE))
    {
        BL_LOG("[VAL] FAIL guard 2: reset_vec=0x%08lX\r\n", reset_vec);
        return BL_ERR_RESET_VEC;
    }
    BL_LOG("[VAL] Guard 2 (reset vector) OK: 0x%08lX\r\n", reset_vec);

    /* Guard 3: size */
    if (hdr->size == 0 || hdr->size > APP_MAX_SIZE)
    {
    	BL_LOG("[VAL] FAIL guard 3: size=%lu\r\n", hdr->size);
        return BL_ERR_BAD_SIZE;
    }
    BL_LOG("[VAL] Guard 3 (size) OK: %lu bytes\r\n", hdr->size);

    /* Guard 4: CRC */
    BL_LOG("[VAL] Guard 4: computing CRC...\r\n");

    uint32_t calc_crc = crc32_calculate(
        (const uint8_t *)APP_START_ADDR,
        hdr->size);

    if (calc_crc != hdr->crc)
    {
    	BL_LOG("[VAL] FAIL guard 4: calc=0x%08lX stored=0x%08lX\r\n", calc_crc, hdr->crc);
        return BL_ERR_CRC;
    }

    BL_LOG("[VAL] Guard 4 (CRC) OK: 0x%08lX\r\n", calc_crc);
    BL_LOG("[VAL] App v%lu is valid\r\n", hdr->version);

    return BL_OK;
}

/* ── Jump to application ────────────────────────────────────── */
typedef void (*pFunction)(void);

void JumpToApplication(void)
{
    uint32_t app_sp    = *(volatile uint32_t *)APP_START_ADDR;
    uint32_t app_reset = *(volatile uint32_t *)(APP_START_ADDR + 4U);

    BL_LOG("[JUMP] SP=0x%08lX  Reset=0x%08lX\r\n", app_sp, app_reset);

    /* Check SP is in SRAM (0x200xxxxx) */
    if ((app_sp & 0xFF000000UL) != 0x20000000UL)
    {
        BL_LOG("[JUMP] ABORT: invalid SP\r\n");
        return;
    }

    /* Allow UART to finish transmitting */
    HAL_Delay(10);

    /* Step 1: Disable global interrupts */
    __disable_irq();

    /* Step 2: Stop SysTick */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;

    /* Step 3: Disable and clear all NVIC interrupts */
    for (uint32_t i = 0; i < 8U; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    /* Step 4: DeInit peripherals used by bootloader */
    HAL_SPI_DeInit(&hspi1);
    HAL_UART_DeInit(&huart2);

    /* Step 5: Set MSP to application stack pointer */
    __set_MSP(app_sp);

    /* Step 6: Branch to application reset handler */
    pFunction app_entry = (pFunction)app_reset;
    app_entry();
}
