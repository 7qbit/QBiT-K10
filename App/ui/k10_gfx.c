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
#include "font.h"
#include "ui/k10_gfx.h"

#define SCREEN_W    128u
#define SCREEN_H    56u

void K10_Pixel(unsigned x, unsigned y, K10_Ink_t ink)
{
    if (x >= SCREEN_W || y >= SCREEN_H)
        return;
    const uint8_t bit = (uint8_t)(1u << (y % 8u));
    uint8_t *byte = &gFrameBuffer[y / 8u][x];

    if (ink == K10_SET)
        *byte |= bit;
    else if (ink == K10_CLEAR)
        *byte &= (uint8_t)~bit;
    else
        *byte ^= bit;
}

void K10_Fill(unsigned x, unsigned y, unsigned w, unsigned h, K10_Ink_t ink)
{
    for (unsigned j = 0; j < h; j++)
        for (unsigned i = 0; i < w; i++)
            K10_Pixel(x + i, y + j, ink);
}

// every second pixel
void K10_Dots(unsigned x, unsigned y, unsigned length, bool vertical)
{
    for (unsigned i = 0; i < length; i += 2)
        K10_Pixel(vertical ? x : x + i, vertical ? y + i : y, K10_SET);
}

void K10_Frame(unsigned x, unsigned y, unsigned w, unsigned h, unsigned thickness)
{
    K10_Fill(x, y, w, thickness, K10_SET);
    K10_Fill(x, y + h - thickness, w, thickness, K10_SET);
    K10_Fill(x, y, thickness, h, K10_SET);
    K10_Fill(x + w - thickness, y, thickness, h, K10_SET);
}

unsigned K10_TextWidth(const char *text)
{
    const unsigned n = strlen(text);
    return n ? n * K10_TEXT_PITCH - 1u : 0;
}

void K10_Text(unsigned x, unsigned y, const char *text)
{
    for (; *text; text++, x += K10_TEXT_PITCH) {
        const uint8_t c = (uint8_t)*text;
        if (c <= ' ' || c > 127)
            continue;
        for (unsigned i = 0; i < 5; i++)
            for (unsigned j = 0; j < 8; j++)
                if (gFontSmallK10[c - 33][i] & (1u << j))
                    K10_Pixel(x + i, y + j, K10_SET);
    }
}

void K10_TextBold(unsigned x, unsigned y, const char *text)
{
    K10_Text(x, y, text);           // the glyphs are 4 px wide, one column to spare
    K10_Text(x + 1u, y, text);
}

// Segmented level bar: blocks of 4 px, the rest of the scale dotted
void K10_Segments(unsigned x, unsigned y, unsigned w, unsigned h, unsigned percent)
{
    const unsigned fill = percent * w / 100u;

    for (unsigned i = 0; i < w; i++) {
        if (i % 6u >= 4u)
            continue;
        for (unsigned j = 0; j < h; j++)
            if (i < fill || (i + 2u * j) % 4u == 0)
                K10_Pixel(x + i, y + j, K10_SET);
    }
}
