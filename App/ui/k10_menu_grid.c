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

#include "driver/st7565.h"
#include "ui/helper.h"
#include "ui/k10_menu_grid.h"

#define CELL_W      32u
#define ICON        16u

// 16 x 16, one row per word, bit 15 = left. Own artwork.
static const uint16_t kIcons[K10_ICON_COUNT][ICON] = {
    [K10_ICON_ALL] = {          // list
        0b0000000000000000, 0b0111001111111110, 0b0111001111111110, 0b0111000000000000,
        0b0000000000000000, 0b0000000000000000, 0b0111001111111110, 0b0111001111111110,
        0b0111000000000000, 0b0000000000000000, 0b0000000000000000, 0b0111001111111110,
        0b0111001111111110, 0b0111000000000000, 0b0000000000000000, 0b0000000000000000 },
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

static void pixel_xor(unsigned x, unsigned y)
{
    gFrameBuffer[y / 8u][x] ^= (uint8_t)(1u << (y % 8u));
}

void UI_K10_DrawMenuGrid(uint8_t selected)
{
    UI_DisplayClear();

    for (uint8_t i = 0; i < K10_ICON_COUNT; i++) {
        const unsigned left = (i % 4u) * CELL_W;
        const unsigned top  = 4u + (i / 4u) * 23u;

        for (unsigned y = 0; y < ICON; y++)
            for (unsigned x = 0; x < ICON; x++)
                if (kIcons[i][y] & (0x8000u >> x))
                    pixel_xor(left + 8u + x, top + y);

        if (i == selected)      // inverted box with rounded corners
            for (unsigned y = 0; y < ICON + 6u; y++)
                for (unsigned x = 0; x < ICON + 8u; x++)
                    if (!((x == 0 || x == ICON + 7u) && (y == 0 || y == ICON + 5u)))
                        pixel_xor(left + 4u + x, top - 3u + y);
    }

    // bottom bar with the name
    UI_PrintStringSmallNormal(kNames[selected], 0, 127, 6);
    for (unsigned x = 0; x < 128u; x++)
        gFrameBuffer[6][x] ^= 0xFF;

    ST7565_BlitFullScreen();
}
