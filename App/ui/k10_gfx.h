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

#ifndef UI_K10_GFX_H
#define UI_K10_GFX_H

#include <stdbool.h>
#include <stdint.h>

// Pixel drawing on the 128 x 56 frame buffer; off-screen pixels are dropped
typedef enum { K10_SET, K10_CLEAR, K10_XOR } K10_Ink_t;

#define K10_TEXT_PITCH 7u

void     K10_Pixel(unsigned x, unsigned y, K10_Ink_t ink);
void     K10_Fill(unsigned x, unsigned y, unsigned w, unsigned h, K10_Ink_t ink);
void     K10_Box(unsigned x, unsigned y, unsigned w, unsigned h, K10_Ink_t ink);   // Fill without the corners
void     K10_Dots(unsigned x, unsigned y, unsigned length, bool vertical);
void     K10_Frame(unsigned x, unsigned y, unsigned w, unsigned h, unsigned thickness);
void     K10_Text(unsigned x, unsigned y, const char *text);
void     K10_TextBold(unsigned x, unsigned y, const char *text);
unsigned K10_TextWidth(const char *text);
// 6 px high, between the 3 x 5 font and K10_Text; only "0-9 . < F V v"
void     K10_TextMid(unsigned x, unsigned y, const char *text);
unsigned K10_TextMidWidth(const char *text);
void     K10_Segments(unsigned x, unsigned y, unsigned w, unsigned h, unsigned percent);

#endif
