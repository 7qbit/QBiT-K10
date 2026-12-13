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

#include "app/action.h"
#include "app/fm.h"
#include "app/generic.h"
#include "app/k10_proto.h"
#include "app/k10_sw.h"
#include "audio.h"
#include "driver/bk4819.h"
#include "driver/py25q16.h"
#include "driver/si4732.h"
#include "misc.h"
#include "ui/fmradio.h"
#include "ui/inputbox.h"
#include "ui/ui.h"

#define SW_ADDR        0x0E0F30u     // behind the K10 RGB record
#define SW_MAGIC       0x5Au
#define SW_MIN_HZ      150000u
#define SW_MAX_HZ      30000000u
#define CW_PITCH_HZ    700u
#define SAVE_DELAY     6u            // 3 s after the last change, in 500 ms ticks

typedef struct {
    uint8_t  magic, selected, mode;
    uint8_t  stepAm, stepSsb, bwAm, bwSsb;
    uint32_t hz;
} __attribute__((packed)) sw_record_t;

typedef enum { CHIP_OFF, CHIP_AM, CHIP_SSB } chip_t;

static const uint16_t kStepAm[]  = { 1000, 5000, 9000, 10000 };
static const uint16_t kStepSsb[] = { 10, 50, 100, 500, 1000, 5000 };
// filter codes of the chip: AM 0..6, SSB and CW 0..5
static const char kBwAm[7][4]  = { "6k", "4k", "3k", "2k", "1k", "1.8", "2.5" };
static const char kBwSsb[6][4] = { "1.2", "2.2", "3k", "4k", ".5k", "1k" };
// shortwave broadcast and amateur bands, kHz
static const uint16_t kBands[] = { 531, 1810, 3500, 3900, 5900, 7000, 7200, 9400,
                                   11600, 14000, 15100, 17480, 18068, 21000, 21450,
                                   24890, 25670, 28000 };

static sw_record_t    sCfg;
static bool           sLoaded;
static chip_t         sChip;
static uint8_t        sSaveTicks;
static K10_SW_State_t sState;

static bool is_ssb(void) { return sCfg.mode != K10_SW_AM; }

static void load(void)
{
    if (sLoaded)
        return;
    sLoaded = true;
    PY25Q16_ReadBuffer(SW_ADDR, &sCfg, sizeof(sCfg));
    if (sCfg.magic != SW_MAGIC || sCfg.mode >= K10_SW_MODES || sCfg.stepAm >= ARRAY_SIZE(kStepAm)
        || sCfg.stepSsb >= ARRAY_SIZE(kStepSsb) || sCfg.bwAm >= ARRAY_SIZE(kBwAm)
        || sCfg.bwSsb >= ARRAY_SIZE(kBwSsb) || sCfg.hz < SW_MIN_HZ || sCfg.hz > SW_MAX_HZ)
        sCfg = (sw_record_t){ SW_MAGIC, 0, K10_SW_AM, 1, 2, 0, 1, 9650000u };
}

static void changed(void)
{
    sSaveTicks = SAVE_DELAY;
    gUpdateDisplay = true;
}

void K10_SW_Save(void)
{
    sw_record_t stored;

    if (!sLoaded)
        return;
    sSaveTicks = 0;
    PY25Q16_ReadBuffer(SW_ADDR, &stored, sizeof(stored));
    if (memcmp(&stored, &sCfg, sizeof(sCfg)) != 0)
        PY25Q16_WriteBuffer(SW_ADDR, &sCfg, sizeof(sCfg), false);
}

const K10_SW_State_t *K10_SW_State(void)
{
    load();
    sState.hz        = sCfg.hz;
    sState.mode      = sCfg.mode;
    sState.stepHz    = is_ssb() ? kStepSsb[sCfg.stepSsb] : kStepAm[sCfg.stepAm];
    sState.bandwidth = is_ssb() ? kBwSsb[sCfg.bwSsb] : kBwAm[sCfg.bwAm];
    return &sState;
}

bool K10_SW_IsSelected(void)
{
    load();
    return sCfg.selected;
}

static void set_bandwidth(void)
{
    if (is_ssb())
        SI4732_SetProperty(0x0101, (uint16_t)(0x9010u | sCfg.bwSsb));   // AVC on, AFC off
    else
        SI4732_SetProperty(0x3102, (uint16_t)(0x0100u | sCfg.bwAm));    // with line noise filter
}

static void tune(void)
{
    // CW is received as USB, tuned low so that the carrier becomes a tone
    const uint32_t hz = sCfg.hz - (sCfg.mode == K10_SW_CW ? CW_PITCH_HZ : 0u);
    const uint16_t khz = (uint16_t)((hz + (is_ssb() ? 500u : 0u)) / 1000u);
    uint8_t cmd[6] = { 0x40, 0x01, (uint8_t)(khz >> 8), (uint8_t)khz, 0, 0 };

    if (is_ssb()) {
        SI4732_SetProperty(0x0100, (uint16_t)(int16_t)((int32_t)hz - (int32_t)khz * 1000));  // BFO
        cmd[1] = sCfg.mode == K10_SW_LSB ? 0x40 : 0x80;
        cmd[5] = khz >= 1800u;
    }
    SI4732_Io(cmd, is_ssb() ? 6 : 5, NULL, 0, 100);
}

// AM and SSB need different firmware in the chip, the SSB modes share one
static void configure(void)
{
    const chip_t wanted = is_ssb() ? CHIP_SSB : CHIP_AM;

    if (sChip != wanted) {
        static const uint8_t powerUpSsb[3] = { 0x01, 0x31, 0x05 };
        const uint16_t refclk = K10_PROTO_SiRefclk();

        sState.loading = true;                      // shown while we block
        if (gScreenToDisplay == DISPLAY_FM)
            UI_DisplayFM();
        if (sChip != CHIP_OFF)
            SI4732_PowerDown();
        sChip = CHIP_OFF;
        const bool ok = wanted == CHIP_AM
                        ? SI4732_PowerUp(1, refclk)
                        : SI4732_Io(powerUpSsb, sizeof(powerUpSsb), NULL, 0, 800) && SI4732_LoadSsbPatch();
        sState.loading = false;
        gUpdateDisplay = true;
        if (!ok)
            return;
        if (wanted == CHIP_SSB) {
            static const uint8_t gpio[2] = { 0x80, 0x04 }, antenna[2] = { 0x81, 0x04 };

            SI4732_SetProperty(0x4000, 63);          // volume
            SI4732_Io(gpio, sizeof(gpio), NULL, 0, 20);
            SI4732_Io(antenna, sizeof(antenna), NULL, 0, 20);
            SI4732_SetProperty(0x3302, 0);           // soft mute off
            SI4732_SetProperty(0x3103, 0x7800);
            SI4732_SetProperty(0x0201, refclk);
        }
        sChip = wanted;
    }
    set_bandwidth();
    tune();
}

void K10_SW_Start(void)
{
    load();
    BK4819_SetAF(BK4819_AF_MUTE);       // the Si4732 owns the speaker
    configure();
}

void K10_SW_Stop(void)
{
    if (sChip != CHIP_OFF)
        SI4732_PowerDown();
    sChip = CHIP_OFF;
}

bool K10_SW_Choose(bool shortwave)
{
    load();
    if (shortwave && !SI4732_Detect())
        return false;
    sCfg.selected = shortwave;
    K10_SW_Save();
    return true;
}

bool K10_SW_Select(bool shortwave)
{
    if (!K10_SW_Choose(shortwave))
        return false;
    gInputBoxIndex = 0;
    gAskToSave = gAskToDelete = false;
    FM_Silence();
    FM_Start();
    gRequestDisplayScreen = DISPLAY_FM;
    gUpdateDisplay = true;
    return true;
}

static void retune(uint32_t hz)
{
    sCfg.hz = hz;
    if (sChip != CHIP_OFF)
        tune();
    changed();
}

static void step(int direction)
{
    const uint16_t size = is_ssb() ? kStepSsb[sCfg.stepSsb] : kStepAm[sCfg.stepAm];
    uint32_t hz = sCfg.hz;

    // snap to the step grid, wrap at the ends
    if (direction > 0)
        hz = (hz / size + 1u) * size;
    else
        hz = (hz % size) ? (hz / size) * size : hz - size;
    if (hz < SW_MIN_HZ)
        hz = SW_MAX_HZ;
    else if (hz > SW_MAX_HZ)
        hz = SW_MIN_HZ;
    retune(hz);
}

static void next_band(void)
{
    unsigned i = 0;

    while (i < ARRAY_SIZE(kBands) && kBands[i] <= sCfg.hz / 1000u)
        i++;
    retune(kBands[i < ARRAY_SIZE(kBands) ? i : 0] * 1000u);
}

// typed kHz
static void apply_entry(void)
{
    uint32_t khz = 0;

    for (unsigned i = 0; i < gInputBoxIndex; i++)
        khz = khz * 10u + gInputBox[i];
    gInputBoxIndex = 0;
    gKeyInputCountdown = 0;
    if (khz >= SW_MIN_HZ / 1000u && khz <= SW_MAX_HZ / 1000u)
        retune(khz * 1000u);
    else
        gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    gUpdateDisplay = true;
}

// A/B = bandwidth, V/M = next band, BAND = mode
static void extra_key(KEY_Code_t key)
{
    if (key == KEY_1) {
        sCfg.mode = (uint8_t)((sCfg.mode + 1u) % K10_SW_MODES);
        if (sCfg.mode == K10_SW_CW)
            sCfg.bwSsb = 4;             // 500 Hz
        configure();
        changed();
    } else if (key == KEY_2) {
        if (is_ssb())
            sCfg.bwSsb = (uint8_t)((sCfg.bwSsb + 1u) % ARRAY_SIZE(kBwSsb));
        else
            sCfg.bwAm = (uint8_t)((sCfg.bwAm + 1u) % ARRAY_SIZE(kBwAm));
        set_bandwidth();
        changed();
    } else if (key == KEY_3) {
        next_band();
    }
}

void K10_SW_ProcessKeys(KEY_Code_t key, bool pressed, bool held, bool extraKey)
{
    if (key == KEY_PTT) {
        GENERIC_Key_PTT(pressed);
        return;
    }
    if ((key == KEY_UP || key == KEY_DOWN) && !extraKey) {
        if (pressed) {                  // repeats while held
            gInputBoxIndex = 0;
            step(key == KEY_UP ? 1 : -1);
        }
        return;
    }
    if (key == KEY_F && (held || gInputBoxIndex == 0)) {
        GENERIC_Key_F(pressed, held);   // keypad lock
        return;
    }
    // F+0 or a long press: broadcast FM; a short press types the digit
    if (key == KEY_0 && !extraKey && ((pressed && held) || (!pressed && !held && gWasFKeyPressed))) {
        HideFKeyIcon();
        gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        K10_SW_Select(false);
        return;
    }
    if (pressed || held) {
        if (pressed && !held)
            gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
        return;
    }

    gRequestDisplayScreen = DISPLAY_FM;
    if (extraKey) {
        extra_key(key);
    } else if (key <= KEY_9) {
        if (gInputBoxIndex < 5) {
            INPUTBOX_Append(key);
            gKeyInputCountdown = key_input_timeout_500ms;
            gUpdateDisplay = true;
        }
    } else if (key == KEY_MENU || key == KEY_F) {
        if (gInputBoxIndex)
            apply_entry();
    } else if (key == KEY_EXIT) {
        if (gInputBoxIndex) {
            gInputBox[--gInputBoxIndex] = 10;
            gUpdateDisplay = true;
        } else {
            ACTION_FM();                // leave the radio
        }
    } else if (key == KEY_STAR) {
        if (is_ssb())
            sCfg.stepSsb = (uint8_t)((sCfg.stepSsb + 1u) % ARRAY_SIZE(kStepSsb));
        else
            sCfg.stepAm = (uint8_t)((sCfg.stepAm + 1u) % ARRAY_SIZE(kStepAm));
        changed();
    }
}

void K10_SW_Update500ms(void)
{
    if (sSaveTicks && --sSaveTicks == 0)
        K10_SW_Save();

    if (sChip != CHIP_OFF && gScreenToDisplay == DISPLAY_FM) {
        static const uint8_t rsqAm[2] = { 0x43, 0x01 };
        uint8_t reply[6];

        if (SI4732_Io(rsqAm, sizeof(rsqAm), reply, sizeof(reply), 20)) {
            sState.rssi = reply[4];
            sState.snr  = reply[5];
            UI_DisplaySWMeter();
        }
    }
}
