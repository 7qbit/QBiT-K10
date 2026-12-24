/* SPDX-License-Identifier: Apache-2.0 */

#include <assert.h>
#include <stdio.h>

#include "app/k10_txpower.h"

/* Example records with the shape of a factory calibration. */
static const uint8_t vhf[K10_TXP_RECORD] = {96, 90, 87, 150, 160, 144, 203, 203, 203, 0x00};
static const uint8_t uhf[K10_TXP_RECORD] = {89, 80, 90, 168, 140, 147, 208, 208, 208, 0x3F};

int main(void)
{
    /* the three calibration points are returned exactly */
    assert(K10_TXP_Bias(uhf, 1, 5, 40000000u) == 168);
    assert(K10_TXP_Bias(uhf, 1, 5, 43500000u) == 140);
    assert(K10_TXP_Bias(uhf, 1, 5, 46999990u) == 147);
    assert(K10_TXP_Bias(vhf, 0, 2, 14600000u) == 90);

    /* below the middle point the line starts at the low value */
    assert(K10_TXP_Bias(uhf, 1, 5, 43300000u) == 142);
    assert(K10_TXP_Bias(vhf, 1, 2, 14500000u) == 159);
    /* above it */
    assert(K10_TXP_Bias(uhf, 0, 5, 44500000u) == 82);

    /* outside the calibrated range the end values hold */
    assert(K10_TXP_Bias(uhf, 2, 5, 1000u) == 208);
    assert(K10_TXP_Bias(vhf, 0, 2, 20000000u) == 87);

    /* every result lies between its neighbouring points */
    for (uint32_t f = 40000000u; f <= 47000000u; f += 1250u) {
        const uint8_t bias = K10_TXP_Bias(uhf, 1, 5, f);
        assert(bias >= 140 && bias <= 168);
    }

    /* bad indices */
    assert(K10_TXP_Bias(uhf, 9, 5, 43500000u) == 80);
    assert(K10_TXP_Bias(uhf, 0, 99, 52500000u) == 80);

    assert(K10_TXP_Gain(vhf) == 0x00);
    assert(K10_TXP_Gain(uhf) == 0x3F);
    const uint8_t blank[K10_TXP_RECORD] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF};
    assert(K10_TXP_Gain(blank) == 0x3F);

    puts("k10_txpower: ok");
    return 0;
}
