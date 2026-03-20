#include "main.h"       /* HAL types, GPIO macros */
#include "spi.h"        /* hspi1 declaration */
#include "W25Qxx.h"
#include <string.h>

/*
 * Hardware configuration
 *
 * These are the ONLY lines that change if you move to a
 * different board or pin assignment.
 *
 * Your CubeMX labels generate these macro names automatically:
 *   W25Q_CS_Pin       → GPIO_PIN_6
 *   W25Q_CS_GPIO_Port → GPIOB
 *
 * Isolating hardware config here means if you change your CS pin,
 * you change ONE line, not 10 scattered through the file.
 */
#define W25Q_SPI          hspi1
#define W25Q_PAGE_SIZE    256U
#define W25Q_SECTOR_SIZE  4096U

extern SPI_HandleTypeDef W25Q_SPI;

static inline void cs_assert(void)
{
    HAL_GPIO_WritePin(W25Q_CS_GPIO_Port, W25Q_CS_Pin, GPIO_PIN_RESET);
}

static inline void cs_deassert(void)
{
    HAL_GPIO_WritePin(W25Q_CS_GPIO_Port, W25Q_CS_Pin, GPIO_PIN_SET);
}

/* ── SPI primitives ──────────────────────────────────────────────── */

static void spi_transmit(const uint8_t *data, uint16_t len)
{
    HAL_SPI_Transmit(&W25Q_SPI, (uint8_t *)data, len, HAL_MAX_DELAY);
}

static void spi_receive(uint8_t *buf, uint16_t len)
{
    /*
     * To receive N bytes over SPI, we must simultaneously
     * clock out N dummy bytes. The W25Q64 ignores MOSI
     * during data output phases, so 0x00 is fine as dummy.
     *
     * Why byte-by-byte loop instead of one TransmitReceive call?
     * Simplicity. For a boot loader running once at startup,
     * we choose clarity over performance.
     */
    uint8_t dummy = 0x00U;
    for (uint16_t i = 0; i < len; i++)
    {
    	HAL_SPI_TransmitReceive(&W25Q_SPI, &dummy, &buf[i], 1, HAL_MAX_DELAY);
    }
}

static void wait_busy(void)
{
    /*
     * Status Register 1 of W25Q64:
     * Bit 7  Bit 6  Bit 5  Bit 4  Bit 3  Bit 2  Bit 1  Bit 0
     * SRP0   SEC    TB     BP2    BP1    BP0    WEL    WIP
     *                                                   ^^^
     *                                         We check this bit only
     *
     * Command 0x05 = Read Status Register 1
     * We send the command, then read 1 byte back.
     * We repeat until bit 0 is 0.
     *
     * Worst case wait times (from W25Q64 data sheet):
     *   Page program:  3ms
     *   Sector erase:  400ms
     *   Block erase:   2000ms
     */
    uint8_t cmd    = 0x05U;
    uint8_t status = 0x01U;    /* initialize to busy to enter loop */

    while (status & 0x01U)
    {
        cs_assert();
        spi_transmit(&cmd, 1);
        spi_receive(&status, 1);
        cs_deassert();
        HAL_Delay(1);
    }
}

static void write_enable(void)
{
    /*
     * Command 0x06 = Write Enable
     * Sets the WEL (Write Enable Latch) bit in status register.
     * W25Q64 automatically clears WEL after every write/erase.
     * So we must send this before EVERY write and EVERY erase.
     *
     * What happens if you forget write_enable before writing?
     * The write command is accepted but silently ignored.
     * The data is not written. You read back 0xFF.
     * No error is returned. This is a silent failure.
     */
    uint8_t cmd = 0x06U;
    cs_assert();
    spi_transmit(&cmd, 1);
    cs_deassert();
}

void W25Q_Reset(void)
{
    /*
     * Software reset sequence:
     *   Step 1: Send Enable Reset (0x66)
     *   Step 2: Send Reset Device (0x99)
     *   Step 3: Wait recovery time (30 microseconds minimum)
     *
     * Why two commands instead of one?
     * The two-command sequence prevents accidental resets from
     * a single corrupted byte on the SPI bus. The chip requires
     * you to explicitly confirm the reset intent.
     *
     * Why toggle CS between them?
     * W25Q64 requires each command in its own CS assertion.
     * Some implementations send both bytes in one transaction.
     * The data sheet requires separate transactions. Follow the
     * data sheet exactly.
     *
     * Why call this at boot loader startup?
     * If the MCU reset in the middle of an SPI transaction,
     * W25Q64 might be waiting for more bytes. Reset clears that.
     */
    uint8_t cmd_en  = 0x66U;
    uint8_t cmd_rst = 0x99U;

    cs_assert();
    spi_transmit(&cmd_en, 1);
    cs_deassert();

    cs_assert();
    spi_transmit(&cmd_rst, 1);
    cs_deassert();

    HAL_Delay(1);    /* 1ms >> 30us required recovery time */
}

uint32_t W25Q_ReadID(void)
{
    /*
     * JEDEC ID command (0x9F):
     * After sending the command, chip responds with 3 bytes:
     *
     *   Byte 0: Manufacturer ID  → 0xEF (Winbond)
     *   Byte 1: Memory type      → 0x40 (W25Q SPI NOR series)
     *   Byte 2: Capacity         → 0x17 (2^23 bytes = 8MB = 64Mbit)
     *
     * Combined into uint32_t: 0x00EF4017
     *
     * This is your SPI communication handshake test.
     * If you get 0xEF4017 → everything works.
     * If you get 0x000000 → MISO problem or CS not working.
     * If you get 0xFFFFFF → CS not going LOW.
     * If you get 0xFF4017 → first byte wrong, check timing.
     */
    uint8_t cmd   = 0x9FU;
    uint8_t id[3] = {0, 0, 0};

    cs_assert();
    spi_transmit(&cmd, 1);
    spi_receive(id, 3);
    cs_deassert();

    return ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8)  | (uint32_t)id[2];
}

void W25Q_FastRead(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint8_t cmd[5] = { 0x0BU, (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)(addr), 0x00U };

    cs_assert();
    spi_transmit(cmd, 5);
    spi_receive(buf, (uint16_t)len);
    cs_deassert();
}

void W25Q_EraseSector(uint32_t addr)
{
	addr = addr & ~(W25Q_SECTOR_SIZE - 1U);

    uint8_t cmd[4] = { 0x20U, (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)(addr) };

    write_enable();
    cs_assert();
    spi_transmit(cmd, 4);
    cs_deassert();
    wait_busy();
}

void W25Q_Write(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    while (len > 0)
    {
        uint32_t page_offset    = addr % W25Q_PAGE_SIZE;
        uint32_t page_remaining = W25Q_PAGE_SIZE - page_offset;
        uint32_t to_write       = (len < page_remaining) ? len : page_remaining;

        uint8_t cmd[4] = { 0x02U, (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)(addr) };

        write_enable();
        cs_assert();
        spi_transmit(cmd, 4);
        spi_transmit(buf, (uint16_t)to_write);
        cs_deassert();   // FIXED BUG
        wait_busy();

        addr += to_write;
        buf  += to_write;
        len  -= to_write;
    }
}

void W25Q_EraseRange(uint32_t start_addr, uint32_t size)
{
    uint32_t first_sector = start_addr & ~(W25Q_SECTOR_SIZE - 1U);

    uint32_t last_sector = (start_addr + size - 1U) & ~(W25Q_SECTOR_SIZE - 1U);

    for (uint32_t sector = first_sector; sector <= last_sector; sector += W25Q_SECTOR_SIZE)
    {
        W25Q_EraseSector(sector);
    }
}
