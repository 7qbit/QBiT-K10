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

#ifndef APP_K10_SW_H
#define APP_K10_SW_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/keyboard.h"

// Shortwave receiver (Si4732), the second half of the radio screen next to
// broadcast FM
enum { K10_SW_AM, K10_SW_LSB, K10_SW_USB, K10_SW_CW, K10_SW_MODES };

#define K10_SW_PARAMS 5

int  K10_SW_Seeking(void);      // station search: direction, 0 when off
void K10_SW_Service10ms(void);
bool K10_SW_SeekFound(void);    // the search rests on a station
#define K10_SW_BANDS 7      // LW, MW, SW, 40 m, 20 m, 15 m, 10 m

typedef struct {
    uint32_t hz;
    uint8_t  mode;
    uint8_t  rssi, snr;          // dBuV, dB
    uint16_t stepHz;
    const char *bandwidth;
    bool     loading;            // the chip is restarting (SSB needs a patch)
} K10_SW_State_t;

const K10_SW_State_t *K10_SW_State(void);
unsigned K10_SW_Band(void);
void K10_SW_EntryTimeout(void);      // apply what was typed
int  K10_SW_Param(void);             // parameter A/B selected, -1: none (BW STEP BFO SHIFT RIT)
void K10_SW_ParamText(unsigned i, char *out);   // its value, 8 characters at most          // tab of the tuned frequency

bool K10_SW_IsSelected(void);        // the radio screen shows shortwave, not FM
bool K10_SW_Choose(bool shortwave);  // remember it; false: no Si4732 on this radio
bool K10_SW_Select(bool shortwave);  // switch the open radio screen over
void K10_SW_Enter(void);             // the user opens shortwave: begin in AM
void K10_SW_Start(void);             // power the chip and tune
void K10_SW_Stop(void);              // power it down, keep the selection
void K10_SW_Save(void);              // write the settings if they changed
void K10_SW_ProcessKeys(KEY_Code_t key, bool pressed, bool held, bool extraKey);
void K10_SW_Update500ms(void);       // signal meter, delayed save
void K10_SW_SignalInvalid(void);     // a typed frequency was out of range (FM too)
bool K10_SW_InvalidShown(void);

#endif
