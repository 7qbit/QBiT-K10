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
#include "ui/helper.h"
#include "ui/k10_gfx.h"
#include "ui/k10_menu_grid.h"

#define CELL_W      32u
#define ICON        16u

// animation, in 10 ms ticks
#define T_OPEN      12u     // icons wipe in from the top
#define T_LOCK      12u     // corner brackets close on the selection
#define T_ANIM      32u     // the name is typed by then
#define T_BLINK     40u
#define NONE        0xFFu

// 16 x 16, one row per word, bit 15 = left. Own artwork.
static const uint16_t kIcons[K10_ICON_COUNT][ICON] = {
    [K10_ICON_ALL] = {          // temple
        0b0000000110000000, 0b0000011111100000, 0b0001111111111000, 0b0111111111111110,
        0b1111111111111111, 0b0000000000000000, 0b0111111111111110, 0b0000000000000000,
        0b0111101111011110, 0b0011000110001100, 0b0011000110001100, 0b0011000110001100,
        0b0111101111011110, 0b0111111111111110, 0b0000000000000000, 0b1111111111111111 },
    [K10_ICON_GNSS] = {         // map pin
        0b0000011111100000, 0b0001111111111000, 0b0011111111111100, 0b0011110000111100,
        0b0111100000011110, 0b0111100000011110, 0b0111100000011110, 0b0011110000111100,
        0b0011111111111100, 0b0001111111111000, 0b0000111111110000, 0b0000011111100000,
        0b0000001111000000, 0b0000000110000000, 0b0000000000000000, 0b0001111111111000 },
    [K10_ICON_CHANNELS] = {     // stacked cards
        0b0000111111111110, 0b0000100000000010, 0b0011111111111010, 0b0010000000001010,
        0b1111111111101010, 0b1000000000101010, 0b1011111110101010, 0b1000000000101010,
        0b1011111000101110, 0b1000000000101000, 0b1011111100101000, 0b1000000000111000,
        0b1000000000100000, 0b1000000000100000, 0b1111111111100000, 0b0000000000000000 },
    [K10_ICON_SCAN] = {         // magnifier
        0b0000111110000000, 0b0011111111100000, 0b0111000001110000, 0b0110000000110000,
        0b1100000000011000, 0b1100000000011000, 0b1100000000011000, 0b1100000000011000,
        0b0110000000110000, 0b0111000001110000, 0b0011111111111000, 0b0000111110111100,
        0b0000000000011110, 0b0000000000001111, 0b0000000000000111, 0b0000000000000010 },
    [K10_ICON_KEYS] = {         // keypad
        0b0000000000000000, 0b1111011110111100, 0b1111011110111100, 0b1111011110111100,
        0b0000000000000000, 0b1111011110111100, 0b1111011110111100, 0b1111011110111100,
        0b0000000000000000, 0b1111011110111100, 0b1111011110111100, 0b1111011110111100,
        0b0000000000000000, 0b0000011110000000, 0b0000011110000000, 0b0000000000000000 },
    [K10_ICON_DISPLAY] = {      // screen
        0b0000000000000000, 0b1111111111111111, 0b1000000000000001, 0b1011000000000001,
        0b1010000000000001, 0b1000000000000001, 0b1000000000000001, 0b1000000000000001,
        0b1000000000000001, 0b1000000000000001, 0b1111111111111111, 0b0000000110000000,
        0b0000000110000000, 0b0000011111100000, 0b0001111111111000, 0b0000000000000000 },
    [K10_ICON_AUDIO] = {        // loudspeaker
        0b0000000000000000, 0b0000001100000100, 0b0000011100000010, 0b0000111100100010,
        0b0001111100010001, 0b1111111101001001, 0b1111111100101001, 0b1111111100101001,
        0b1111111100101001, 0b1111111101001001, 0b0001111100010001, 0b0000111100100010,
        0b0000011100000010, 0b0000001100000100, 0b0000000000000000, 0b0000000000000000 },
    [K10_ICON_RADIO] = {        // handheld
        0b0011000000000000, 0b0011000000000000, 0b0011000000000000, 0b0011000011000000,
        0b0011111111110000, 0b0010000000010000, 0b0010111111010000, 0b0010100001010000,
        0b0010111111010000, 0b0010000000010000, 0b0010101010010000, 0b0010000000010000,
        0b0010101010010000, 0b0010000000010000, 0b0010101010010000, 0b0011111111110000 },
};

static const char *const kNames[K10_ICON_COUNT] = {
    "All settings", "GNSS + BLE", "Channels", "Scan",
    "Keys", "Display", "Audio", "Radio",
};

static uint8_t sShown = NONE;   // selection of the last frame
static uint8_t sOpenAge, sAge, sBlink;
static bool    sCursor;

bool UI_K10_MenuGridService10ms(bool shown)
{
    bool redraw = false;

    if (!shown) {
        sShown = NONE;
        return false;
    }
    if (sShown == NONE)
        return false;
    if (sOpenAge < T_OPEN) {
        sOpenAge++;
        redraw = true;
    }
    if (sAge < T_ANIM) {
        sAge++;
        redraw = true;
    }
    if (++sBlink >= T_BLINK) {
        sBlink = 0;
        sCursor = !sCursor;
        redraw = true;
    }
    return redraw;
}

static void brackets(unsigned x, unsigned y, unsigned w, unsigned h)
{
    for (unsigned i = 0; i < 5; i++) {
        K10_Pixel(x + i, y, K10_SET);         K10_Pixel(x + w - 1u - i, y, K10_SET);
        K10_Pixel(x + i, y + h - 1u, K10_SET); K10_Pixel(x + w - 1u - i, y + h - 1u, K10_SET);
        K10_Pixel(x, y + i, K10_SET);         K10_Pixel(x + w - 1u, y + i, K10_SET);
        K10_Pixel(x, y + h - 1u - i, K10_SET); K10_Pixel(x + w - 1u, y + h - 1u - i, K10_SET);
    }
}

void UI_K10_DrawMenuGrid(uint8_t selected)
{
    if (sShown != selected) {
        if (sShown == NONE)
            sOpenAge = 0;
        sShown = selected;
        sAge = sBlink = 0;
        sCursor = true;
    }

    UI_DisplayClear();

    const unsigned reveal = 46u * sOpenAge / T_OPEN;

    for (uint8_t i = 0; i < K10_ICON_COUNT; i++) {
        const unsigned left = (i % 4u) * CELL_W;
        const unsigned top  = 4u + (i / 4u) * 23u;

        for (unsigned y = 0; y < ICON && top + y < reveal; y++)
            for (unsigned x = 0; x < ICON; x++)
                if (kIcons[i][y] & (0x8000u >> x))
                    K10_Pixel(left + 8u + x, top + y, K10_SET);
    }
    if (sOpenAge < T_OPEN)      // scan line
        K10_Fill(0, reveal, 128, 1, K10_SET);

    const unsigned left = (selected % 4u) * CELL_W + 4u;
    const unsigned top  = 1u + (selected / 4u) * 23u;

    if (sAge < T_LOCK) {
        const unsigned out = 3u - sAge / 4u;
        brackets(left - out, top - out, ICON + 8u + 2u * out, ICON + 6u + 2u * out);
    } else {                    // inverted box with rounded corners
        for (unsigned y = 0; y < ICON + 6u; y++)
            for (unsigned x = 0; x < ICON + 8u; x++)
                if (!((x == 0 || x == ICON + 7u) && (y == 0 || y == ICON + 5u)))
                    K10_Pixel(left + x, top + y, K10_XOR);
    }

    // separator, then the prompt with the name typed out
    char line[24];
    const unsigned len   = strlen(kNames[selected]);
    const unsigned typed = sAge / 2u < len ? sAge / 2u : len;

    K10_Dots(0, 46, 128, false);
    sprintf(line, "> %.*s%s", (int)typed, kNames[selected], sCursor ? "_" : "");
    K10_Text(2, 48, line);       // row 55 holds the descenders
    sprintf(line, "%u/%u", selected + 1u, (unsigned)K10_ICON_COUNT);
    K10_Text(126u - K10_TextWidth(line), 48, line);

    ST7565_BlitFullScreen();
}
