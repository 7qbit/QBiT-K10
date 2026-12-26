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

#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "helper/battery.h"
#include "ui/helper.h"
#include "ui/k10_gfx.h"
#include "ui/k10_sysinfo.h"
#include "version.h"

static const char *const kTabs[K10_SYSINFO_PAGES] = { "SYS", "ABOUT", "BUILD", "BAT" };

static void row(unsigned n, const char *label, const char *value)
{
    const unsigned y = 15u + n * 10u;

    K10_Text(4, y, label);
    K10_Text(124u - K10_TextWidth(value), y, value);
}

// 3 x 5 pixel font
static void tiny(unsigned x, unsigned y, const char *text)
{
    GUI_DisplaySmallest(text, (uint8_t)x, (uint8_t)y, false, true);
}

static void tabs(uint8_t active)
{
    const unsigned w = 128u / K10_SYSINFO_PAGES;

    // panel
    K10_Dots(0, 11, 128, false);
    K10_Dots(0, 55, 128, false);
    K10_Dots(0, 11, 45, true);
    K10_Dots(127, 11, 45, true);

    for (uint8_t i = 0; i < K10_SYSINFO_PAGES; i++) {
        const unsigned width = strlen(kTabs[i]) * 4u - 1u;
        const unsigned x = i * w + (w - width) / 2u;

        tiny(x, 3, kTabs[i]);
        if (i == active)
            K10_Box(x - 3u, 1, width + 6u, 9, K10_XOR);
    }
}

void UI_K10_DrawSysInfo(uint8_t page)
{
    char text[16];

    UI_DisplayClear();
    tabs(page);

    switch (page) {
    case 0:
        row(0, "Name", K10_FIRMWARE_NAME);
        row(1, "Version", K10_BLE_VERSION);
#ifdef K10_CALLSIGN
        row(2, "Call", K10_CALLSIGN);
#endif
        break;
    case 1:
        row(0, "By", "7qbit");
        row(1, "License", "Apache-2.0");
        tiny(4, 37, "FORK OF F4HWN, K10 PORT F0C");
        tiny(4, 46, "BASED ON F4HWN " VERSION_STRING_2);
        break;
    case 2:
        row(0, "Date", BuildDate);
        row(1, "Time", BuildTime);
        row(2, "Commit", BuildCommit);
#ifdef ENABLE_K10_TX
        row(3, "Transmit", "on");
#else
        row(3, "Transmit", "locked");
#endif
        break;
    default: {
        const unsigned percent = BATTERY_VoltsToPercent(gBatteryVoltageAverage);

        sprintf(text, "%u.%02uV", gBatteryVoltageAverage / 100, gBatteryVoltageAverage % 100);
        row(0, "Voltage", text);
        sprintf(text, "%u%%", percent);
        row(1, "Level", text);
        row(2, "Cell", "2600mAh");
        K10_Segments(4, 46, 120, 6, percent > 100 ? 100 : percent);
        break;
    }
    }

    ST7565_BlitFullScreen();
}
