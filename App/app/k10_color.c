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

#include <string.h>

#include "app/k10_color.h"
#include "app/menu.h"
#include "ui/menu.h"
#include "audio.h"
#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/k10_rgb.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "misc.h"
#include "ui/helper.h"
#include "ui/ui.h"

#define BAR_X       12u
#define BAR_WIDTH   90u

static bool    sActive;
static uint8_t sTarget, sChannel, sSaved[3];

static void refresh(void)
{
    K10_RgbState(0x80u, true);      // light on while editing
    gUpdateDisplay = true;
    gRequestDisplayScreen = DISPLAY_MENU;
}

static void finish(bool keep)
{
    if (!keep)
        memcpy(gK10Colors[sTarget], sSaved, sizeof(sSaved));
    else if (memcmp(gK10Colors[sTarget], sSaved, sizeof(sSaved)) != 0)
        K10_RGB_Save();
    sActive = false;
    gIsInSubMenu = false;
    K10_RGB_Preview(NULL);
    BACKLIGHT_TurnOn();
    gUpdateDisplay = true;
    gRequestDisplayScreen = DISPLAY_MENU;
}

void K10_COLOR_Begin(uint8_t target)
{
    sTarget  = target;
    sChannel = 0;
    memcpy(sSaved, gK10Colors[target], sizeof(sSaved));
    sActive  = true;
    K10_RGB_Preview(gK10Colors[target]);
    refresh();
}

bool K10_COLOR_Active(void) { return sActive; }

void K10_COLOR_Key(KEY_Code_t key, bool pressed, bool held)
{
    if (!pressed)
        return;

    uint8_t *value = &gK10Colors[sTarget][sChannel];
    const int step = held ? 5 : 1;

    switch (key) {
    case KEY_UP:        // right
    case KEY_DOWN: {    // left
        int v = *value + (key == KEY_UP ? step : -step);
        *value = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        refresh();
        break;
    }
    case KEY_MENU:      // next channel, after blue: save
        if (held)
            return;
        gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        if (++sChannel < 3)
            refresh();
        else
            finish(true);
        break;
    case KEY_EXIT:      // discard
        if (held)
            return;
        gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        finish(false);
        break;
    default:
        break;
    }
}

void K10_COLOR_Draw(void)
{
    static const char *const titles[K10_COLOR_COUNT] = { "DISPLAY COLOR", "RX COLOR", "TX COLOR" };
    char text[4];

    UI_DisplayClear();
    UI_PrintStringSmallBold(titles[sTarget], 0, 127, 0);

    for (uint8_t c = 0; c < 3; c++) {
        const uint8_t line  = (uint8_t)(2u * c + 1u);
        const uint8_t value = gK10Colors[sTarget][c];
        const uint8_t fill  = (uint8_t)(value * BAR_WIDTH / 100u);

        text[0] = "RGB"[c];
        text[1] = '\0';
        UI_PrintStringSmallNormal(text, 2, 0, line);
        if (c == sChannel)
            for (uint8_t x = 0; x < 10; x++)
                gFrameBuffer[line][x] ^= 0x7F;

        // frame, then the filled part
        gFrameBuffer[line][BAR_X - 1u]         = 0x7F;
        gFrameBuffer[line][BAR_X + BAR_WIDTH]  = 0x7F;
        for (uint8_t x = 0; x < BAR_WIDTH; x++)
            gFrameBuffer[line][BAR_X + x] = x < fill ? 0x7F : 0x41;

        sprintf(text, "%3u", value);
        UI_PrintStringSmallNormal(text, 106, 0, line);
    }
    UI_PrintStringSmallNormal("MENU: next/save", 0, 127, 6);
    ST7565_BlitFullScreen();
}

void K10_COLOR_Service10ms(void)
{
    if (sActive && (gScreenToDisplay != DISPLAY_MENU || !gIsInSubMenu)) {
        memcpy(gK10Colors[sTarget], sSaved, sizeof(sSaved));
        sActive = false;
        K10_RGB_Preview(NULL);
        K10_RgbState(0u, true);             // reapply, on/off unchanged
    }
}
