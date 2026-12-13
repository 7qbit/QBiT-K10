/* Copyright 2026 7qbit
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

#include "app/k10_bw.h"

/* REG_43: <14:12> RF filter, <11:9> weak signal filter (stock: narrowest),
 * <8:6> AF TX low pass, <5:4> mode (25k doubles the RF filter), <3> set. */
#define REG43(rf, af, mode) ((uint16_t)((rf) << 12 | (af) << 6 | (mode) << 4 | 1u << 3))
#define WIDE(rf)   REG43(rf, 0u, 2u)
#define NARROW(rf) REG43(rf, 1u, 0u)
#define ULTRA(rf)  REG43(rf, 1u, 1u)

#define FIRST_ULTRA 10u

static const uint16_t kRegister[K10_BW_COUNT] = {
    WIDE(7u), WIDE(6u), WIDE(5u), WIDE(4u), WIDE(3u), WIDE(2u),
    NARROW(7u), NARROW(6u), NARROW(5u), NARROW(4u),
    ULTRA(3u), ULTRA(2u), ULTRA(1u), ULTRA(0u),
};

static const uint8_t kKhz[K10_BW_COUNT] = { 22, 20, 18, 16, 14, 12, 12, 11, 10, 9, 7, 6, 5, 4 };

bool K10_BW_IsNarrow(uint8_t step)
{
    return step > K10_BW_STD_WIDE + 1u;     // W 12k is the last wide step
}

uint8_t K10_BW_Resolve(uint8_t stored, bool narrow)
{
    const uint8_t step = (uint8_t)(stored - 1u);    // 0 wraps out of range

    if (step < K10_BW_COUNT && K10_BW_IsNarrow(step) == narrow)
        return step;
    return narrow ? K10_BW_STD_NARROW : K10_BW_STD_WIDE;
}

uint16_t K10_BW_Register(uint8_t step)
{
    return kRegister[step < K10_BW_COUNT ? step : K10_BW_STD_WIDE];
}

void K10_BW_Name(char *s, uint8_t step, bool spaced)
{
    if (step >= K10_BW_COUNT)
        step = K10_BW_STD_WIDE;

    const unsigned khz = kKhz[step];

    *s++ = step >= FIRST_ULTRA ? 'U' : K10_BW_IsNarrow(step) ? 'N' : 'W';
    if (spaced)
        *s++ = ' ';
    if (khz >= 10u)
        *s++ = (char)('0' + khz / 10u);
    *s++ = (char)('0' + khz % 10u);
    *s++ = 'k';
    *s = '\0';
}
