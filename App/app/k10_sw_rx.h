/* Receiver settings of the Si4732 as used by the shortwave screen. No hardware
 * access: tested on the host (tools/k10tests).
 *
 * SPDX-License-Identifier: Apache-2.0 */

#ifndef APP_K10_SW_RX_H
#define APP_K10_SW_RX_H

#include <stdint.h>

/* Attenuation setting: K10_SW_ATT_AUTO leaves the gain to the AGC, 0..K10_SW_ATT_MAX
 * switch the AGC off and hold that gain index (0 = most gain, not a value in dB). */
#define K10_SW_ATT_AUTO  (-1)
#define K10_SW_ATT_MAX   37

/* How fast the AGC raises the gain again after a strong signal */
enum { K10_SW_AGC_NORMAL, K10_SW_AGC_FAST, K10_SW_AGC_SLOW, K10_SW_AGC_SPEEDS };

#define K10_SW_PROP_AGC_RELEASE  0x3703u     /* AM and SSB (IF) */
#define K10_SW_AGC_CMD_LEN       3u

/* AM/SSB_AGC_OVERRIDE command for an attenuation setting */
void K10_SW_AgcCommand(int8_t att, uint8_t cmd[K10_SW_AGC_CMD_LEN]);

/* Value of K10_SW_PROP_AGC_RELEASE */
uint16_t K10_SW_AgcRelease(uint8_t speed);

/* Value of the SSB_BFO property that receives `hz` while the chip is tuned to
 * `khz`. The chip counts it downwards: a positive value lowers the frequency. */
uint16_t K10_SW_BfoProperty(uint32_t hz, uint16_t khz);

#endif
