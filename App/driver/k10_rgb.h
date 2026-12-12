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

#ifndef DRIVER_K10_RGB_H
#define DRIVER_K10_RGB_H

#include <stdint.h>

// K10 RGB light (LCD backlight and RX/TX indicator), levels 0..100
enum { K10_COLOR_DISPLAY, K10_COLOR_RX, K10_COLOR_TX, K10_COLOR_COUNT, K10_COLOR_OFF = K10_COLOR_COUNT };

// PWM period at 48 MHz (13.2 kHz). TIM3 (blue) also clocks the audio capture.
#define K10_RGB_PWM_ARR 3636u

extern uint8_t gK10Colors[K10_COLOR_COUNT][3];

void K10_RGB_Init(void);                      // PWM timers and pins
void K10_RGB_Load(void);                      // colours from the SPI flash
void K10_RGB_Save(void);
void K10_RGB_Preview(const uint8_t *rgb);     // shown instead of any colour; NULL ends it
void K10_RGB_Output(uint8_t color);           // K10_COLOR_*

#endif
