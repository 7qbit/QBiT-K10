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

#include <stdint.h>
#include <string.h>

#include "driver/st7565.h"
#include "ui/helper.h"
#include "ui/k10_boot.h"
#include "ui/k10_gfx.h"
#include "version.h"

// One burst of radio waves leaves the centre, the name opens behind it, then the
// version appears above a line that fills until the start is over.

#define CX      64
#define CY      24
#define WAVES   6u
#define REVEAL  45u     // the name starts to open
#define SHOWN   75u     // name complete, version visible

static void rings(unsigned tick)
{
    for (unsigned wave = 0; wave < WAVES; wave++) {
        if (tick < wave * 7u)
            continue;
        const int r = (int)((tick - wave * 7u) * 3u / 2u);  // 1.5 px per 10 ms
        const int inner = r > 0 ? (r - 1) * (r - 1) : 0, outer = (r + 1) * (r + 1);

        if (r > 76)                                         // past the corners
            continue;
        for (int y = 0; y < 56; y++)
            for (int x = 0; x < 128; x++) {
                const int d = (x - CX) * (x - CX) + (y - CY) * (y - CY);
                // the leading waves are solid, the tail and the far field dotted
                if (d >= inner && d < outer && ((wave < 3 && r < 40) || ((x + y) & 1)))
                    K10_Pixel((unsigned)x, (unsigned)y, K10_SET);
            }
    }
    if (tick < REVEAL)
        K10_Fill(CX - 2, CY - 2, 5, 5, K10_SET);            // the source
}

void UI_K10_BootFrame(unsigned tick)
{
    UI_DisplayClear();
    rings(tick);

    if (tick >= REVEAL) {
        unsigned half = (tick - REVEAL) * 64u / (SHOWN - REVEAL);
        if (half > 64u)
            half = 64u;
        // a clear band opens over the rings and uncovers the name
        K10_Fill(CX - half, 12, 2u * half, 36, K10_CLEAR);
        uint8_t name[2][128];
        memcpy(name, gFrameBuffer[2], sizeof(name));
        memset(gFrameBuffer[2], 0, sizeof(name));
        UI_PrintString(K10_FIRMWARE_NAME, 0, 127, 2, 8);
        for (unsigned line = 0; line < 2; line++)
            for (unsigned x = 0; x < 128; x++)
                if (x < CX - half || x >= CX + half)
                    gFrameBuffer[2 + line][x] = name[line][x];
        if (half < 64u && half > 0u) {                      // edges of the opening
            K10_Fill(CX - half, 14, 1, 20, K10_SET);
            K10_Fill(CX + half - 1u, 14, 1, 20, K10_SET);
        }
    }
    if (tick >= SHOWN) {
        static const char version[] = "v" K10_BLE_VERSION;
        unsigned width = (tick - SHOWN) * 96u / (K10_BOOT_TICKS - SHOWN - 15u);
        if (width > 96u)
            width = 96u;
        K10_Text(CX - K10_TextWidth(version) / 2u, 36, version);
        K10_Fill(CX - width / 2u, 47, width, 2, K10_SET);
    }
    ST7565_BlitFullScreen();
}
