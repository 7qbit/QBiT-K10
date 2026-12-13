/* Host test for the K10 bandwidth table: see run.sh */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app/k10_bw.h"

int main(void)
{
    char s[8];

    /* standard steps are the stock register values */
    assert(K10_BW_Register(K10_BW_STD_WIDE) == 0x3028);
    assert(K10_BW_Register(K10_BW_STD_NARROW) == 0x4048);
    assert(!K10_BW_IsNarrow(K10_BW_STD_WIDE) && K10_BW_IsNarrow(K10_BW_STD_NARROW));

    /* legacy and erased channel bytes fall back to the standard step */
    for (unsigned stored = 0; stored < 256; stored++) {
        for (unsigned narrow = 0; narrow < 2; narrow++) {
            const uint8_t step = K10_BW_Resolve((uint8_t)stored, narrow);
            assert(step < K10_BW_COUNT && K10_BW_IsNarrow(step) == narrow);
            if (stored == 0 || stored > K10_BW_COUNT)
                assert(step == (narrow ? K10_BW_STD_NARROW : K10_BW_STD_WIDE));
        }
    }

    /* every step survives a save and load */
    for (uint8_t i = 0; i < K10_BW_COUNT; i++) {
        assert(K10_BW_Resolve(i + 1u, K10_BW_IsNarrow(i)) == i);
        for (uint8_t j = 0; j < i; j++)
            assert(K10_BW_Register(i) != K10_BW_Register(j));
    }

    K10_BW_Name(s, 0, true);
    assert(!strcmp(s, "W 22k"));
    K10_BW_Name(s, K10_BW_STD_NARROW, false);
    assert(!strcmp(s, "N9k"));
    K10_BW_Name(s, K10_BW_COUNT - 1u, true);
    assert(!strcmp(s, "U 4k"));

    puts("k10_bw: ok");
    return 0;
}
