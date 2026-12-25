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
