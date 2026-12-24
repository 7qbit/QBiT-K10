/* TX power amplifier settings of the UV-K10 Pro, derived from the factory
 * calibration the way the stock firmware 8.02.16 does it. No hardware access:
 * tested on the host (tools/k10tests).
 *
 * SPDX-License-Identifier: Apache-2.0 */

#ifndef APP_K10_TXPOWER_H
#define APP_K10_TXPOWER_H

#include <stdint.h>

#define K10_TXP_BANDS   7u
/* One record per band at 0x0200A8 + band * 16: bias for LOW, MID and HIGH
 * (three frequency points each), then the PA gain byte (stock 0x08005A38). */
#define K10_TXP_RECORD  10u

/* PA bias for one power level (0 LOW, 1 MID, 2 HIGH) at a frequency in 10 Hz. */
uint8_t K10_TXP_Bias(const uint8_t record[K10_TXP_RECORD], unsigned level,
                     unsigned band, uint32_t frequency);

/* REG_36 gain field (stock 0x08018496). */
uint8_t K10_TXP_Gain(const uint8_t record[K10_TXP_RECORD]);

#endif
