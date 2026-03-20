#include "main.h"
#include "bl_ota.h"
#include "bl_debug.h"
#include "flash_layout.h"
#include "flash_operations.h"
#include "app_header.h"
#include "W25Qxx.h"
#include "crc32.h"
#include <string.h>

/* ── Private helper: backup firmware ─────────────────────────── */
static void bl_backup_firmware(uint32_t total_size)
{
    BL_LOG("[OTA] Backing up to W25Q half 2...\r\n");

    W25Q_EraseRange(W25Q_BACKUP_BASE, total_size);

    uint8_t  buf[256];
    uint32_t src = W25Q_NEW_FW_BASE;
    uint32_t dst = W25Q_BACKUP_BASE;
    uint32_t rem = total_size;

    while (rem > 0)
    {
        uint32_t chunk = (rem > sizeof(buf)) ? sizeof(buf) : rem;

        W25Q_FastRead(src, buf, chunk);
        W25Q_Write(dst, buf, chunk);

        src += chunk;
        dst += chunk;
        rem -= chunk;
    }

    BL_LOG("[OTA] Backup complete\r\n");
}

/* ── OTA request check ───────────────────────────────────────── */
int check_ota_request(void)
{
    uint32_t flag = flash_read_ota_flag();

    GPIO_PinState esp_ready =
        HAL_GPIO_ReadPin(ESP32_BUSY_GPIO_Port, ESP32_BUSY_Pin);

    BL_LOG("[OTA] flag=0x%08lX, ESP32_BUSY=%d\r\n",
           flag, (int)esp_ready);

    if (esp_ready == GPIO_PIN_SET)
    {
        BL_LOG("[OTA] firmware ready — proceeding\r\n");
        return 0;
    }

    return 1;
}

/* ── OTA main flow ───────────────────────────────────────────── */
int bl_ota_run(void)
{
    ota_image_hdr_t img_hdr;
    uint8_t         chunk_buf[256];
    uint32_t        crc_state;
    uint32_t        src_addr;
    uint32_t        dst_addr;
    uint32_t        remaining;
    HAL_StatusTypeDef hal_status;

    /* Phase 1 */
    BL_LOG("[OTA] Reading image header...\r\n");

    W25Q_FastRead(W25Q_NEW_FW_BASE + W25Q_IMG_HDR_OFFSET,
                  (uint8_t *)&img_hdr,
                  sizeof(ota_image_hdr_t));

    /* Phase 2 */
    if (img_hdr.magic != APP_MAGIC)
    {
        BL_LOG("[OTA] FAIL: bad magic 0x%08lX\r\n", img_hdr.magic);
        return BL_ERR_BAD_MAGIC;
    }

    if (img_hdr.image_size == 0 || img_hdr.image_size > APP_MAX_SIZE)
    {
        BL_LOG("[OTA] FAIL: bad size %lu\r\n", img_hdr.image_size);
        return BL_ERR_BAD_SIZE;
    }

    BL_LOG("[OTA] Header OK: v%lu, %lu bytes\r\n",
           img_hdr.version, img_hdr.image_size);

    /* Phase 3 */
    BL_LOG("[OTA] Erasing internal flash...\r\n");

    HAL_FLASH_Unlock();
    hal_status = flash_erase_app_region();

    if (hal_status != HAL_OK)
    {
        HAL_FLASH_Lock();
        BL_LOG("[OTA] FAIL: erase error\r\n");
        return BL_ERR_ERASE;
    }

    BL_LOG("[OTA] Erase complete\r\n");

    /* Phase 4 */
    crc32_init(&crc_state);

    remaining = img_hdr.image_size;
    src_addr  = W25Q_NEW_FW_BASE + W25Q_FW_OFFSET;
    dst_addr  = APP_START_ADDR;

    BL_LOG("[OTA] Writing firmware...\r\n");

    while (remaining > 0)
    {
        uint32_t chunk = (remaining > sizeof(chunk_buf))
                         ? sizeof(chunk_buf) : remaining;

        W25Q_FastRead(src_addr, chunk_buf, chunk);

        crc32_update(&crc_state, chunk_buf, chunk);

        hal_status = flash_write_buffer(dst_addr, chunk_buf, chunk);

        if (hal_status != HAL_OK)
        {
            HAL_FLASH_Lock();
            BL_LOG("[OTA] FAIL: write error\r\n");
            return BL_ERR_WRITE;
        }

        src_addr += chunk;
        dst_addr += chunk;
        remaining -= chunk;
    }

    HAL_FLASH_Lock();

    /* Phase 5 */
    uint32_t computed_crc = crc32_finalize(crc_state);

    if (computed_crc != img_hdr.crc)
    {
        BL_LOG("[OTA] FAIL: CRC mismatch got=0x%08lX exp=0x%08lX\r\n",
               computed_crc, img_hdr.crc);
        return BL_ERR_CRC;
    }

    BL_LOG("[OTA] CRC OK: 0x%08lX\r\n", computed_crc);

    /* Phase 6 */
    app_header_t new_hdr;

    new_hdr.ota_flag = OTA_FLAG_CLEAR;
    new_hdr.magic    = APP_MAGIC;
    new_hdr.size     = img_hdr.image_size;
    new_hdr.crc      = computed_crc;
    new_hdr.version  = img_hdr.version;

    HAL_FLASH_Unlock();
    flash_erase_header_sector();

    uint32_t *word_ptr = (uint32_t *)&new_hdr;
    uint32_t  hdr_addr = APP_HEADER_ADDR;

    for (uint32_t i = 0; i < sizeof(app_header_t) / 4U; i++)
    {
        flash_write_word(hdr_addr, word_ptr[i]);
        hdr_addr += 4U;
    }

    HAL_FLASH_Lock();

    BL_LOG("[OTA] Header committed. OTA complete.\r\n");

    /* Phase 7 */
    bl_backup_firmware(sizeof(ota_image_hdr_t) + img_hdr.image_size);

    return BL_OK;
}

/* ── Rollback ───────────────────────────────────────────────── */
int bl_rollback(void)
{
    ota_image_hdr_t img_hdr;
    uint8_t         chunk_buf[256];
    uint32_t        crc_state;
    uint32_t        src_addr;
    uint32_t        dst_addr;
    uint32_t        remaining;
    HAL_StatusTypeDef hal_status;

    BL_LOG("[ROLLBACK] Reading backup header...\r\n");

    W25Q_FastRead(W25Q_BACKUP_BASE + W25Q_IMG_HDR_OFFSET,
                  (uint8_t *)&img_hdr,
                  sizeof(ota_image_hdr_t));

    if (img_hdr.magic != APP_MAGIC)
    {
        BL_LOG("[ROLLBACK] FAIL: bad magic 0x%08lX\r\n", img_hdr.magic);
        return BL_ERR_BAD_MAGIC;
    }

    if (img_hdr.image_size == 0 || img_hdr.image_size > APP_MAX_SIZE)
    {
        BL_LOG("[ROLLBACK] FAIL: bad size %lu\r\n", img_hdr.image_size);
        return BL_ERR_BAD_SIZE;
    }

    BL_LOG("[ROLLBACK] Restoring v%lu (%lu bytes)...\r\n",
           img_hdr.version, img_hdr.image_size);

    HAL_FLASH_Unlock();
    hal_status = flash_erase_app_region();

    if (hal_status != HAL_OK)
    {
        HAL_FLASH_Lock();
        BL_LOG("[ROLLBACK] FAIL: erase error\r\n");   /* ✅ FIXED */
        return BL_ERR_ERASE;
    }

    crc32_init(&crc_state);

    remaining = img_hdr.image_size;
    src_addr  = W25Q_BACKUP_BASE + W25Q_FW_OFFSET;
    dst_addr  = APP_START_ADDR;

    while (remaining > 0)
    {
        uint32_t chunk = (remaining > sizeof(chunk_buf))
                         ? sizeof(chunk_buf) : remaining;

        W25Q_FastRead(src_addr, chunk_buf, chunk);
        crc32_update(&crc_state, chunk_buf, chunk);

        hal_status = flash_write_buffer(dst_addr, chunk_buf, chunk);
        if (hal_status != HAL_OK)
        {
            HAL_FLASH_Lock();
            BL_LOG("[ROLLBACK] FAIL: write error\r\n");   /* ✅ FIXED */
            return BL_ERR_WRITE;
        }

        src_addr += chunk;
        dst_addr += chunk;
        remaining -= chunk;
    }

    HAL_FLASH_Lock();

    uint32_t computed_crc = crc32_finalize(crc_state);

    if (computed_crc != img_hdr.crc)
    {
        return BL_ERR_CRC;
    }

    BL_LOG("[ROLLBACK] CRC OK: 0x%08lX\r\n", computed_crc);

    /* Commit header */
    app_header_t new_hdr;

    new_hdr.ota_flag = OTA_FLAG_CLEAR;
    new_hdr.magic    = APP_MAGIC;
    new_hdr.size     = img_hdr.image_size;
    new_hdr.crc      = computed_crc;
    new_hdr.version  = img_hdr.version;

    HAL_FLASH_Unlock();
    flash_erase_header_sector();

    uint32_t *word_ptr = (uint32_t *)&new_hdr;
    uint32_t  hdr_addr = APP_HEADER_ADDR;

    for (uint32_t i = 0; i < sizeof(app_header_t) / 4U; i++)
    {
        flash_write_word(hdr_addr, word_ptr[i]);
        hdr_addr += 4U;
    }

    HAL_FLASH_Lock();

    BL_LOG("[ROLLBACK] Complete. Header committed.\r\n");

    return BL_OK;
}
