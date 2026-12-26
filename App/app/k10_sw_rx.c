/* SPDX-License-Identifier: Apache-2.0 */

#include "app/k10_sw_rx.h"

#define AGC_OVERRIDE  0x48u

void K10_SW_AgcCommand(int8_t att, uint8_t cmd[K10_SW_AGC_CMD_LEN])
{
    if (att > K10_SW_ATT_MAX)
        att = K10_SW_ATT_MAX;

    cmd[0] = AGC_OVERRIDE;
    cmd[1] = att >= 0;                          /* AGC disabled */
    cmd[2] = att >= 0 ? (uint8_t)att : 0u;
}

uint16_t K10_SW_AgcRelease(uint8_t speed)
{
    /* 140 is the chip's default; the property accepts 4..248 */
    static const uint8_t release[K10_SW_AGC_SPEEDS] = { 140u, 24u, 248u };

    return release[speed < K10_SW_AGC_SPEEDS ? speed : K10_SW_AGC_NORMAL];
}

uint16_t K10_SW_BfoProperty(uint32_t hz, uint16_t khz)
{
    const int32_t above = (int32_t)hz - (int32_t)khz * 1000;

    return (uint16_t)(int16_t)-above;
}

#define SSB_BW_1K2      0u
#define SSB_BW_500      4u
#define SSB_BW_1K       5u

uint8_t K10_SW_BwNext(bool ssb, uint8_t code, int direction)
{
    static const uint8_t am[K10_SW_BW_AM_CODES]   = { 4, 5, 3, 6, 2, 1, 0 };   /* 1k .. 6k */
    static const uint8_t side[K10_SW_BW_SSB_CODES] = { 4, 5, 0, 1, 2, 3 };     /* .5k .. 4k */
    const uint8_t *order = ssb ? side : am;
    const unsigned count = ssb ? K10_SW_BW_SSB_CODES : K10_SW_BW_AM_CODES;
    unsigned i = 0;

    while (i < count - 1u && order[i] != code)
        i++;
    return order[(i + (direction > 0 ? 1u : count - 1u)) % count];
}

uint16_t K10_SW_SsbMode(uint8_t code)
{
    /* narrow filters work with the band pass, wider ones with the low pass */
    const bool narrow = code == SSB_BW_500 || code == SSB_BW_1K || code == SSB_BW_1K2;

    return (uint16_t)(0x9000u | (narrow ? 0x00u : 0x10u) | code);
}

uint16_t K10_SW_CwPitch(uint8_t code)
{
    return code == SSB_BW_500 ? 400u : 700u;
}
