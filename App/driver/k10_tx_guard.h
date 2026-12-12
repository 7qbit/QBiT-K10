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

// Transmit lock for receive-only K10 builds: every BK4829 write passes here.
#ifndef DRIVER_K10_TX_GUARD_H
#define DRIVER_K10_TX_GUARD_H

#include <stdint.h>

static inline uint16_t K10_BlockTxBits(uint8_t Register, uint16_t Data)
{
    switch (Register)
    {
        case 0x30: return (uint16_t)(Data & ~0x0008u);  // PA gain off, TX DSP stays for beeps
        case 0x33: return (uint16_t)(Data & ~0x0020u);  // GPIO1: PA supply off
        case 0x36: return (uint16_t)(Data & ~0xFF80u);  // PA bias and PA-CTL off
        default:   return Data;
    }
}

#endif
