#ifndef INC_APP_HEADER_H_
#define INC_APP_HEADER_H_

#include <stdint.h>
#include "flash_layout.h"

/*
 * ── Magic number ────────────────────────────────────────────────
 *
 * Used to verify that header is valid and not random flash data.
 * Chosen to be distinctive and unlikely to appear accidentally.
 */
#define APP_MAGIC          0xDEADFADEUL

/*
 * ── OTA flag values ─────────────────────────────────────────────
 *
 * Stored in app_header_t. Controls bootloader behavior.
 */
#define OTA_FLAG_PENDING   0xAAAAAAAAUL
#define OTA_FLAG_CLEAR     0xFFFFFFFFUL   /* erased state */

/*
 * ── Application header (internal flash) ─────────────────────────
 *
 * Located at APP_HEADER_ADDR (sector 2).
 *
 * IMPORTANT:
 * - ota_flag MUST be first field (offset 0)
 * - Allows direct read using:
 *     *(uint32_t *)APP_HEADER_ADDR
 *
 * Written word-by-word using flash_write_word()
 */
typedef struct __attribute__((packed))
{
    uint32_t ota_flag;   /* offset 0 boot loader reads this directly */
    uint32_t magic;      /* header validity check */
    uint32_t size;       /* firmware size in bytes */
    uint32_t crc;        /* CRC32 of firmware */
    uint32_t version;    /* firmware version */

} app_header_t;

/*
 * ── OTA image header (external flash) ───────────────────────────
 *
 * Stored in W25Q64 before firmware image.
 * Used during OTA to validate incoming firmware.
 *
 * No ota_flag here — external flash does not control boot logic.
 */
typedef struct __attribute__((packed))
{
    uint32_t magic;        /* must match APP_MAGIC */
    uint32_t image_size;   /* firmware size */
    uint32_t crc;          /* CRC32 of firmware */
    uint32_t version;      /* firmware version */

} ota_image_hdr_t;

#endif
