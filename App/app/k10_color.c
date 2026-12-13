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
#include "ui/k10_gfx.h"
#include "ui/ui.h"

#define BAR_X       5u
#define BAR_W       118u
#define BAR_H       14u

static bool    sActive;
static uint8_t sTarget, sChannel, sSaved[3];

static void refresh(void)
{
    K10_RgbState(0x80u, true);      // light on while editing
    gUpdateDisplay = true;
    gRequestDisplayScreen = DISPLAY_MENU;
}

// Every way out keeps the colour: EXIT, PTT and the menu timeout alike.
static void finish(void)
{
    if (memcmp(gK10Colors[sTarget], sSaved, sizeof(sSaved)) != 0)
        K10_RGB_Save();
    sActive = false;
    K10_RGB_Preview(NULL);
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
    case KEY_MENU:      // next bar
        if (held)
            return;
        gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        sChannel = (uint8_t)((sChannel + 1u) % 3u);
        refresh();
        break;
    case KEY_EXIT:      // save and back
        if (held)
            return;
        gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        finish();
        gIsInSubMenu = false;
        BACKLIGHT_TurnOn();
        gUpdateDisplay = true;
        gRequestDisplayScreen = DISPLAY_MENU;
        break;
    default:
        break;
    }
}

void K10_COLOR_Draw(void)
{
    static const char *const titles[K10_COLOR_COUNT] = { "DISPLAY COLOR", "RX COLOR", "TX COLOR" };
    char text[8];

    UI_DisplayClear();
    K10_Text(64u - K10_TextWidth(titles[sTarget]) / 2u, 0, titles[sTarget]);

    for (uint8_t c = 0; c < 3; c++) {
        const unsigned y     = 10u + c * (BAR_H + 2u);
        const uint8_t  value = gK10Colors[sTarget][c];

        K10_Frame(BAR_X, y, BAR_W, BAR_H, c == sChannel ? 2u : 1u);
        K10_Segments(BAR_X + 5u, y + 3u, BAR_W - 10u, BAR_H - 6u, value);

        // channel and level in the middle of the bar
        sprintf(text, "%c %u", "RGB"[c], value);
        const unsigned w = K10_TextWidth(text);
        const unsigned x = 64u - w / 2u;
        // cut whole segments around the label
        const unsigned s0    = BAR_X + 5u;
        const unsigned left  = s0 + (x - 3u - s0) / 6u * 6u;
        const unsigned right = s0 + ((x + w + 2u - s0) / 6u + 1u) * 6u;
        K10_Fill(left, y + 3u, right - left, BAR_H - 6u, K10_CLEAR);
        K10_Text(x, y + 3u, text);
    }
    ST7565_BlitFullScreen();
}

void K10_COLOR_Service10ms(void)
{
    if (sActive && (gScreenToDisplay != DISPLAY_MENU || !gIsInSubMenu)) {
        finish();
        K10_RgbState(0u, true);             // reapply, on/off unchanged
    }
}
