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

#ifndef UI_K10_MENU_GRID_H
#define UI_K10_MENU_GRID_H

#include <stdbool.h>
#include <stdint.h>

// Menu categories as a 4 x 2 icon grid with the selected name on a prompt line
enum {
    K10_ICON_ALL, K10_ICON_GNSS, K10_ICON_CHANNELS, K10_ICON_SCAN,
    K10_ICON_KEYS, K10_ICON_DISPLAY, K10_ICON_AUDIO, K10_ICON_RADIO,
    K10_ICON_COUNT
};

void UI_K10_DrawMenuGrid(uint8_t selected);
bool UI_K10_MenuGridService10ms(bool shown);   // true: redraw for the animation

#endif
