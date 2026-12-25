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
#include "app/k10_sw_rx.h"
#include "audio.h"
#include "driver/bk4819.h"
#include "driver/py25q16.h"
#include "driver/si4732.h"
#include "external/printf/printf.h"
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
#define INVALID_TICKS  4u            // how long "INVALID" stays
#define ENTRY_DIGITS   8u            // MM kkk hhh, which is the frequency in Hz
#define MAX_BOOSTED_HZ 100000u       // fastest scrolling per key repeat

typedef struct {
    uint8_t  magic, selected, mode;
    uint8_t  stepAm, stepSsb, bwAm, bwSsb;
    uint32_t hz;
    uint8_t  lastSsb;            // last mode other than AM
} __attribute__((packed)) sw_record_t;

typedef enum { CHIP_OFF, CHIP_AM, CHIP_SSB } chip_t;

static const uint16_t kStepAm[]  = { 1000, 5000, 9000, 10000 };
static const uint16_t kStepSsb[] = { 1, 10, 100, 500, 1000, 5000 };
// filter codes of the chip: AM 0..6, SSB and CW 0..5
static const char kBwAm[7][4]  = { "6k", "4k", "3k", "2k", "1k", "1.8", "2.5" };
static const char kBwSsb[6][4] = { "1.2", "2.2", "3k", "4k", ".5k", "1k" };
// Tabs of the bar, each from its start up to the next one: LW to 520 kHz, MW to 1.71 MHz,
// SW to 7 MHz, then 40 m from 7, 20 m from 14, 15 m from 21 and 10 m from 28 MHz.
// Frequency of a tab on first use; afterwards the one it was left on.
static const uint32_t kBandStartHz[K10_SW_BANDS] = { 153000u, 1000000u, 6000000u, 7100000u,
                                                     14200000u, 21200000u, 28500000u };
static uint32_t       sBandHz[K10_SW_BANDS];

// What A/B steps through; BFO, ATT and SPD are not saved
enum { P_BW, P_STEP, P_BFO, P_ATT, P_SPD, P_COUNT };
#define PARAM_TICKS 20u                 // back to the frequency after 10 s

static int8_t         sParam = -1;      // selected parameter, -1: the arrows tune
static uint8_t        sParamTicks;
static int16_t        sBfo;             // Hz, SSB and CW only
static int8_t         sAtt = K10_SW_ATT_AUTO;
static uint8_t        sAgcSpeed;
static sw_record_t    sCfg;
static bool           sLoaded;
static bool           sRecall;         // next mode press goes back to lastSsb
static chip_t         sChip;
static uint8_t        sSaveTicks;
static uint8_t        sInvalidTicks;
static uint8_t        sRepeats;       // of a held arrow key
static uint32_t       sTuned;         // chip frequency and sideband last sent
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
        sCfg = (sw_record_t){ SW_MAGIC, 0, K10_SW_AM, 1, 2, 0, 1, 9650000u, K10_SW_USB };
    // records written before lastSsb existed
    if (sCfg.lastSsb == K10_SW_AM || sCfg.lastSsb >= K10_SW_MODES)
        sCfg.lastSsb = sCfg.mode != K10_SW_AM ? sCfg.mode : K10_SW_USB;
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

static void set_attenuation(void)
{
    uint8_t cmd[K10_SW_AGC_CMD_LEN];

    K10_SW_AgcCommand(sAtt, cmd);
    SI4732_Io(cmd, sizeof(cmd), NULL, 0, 20);
}

static void set_agc_speed(void)
{
    SI4732_SetProperty(K10_SW_PROP_AGC_RELEASE, K10_SW_AgcRelease(sAgcSpeed));
}

static void tune(void)
{
    // CW is received as USB, tuned low so that the carrier becomes a tone
    int32_t offset = 0;
    if (is_ssb())
        offset = sBfo - (sCfg.mode == K10_SW_CW ? (int32_t)CW_PITCH_HZ : 0);
    int32_t wanted = (int32_t)sCfg.hz + offset;
    if (wanted < (int32_t)SW_MIN_HZ)
        wanted = SW_MIN_HZ;
    else if (wanted > (int32_t)SW_MAX_HZ)
        wanted = SW_MAX_HZ;
    const uint32_t hz = (uint32_t)wanted;
    const uint16_t khz = (uint16_t)((hz + (is_ssb() ? 500u : 0u)) / 1000u);
    uint8_t cmd[6] = { 0x40, 0x01, (uint8_t)(khz >> 8), (uint8_t)khz, 0, 0 };

    if (is_ssb()) {
        SI4732_SetProperty(0x0100, K10_SW_BfoProperty(hz, khz));
        cmd[1] = sCfg.mode == K10_SW_LSB ? 0x40 : 0x80;
        cmd[5] = khz >= 1800u;
    }
    // within the same kHz only the BFO moves, which keeps fine tuning quick
    const uint32_t word = khz | ((uint32_t)cmd[1] << 16);
    if (!is_ssb() || word != sTuned) {
        SI4732_Io(cmd, is_ssb() ? 6 : 5, NULL, 0, 100);
        sTuned = word;
    }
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
        sTuned = 0;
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
    set_attenuation();
    set_agc_speed();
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
    sTuned = 0;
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

// AM needs no SSB patch, so shortwave comes up quickly
void K10_SW_Enter(void)
{
    load();
    if (sCfg.mode != K10_SW_AM)
        sCfg.lastSsb = sCfg.mode;
    sCfg.mode = K10_SW_AM;
    sRecall = true;
}

bool K10_SW_Select(bool shortwave)
{
    if (!K10_SW_Choose(shortwave))
        return false;
    if (shortwave)
        K10_SW_Enter();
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

static int16_t clamp16(int32_t v, int16_t lo, int16_t hi)
{
    return (int16_t)(v < lo ? lo : v > hi ? hi : v);
}

// Value of parameter i for the screen
void K10_SW_ParamText(unsigned i, char *out)
{
    load();
    switch (i) {
    case P_BW:
        strcpy(out, is_ssb() ? kBwSsb[sCfg.bwSsb] : kBwAm[sCfg.bwAm]);
        break;
    case P_STEP: {
        const unsigned hz = is_ssb() ? kStepSsb[sCfg.stepSsb] : kStepAm[sCfg.stepAm];
        if (hz >= 1000u)
            sprintf(out, "%uk", hz / 1000u);
        else
            sprintf(out, "%u", hz);
        break;
    }
    case P_BFO:
        if (!is_ssb())
            strcpy(out, "--");
        else if (sBfo)
            sprintf(out, "%+d", sBfo);
        else
            strcpy(out, "0");
        break;
    case P_ATT:
        if (sAtt == K10_SW_ATT_AUTO)
            strcpy(out, "AGC");
        else
            sprintf(out, "%d", sAtt);
        break;
    default: {
        static const char names[K10_SW_AGC_SPEEDS][5] = { "NORM", "FAST", "SLOW" };
        strcpy(out, names[sAgcSpeed]);
        break;
    }
    }
}

int K10_SW_Param(void)
{
    return sParam;
}

static void param_change(int direction)
{
    const int boost = sRepeats > 8 ? 10 : 1;

    switch (sParam) {
    case P_BW:
        if (is_ssb())
            sCfg.bwSsb = (uint8_t)((sCfg.bwSsb + ARRAY_SIZE(kBwSsb) + direction) % ARRAY_SIZE(kBwSsb));
        else
            sCfg.bwAm = (uint8_t)((sCfg.bwAm + ARRAY_SIZE(kBwAm) + direction) % ARRAY_SIZE(kBwAm));
        set_bandwidth();
        break;
    case P_STEP:
        if (is_ssb())
            sCfg.stepSsb = (uint8_t)((sCfg.stepSsb + ARRAY_SIZE(kStepSsb) + direction) % ARRAY_SIZE(kStepSsb));
        else
            sCfg.stepAm = (uint8_t)((sCfg.stepAm + ARRAY_SIZE(kStepAm) + direction) % ARRAY_SIZE(kStepAm));
        break;
    case P_BFO:
        if (!is_ssb()) {
            gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;     // AM has no beat oscillator
            return;
        }
        sBfo = clamp16(sBfo + direction * 10 * boost, -2000, 2000);
        if (sChip != CHIP_OFF)
            tune();
        break;
    case P_ATT:
        sAtt = (int8_t)clamp16(sAtt + direction * (boost > 1 ? 5 : 1), K10_SW_ATT_AUTO, K10_SW_ATT_MAX);
        if (sChip != CHIP_OFF)
            set_attenuation();
        break;
    default:
        sAgcSpeed = (uint8_t)((sAgcSpeed + K10_SW_AGC_SPEEDS + direction) % K10_SW_AGC_SPEEDS);
        if (sChip != CHIP_OFF)
            set_agc_speed();
        break;
    }
    changed();
}

static void step(int direction)
{
    // holding the key speeds up
    const uint32_t boost = sRepeats > 40 ? 1000u : sRepeats > 20 ? 100u : sRepeats > 8 ? 10u : 1u;
    uint32_t size = boost * (is_ssb() ? kStepSsb[sCfg.stepSsb] : kStepAm[sCfg.stepAm]);
    if (size > MAX_BOOSTED_HZ)
        size = MAX_BOOSTED_HZ;
    uint32_t hz = sCfg.hz;

    // snap to the step grid, wrap at the ends
    if (direction > 0)
        hz = (hz / size + 1u) * size;
    else
        hz = (hz % size) ? (hz / size) * size : hz - size;
    if (direction < 0 && (hz < SW_MIN_HZ || hz > sCfg.hz))
        hz = SW_MAX_HZ;
    else if (hz > SW_MAX_HZ)
        hz = SW_MIN_HZ;
    retune(hz);
}

unsigned K10_SW_Band(void)
{
    load();
    const uint32_t hz = sCfg.hz;

    return hz < 520000u ? 0 : hz <= 1710000u ? 1 : hz < 7000000u ? 2 : hz < 14000000u ? 3
         : hz < 21000000u ? 4 : hz < 28000000u ? 5 : 6;
}

// BAND: the next tab, on the frequency it was left on
static void next_band(void)
{
    const unsigned current = K10_SW_Band();
    const unsigned next = (current + 1u) % K10_SW_BANDS;

    sBandHz[current] = sCfg.hz;
    retune(sBandHz[next] ? sBandHz[next] : kBandStartHz[next]);
}

void K10_SW_SignalInvalid(void)
{
    sInvalidTicks = INVALID_TICKS;
    gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    gUpdateDisplay = true;
}

bool K10_SW_InvalidShown(void)
{
    return sInvalidTicks > 0;
}

// Typed frequency: always MM kkk hhh, left to right, so 0 and 00 start the MHz part
// ("00 531" is 531 kHz). Eight digits apply by themselves; MENU, F and the entry timeout
// apply a shorter one (missing digits are zero). Outside 150 kHz .. 30 MHz it is INVALID.
// The band tab follows the frequency.
static void apply_entry(void)
{
    uint32_t hz = 0;

    for (unsigned i = 0; i < ENTRY_DIGITS; i++)
        hz = hz * 10u + (i < gInputBoxIndex ? gInputBox[i] : 0);
    if (!is_ssb())
        hz -= hz % 1000u;               // AM tunes in kHz
    gInputBoxIndex = 0;
    gKeyInputCountdown = 0;
    gUpdateDisplay = true;
    if (hz >= SW_MIN_HZ && hz <= SW_MAX_HZ)
        retune(hz);
    else
        K10_SW_SignalInvalid();
}

// The entry ran out of time: keep what was typed
void K10_SW_EntryTimeout(void)
{
    if (gInputBoxIndex)
        apply_entry();
}

// The decimal point after a single MHz digit
static void end_of_mhz(void)
{
    if (gInputBoxIndex == 1) {
        gInputBox[1] = gInputBox[0];
        gInputBox[0] = 0;
        gInputBoxIndex = 2;
    }
}

static void type_digit(KEY_Code_t key)
{
    sParam = -1;
    // there is nothing above 30 MHz: 4..9 and "35" start with a single MHz digit
    if (gInputBoxIndex == 0 && key >= KEY_4)
        INPUTBOX_Append(KEY_0);
    else if (gInputBoxIndex == 1 && gInputBox[0] * 10 + key > 30)
        end_of_mhz();
    INPUTBOX_Append(key);
    sInvalidTicks = 0;
    gKeyInputCountdown = key_input_timeout_500ms;
    gUpdateDisplay = true;
    if (gInputBoxIndex == ENTRY_DIGITS)
        apply_entry();
}

// A/B = bandwidth, BAND = next band, V/M = modulation
static void extra_key(KEY_Code_t key)
{
    if (key == KEY_3) {
        sCfg.mode = sRecall && sCfg.mode == K10_SW_AM ? sCfg.lastSsb
                                                      : (uint8_t)((sCfg.mode + 1u) % K10_SW_MODES);
        sRecall = false;
        if (sCfg.mode != K10_SW_AM)
            sCfg.lastSsb = sCfg.mode;
        if (sCfg.mode == K10_SW_CW)
            sCfg.bwSsb = 4;             // 500 Hz
        configure();
        changed();
    } else if (key == KEY_2) {
        sParam = sParam < 0 ? P_BW : (int8_t)((sParam + 1) % P_COUNT);
        sParamTicks = PARAM_TICKS;
        gInputBoxIndex = 0;
        gUpdateDisplay = true;
    } else if (key == KEY_1) {
        next_band();
    }
}

void K10_SW_ProcessKeys(KEY_Code_t key, bool pressed, bool held, bool extraKey)
{
    if (sParam >= 0)
        sParamTicks = PARAM_TICKS;
    if (key == KEY_PTT) {
        GENERIC_Key_PTT(pressed);
        return;
    }
    if ((key == KEY_UP || key == KEY_DOWN) && !extraKey) {
        if (pressed) {                  // repeats while held
            sRepeats = held ? sRepeats + (sRepeats < 255) : 0;
            gInputBoxIndex = 0;
            if (sParam >= 0)
                param_change(key == KEY_UP ? 1 : -1);
            else
                step(key == KEY_UP ? 1 : -1);
        }
        return;
    }
    // MENU confirms a short entry, also when it is held a bit long
    if (key == KEY_MENU && gInputBoxIndex && (held || !pressed)) {
        gRequestDisplayScreen = DISPLAY_FM;
        apply_entry();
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
        type_digit(key);
    } else if (key == KEY_F) {
        if (gInputBoxIndex)
            apply_entry();
    } else if (key == KEY_EXIT) {
        if (gInputBoxIndex) {
            gInputBoxIndex = 0;         // drop the whole entry
            gUpdateDisplay = true;
        } else if (sParam >= 0) {
            sParam = -1;                // back to the frequency
            gUpdateDisplay = true;
        } else {
            ACTION_FM();                // leave the radio
        }
    } else if (key == KEY_STAR) {
        if (gInputBoxIndex) {
            end_of_mhz();
            gUpdateDisplay = true;
            return;
        }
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
    if (sInvalidTicks && --sInvalidTicks == 0)
        gUpdateDisplay = true;
    if (sParam >= 0 && sParamTicks && --sParamTicks == 0) {
        sParam = -1;
        gUpdateDisplay = true;
    }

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
