#include <assert.h>
#include <stdio.h>

#include "app/k10_sw_rx.h"

static void agc(int8_t att, uint8_t disabled, uint8_t index)
{
    uint8_t cmd[K10_SW_AGC_CMD_LEN];

    K10_SW_AgcCommand(att, cmd);
    assert(cmd[0] == 0x48 && cmd[1] == disabled && cmd[2] == index);
}

int main(void)
{
    agc(K10_SW_ATT_AUTO, 0, 0);
    agc(0, 1, 0);                               /* manual, full gain */
    agc(12, 1, 12);
    agc(K10_SW_ATT_MAX, 1, K10_SW_ATT_MAX);
    agc(100, 1, K10_SW_ATT_MAX);

    assert(K10_SW_AgcRelease(K10_SW_AGC_NORMAL) == 140);
    assert(K10_SW_AgcRelease(K10_SW_AGC_FAST) < K10_SW_AgcRelease(K10_SW_AGC_NORMAL));
    assert(K10_SW_AgcRelease(K10_SW_AGC_SLOW) > K10_SW_AgcRelease(K10_SW_AGC_NORMAL));
    assert(K10_SW_AgcRelease(200) == 140);

    /* above the tuned kHz the property is negative, below it positive */
    assert(K10_SW_BfoProperty(7100000u, 7100) == 0);
    assert((int16_t)K10_SW_BfoProperty(7100300u, 7100) == -300);
    assert((int16_t)K10_SW_BfoProperty(7099600u, 7100) == 400);
    assert((int16_t)K10_SW_BfoProperty(29999999u, 30000) == 1);

    puts("k10_sw_rx: ok");
    return 0;
}
