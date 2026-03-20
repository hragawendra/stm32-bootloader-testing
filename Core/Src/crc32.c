#include "crc32.h"

void crc32_init(uint32_t *state)
{
    *state = CRC32_INIT;
}

uint32_t crc32_finalize(uint32_t state)
{
    return state ^ CRC32_XOROUT;
}

void crc32_update(uint32_t *state, const uint8_t *data, uint32_t len)
{
    uint32_t crc = *state;

    for (uint32_t i = 0; i < len; i++)
    {
        crc ^= (uint32_t)data[i];

        for (int bit = 0; bit < 8; bit++)
        {
            if (crc & 1U)
                crc = (crc >> 1) ^ CRC32_POLY;
            else
                crc >>= 1;
        }
    }

    *state = crc;
}

uint32_t crc32_calculate(const uint8_t *data, uint32_t length)
{
    uint32_t state;

    crc32_init(&state);
    crc32_update(&state, data, length);
    return crc32_finalize(state);
}
