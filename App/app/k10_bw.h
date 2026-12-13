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

#ifndef APP_K10_BW_H
#define APP_K10_BW_H

#include <stdbool.h>
#include <stdint.h>

/*
 * RX bandwidth steps of the BK4829: every RF filter width REG_43 offers. The
 * names are nominal, not measured: W and U are twice the RF value of the
 * register table, N is one more so the stock 12.5 kHz filter reads N 9k.
 * The two standard steps are the values the stock K10 firmware 8.02.16 writes,
 * and transmit always uses those: 25 kHz raster for W, 12.5 kHz for N and U.
 */
#define K10_BW_COUNT       14u
#define K10_BW_STD_WIDE    4u     // REG_43 = 0x3028
#define K10_BW_STD_NARROW  9u     // REG_43 = 0x4048

/* `stored` is step + 1, 0 for none (the channel record byte, or 0xFF when it
 * was erased). A step only counts while it agrees with the wide / narrow bit,
 * which other tools still write on their own. */
uint8_t  K10_BW_Resolve(uint8_t stored, bool narrow);
bool     K10_BW_IsNarrow(uint8_t step);
uint16_t K10_BW_Register(uint8_t step);
void     K10_BW_Name(char *s, uint8_t step, bool spaced);   // "W 14k" / "W14k"

#endif
