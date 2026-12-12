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

#ifndef APP_K10_COLOR_H
#define APP_K10_COLOR_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/keyboard.h"

// RGB editor of the colour menu items, live on the light
void           K10_COLOR_Begin(uint8_t target);
bool           K10_COLOR_Active(void);
void           K10_COLOR_Key(KEY_Code_t key, bool pressed, bool held);
void           K10_COLOR_Draw(void);
void           K10_COLOR_Service10ms(void);  // drops the edit if the menu is left

#endif
