/* SPDX-License-Identifier: Apache-2.0 */

#include "app/k10_txpower.h"

#define GAIN_MAX 0x3Fu

/* Frequencies of the three calibration points per band, in 10 Hz
 * (stock tables at 0x0801E670, 0x0801E6A8 and 0x0801E68C). */
static const struct {
    uint32_t low, mid, high;
} points[K10_TXP_BANDS] = {
    {  2500000u,  5000000u,  7600000u },
    { 10800000u, 12200000u, 13599990u },
    { 13600000u, 14600000u, 17399990u },
    { 17400000u, 26200000u, 34999990u },
    { 35000000u, 37500000u, 39999990u },
    { 40000000u, 43500000u, 46999990u },
    { 47000000u, 52500000u, 58000000u },
};

/* Linear between (f0, v0) and (f1, v1), f0 <= f <= f1. Frequencies are reduced
 * to kHz so the product stays within 32 bits. */
static uint8_t interpolate(uint8_t v0, uint8_t v1, uint32_t f0, uint32_t f1, uint32_t f)
{
    const int32_t offset = (int32_t)((f - f0) / 100u);
    const int32_t span   = (int32_t)((f1 - f0) / 100u);

    return (uint8_t)(v0 + ((int32_t)v1 - v0) * offset / span);
}

uint8_t K10_TXP_Bias(const uint8_t record[K10_TXP_RECORD], unsigned level,
                     unsigned band, uint32_t frequency)
{
    if (level > 2u)
        level = 0u;                 /* fail to the lowest power */
    if (band >= K10_TXP_BANDS)
        band = K10_TXP_BANDS - 1u;

    const uint8_t *bias = &record[level * 3u];

    if (frequency <= points[band].low)
        return bias[0];
    if (frequency >= points[band].high)
        return bias[2];
    if (frequency <= points[band].mid)
        return interpolate(bias[0], bias[1], points[band].low, points[band].mid, frequency);

    return interpolate(bias[1], bias[2], points[band].mid, points[band].high, frequency);
}

uint8_t K10_TXP_Gain(const uint8_t record[K10_TXP_RECORD])
{
    const uint8_t gain = record[9];

    return gain > GAIN_MAX ? GAIN_MAX : gain;
}
