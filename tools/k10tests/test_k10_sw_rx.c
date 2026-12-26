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

    /* AM codes from 1 to 6 kHz, SSB codes from 0.5 to 4 kHz, both wrap */
    static const uint8_t am[] = { 4, 5, 3, 6, 2, 1, 0 }, ssb[] = { 4, 5, 0, 1, 2, 3 };
    for (unsigned i = 0; i < sizeof(am); i++) {
        assert(K10_SW_BwNext(false, am[i], 1) == am[(i + 1) % sizeof(am)]);
        assert(K10_SW_BwNext(false, am[(i + 1) % sizeof(am)], -1) == am[i]);
    }
    for (unsigned i = 0; i < sizeof(ssb); i++) {
        assert(K10_SW_BwNext(true, ssb[i], 1) == ssb[(i + 1) % sizeof(ssb)]);
        assert(K10_SW_BwNext(true, ssb[(i + 1) % sizeof(ssb)], -1) == ssb[i]);
    }

    assert(K10_SW_SsbMode(1) == 0x9011);        /* 2.2 kHz: low pass */
    assert(K10_SW_SsbMode(4) == 0x9004);        /* 0.5 kHz: band pass */
    assert(K10_SW_SsbMode(0) == 0x9000);
    assert(K10_SW_CwPitch(4) < 500);
    assert(K10_SW_CwPitch(5) == 700);

    puts("k10_sw_rx: ok");
    return 0;
}
