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

#ifndef UI_K10_BOOT_H
#define UI_K10_BOOT_H

#define K10_BOOT_TICKS 160u     // length of the animation in 10 ms ticks

// Draws and sends the frame for `tick` (0 .. K10_BOOT_TICKS).
void UI_K10_BootFrame(unsigned tick);

#endif
