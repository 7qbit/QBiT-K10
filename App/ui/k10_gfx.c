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
#include "ui/helper.h"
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

void K10_Box(unsigned x, unsigned y, unsigned w, unsigned h, K10_Ink_t ink)
{
    K10_Fill(x + 1u, y, w - 2u, 1, ink);
    K10_Fill(x, y + 1u, w, h - 2u, ink);
    K10_Fill(x + 1u, y + h - 1u, w - 2u, 1, ink);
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

static void text(unsigned x, unsigned y, const char *s, const uint8_t *font)
{
    for (; *s; s++, x += K10_TEXT_PITCH) {
        const char one[2] = { *s, '\0' };
        uint8_t columns[FONT_SMALL_WIDTH + 2u] = { 0 };   // glyph from column 1

        UI_PrintStringBuffer(one, columns, font);
        for (unsigned i = 0; i < FONT_SMALL_WIDTH; i++)
            for (unsigned j = 0; j < 8; j++)
                if (columns[i + 1u] & (1u << j))
                    K10_Pixel(x + i, y + j, K10_SET);
    }
}

void K10_Text(unsigned x, unsigned y, const char *s)
{
    text(x, y, s, FONT_SMALL_NORMAL);
}

void K10_TextBold(unsigned x, unsigned y, const char *s)
{
    text(x, y, s, FONT_SMALL_BOLD);
}

// one byte per row, the leftmost pixel is bit (width - 1)
typedef struct {
    char    c;
    uint8_t width;
    uint8_t rows[6];
} midGlyph_t;

static const midGlyph_t kMid[] = {
    { '0', 4, { 0x6, 0x9, 0x9, 0x9, 0x9, 0x6 } },
    { '1', 4, { 0x2, 0x6, 0x2, 0x2, 0x2, 0x7 } },
    { '2', 4, { 0x6, 0x9, 0x1, 0x2, 0x4, 0xF } },
    { '3', 4, { 0xE, 0x1, 0x6, 0x1, 0x1, 0xE } },
    { '4', 4, { 0x2, 0x6, 0xA, 0xF, 0x2, 0x2 } },
    { '5', 4, { 0xF, 0x8, 0xE, 0x1, 0x1, 0xE } },
    { '6', 4, { 0x6, 0x8, 0xE, 0x9, 0x9, 0x6 } },
    { '7', 4, { 0xF, 0x1, 0x2, 0x2, 0x4, 0x4 } },
    { '8', 4, { 0x6, 0x9, 0x6, 0x9, 0x9, 0x6 } },
    { '9', 4, { 0x6, 0x9, 0x9, 0x7, 0x1, 0x6 } },
    { '.', 2, { 0x0, 0x0, 0x0, 0x0, 0x3, 0x3 } },
    { '<', 4, { 0x1, 0x2, 0x4, 0x4, 0x2, 0x1 } },
    { 'F', 4, { 0xF, 0x8, 0xE, 0x8, 0x8, 0x8 } },
    { 'V', 4, { 0x9, 0x9, 0x9, 0x9, 0x6, 0x6 } },
    { 'v', 4, { 0x0, 0x0, 0x9, 0x9, 0x6, 0x6 } },
};

static const midGlyph_t *midGlyph(char c)
{
    for (unsigned i = 0; i < sizeof(kMid) / sizeof(kMid[0]); i++)
        if (kMid[i].c == c)
            return &kMid[i];
    return NULL;
}

// characters without a glyph are skipped
void K10_TextMid(unsigned x, unsigned y, const char *s)
{
    for (; *s; s++) {
        const midGlyph_t *g = midGlyph(*s);

        if (g == NULL)
            continue;
        for (unsigned j = 0; j < 6u; j++)
            for (unsigned i = 0; i < g->width; i++)
                if (g->rows[j] & (1u << (g->width - 1u - i)))
                    K10_Pixel(x + i, y + j, K10_SET);
        x += g->width + 1u;
    }
}

unsigned K10_TextMidWidth(const char *s)
{
    unsigned width = 0;

    for (; *s; s++) {
        const midGlyph_t *g = midGlyph(*s);

        if (g != NULL)
            width += g->width + 1u;
    }
    return width ? width - 1u : 0;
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
