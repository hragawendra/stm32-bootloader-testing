#ifndef INC_CRC32_H_
#define INC_CRC32_H_

#include <stdint.h>

#define CRC32_POLY    0xEDB88320UL
#define CRC32_INIT    0xFFFFFFFFUL
#define CRC32_XOROUT  0xFFFFFFFFUL

/*
 * CRC-32/ISO-HDLC parameters:
 *   Polynomial:    0xEDB88320 (reflected form of 0x04C11DB7)
 *   Initial value: 0xFFFFFFFF
 *   Final XOR:     0xFFFFFFFF
 *
 * Compatible with Python binascii.crc32() and standard tools.
 * Both interfaces produce identical results for the same data.
 */

/* ── Single-buffer interface ─────────────────────────────────────
 * Use when all data is available at once.
 * Used by bootloader_is_app_valid() over memory-mapped flash.
 */
uint32_t crc32_calculate(const uint8_t *data, uint32_t length);

/* ── Streaming interface ─────────────────────────────────────────
 * Use when data arrives in chunks.
 * Used by OTA engine processing 256-byte reads.
 *
 * Usage pattern:
 *   uint32_t state;
 *   crc32_init(&state);
 *   while (more_data)
 *       crc32_update(&state, chunk, chunk_len);
 *   uint32_t result = crc32_finalize(state);
 */
void     crc32_init(uint32_t *state);
void     crc32_update(uint32_t *state, const uint8_t *data, uint32_t len);
uint32_t crc32_finalize(uint32_t state);

#endif
