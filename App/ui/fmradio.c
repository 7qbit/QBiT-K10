/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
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

#ifdef ENABLE_FMRADIO

#include <string.h>

#include "app/fm.h"
#include "driver/bk1080.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "misc.h"
#include "settings.h"
#include "ui/fmradio.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/ui.h"
#ifdef ENABLE_K10
#include "app/k10_sw.h"
#include "ui/k10_gfx.h"
#endif

#ifdef ENABLE_K10
// Both receivers share one layout: tabs (what BAND steps through), the
// frequency between corner marks, an info line and a graphic below

static void DrawHeader(const char *title, const char *detail)
{
    K10_Text(2, 1, title);
    K10_Text(126u - K10_TextWidth(detail), 1, detail);
    K10_Fill(0, 0, 128, 9, K10_XOR);
}

// 3 x 5 pixel font of the shortwave screen: light, so tabs and labels stay calm
static unsigned TinyWidth(const char *text)
{
    const unsigned n = strlen(text);
    return n ? n * 4u - 1u : 0;
}

static void Tiny(unsigned x, unsigned y, const char *text)
{
    GUI_DisplaySmallest(text, (uint8_t)x, (uint8_t)y, false, true);
}

// Inverted pill exactly around a tiny text of `chars` characters at x, y (text rows y..y+4)
static void Pill(unsigned x, unsigned y, unsigned width)
{
    K10_Fill(x - 2u, y - 1u, width + 4u, 7, K10_XOR);
}

// Tab bar across the top: `count` equal tabs, the active one inverted
static void DrawTabs(const char *const *names, unsigned count, unsigned active)
{
    const unsigned w = 128u / count, off = (128u - w * count) / 2u;

    for (unsigned i = 0; i < count; i++) {
        const unsigned tw = TinyWidth(names[i]), x = off + i * w + w / 2u - tw / 2u;

        Tiny(x, 2, names[i]);
        if (i == active)
            Pill(x, 2, tw);
    }
    K10_Fill(0, 9, 128, 1, K10_SET);
}

// Column on the left, one entry per line, the active one inverted
#define SIDE_W 18u          // column and its dividing line
static void DrawSideColumn(const char *const *names, unsigned count, unsigned active)
{
    for (unsigned i = 0; i < count; i++) {
        const unsigned y = 14u + i * 11u, tw = TinyWidth(names[i]), x = (SIDE_W - 1u) / 2u - tw / 2u;

        Tiny(x, y, names[i]);
        if (i == active)
            Pill(x, y, tw);
    }
    K10_Fill(SIDE_W - 1u, 11, 1, 45, K10_SET);
}

static void DrawInvalid(unsigned dx)
{
    K10_TextBold(43u + dx, 20, "INVALID");
    K10_Fill(30u + dx, 17, 68, 13, K10_XOR);
}

// frame marks around the frequency, from x0 to the right edge
static void DrawCorners(unsigned x0)
{
    for (unsigned right = 0; right < 2; right++)
        for (unsigned bottom = 0; bottom < 2; bottom++) {
            K10_Fill(right ? 124 : x0, bottom ? 30 : 12, 4, 1, K10_SET);
            K10_Fill(right ? 127 : x0, bottom ? 27 : 12, 1, 4, K10_SET);
        }
}

// left text from x0, then right aligned: detail and the receiver as a badge
static void DrawInfo(unsigned x0, const char *left, const char *detail, const char *badge)
{
    const unsigned x = 128u - K10_TextWidth(badge) - 4u;

    K10_Text(x0, 33, left);
    K10_Text(x - 4u - K10_TextWidth(detail), 33, detail);
    K10_Text(x + 2u, 33, badge);
    K10_Fill(x, 32, 128u - x, 9, K10_XOR);
}

// Tuning dial: 1 MHz ticks, labels every 10 MHz, dots for stored stations
static void DrawDial(uint16_t frequency)
{
    const uint16_t lo = BK1080_GetFreqLoLimit(gEeprom.FM_Band);
    const uint16_t span = BK1080_GetFreqHiLimit(gEeprom.FM_Band) - lo;

    for (uint16_t f = (lo + 9u) / 10u * 10u; f <= lo + span; f += 10) {
        const unsigned x = 5u + (f - lo) * 117u / span;
        const unsigned h = f % 50u ? 1 : 3;
        K10_Fill(x, 46u - h, 1, h, K10_SET);
        if (f % 100u == 0) {
            char label[4];
            sprintf(label, "%u", f / 10u);
            K10_Text(x - K10_TextWidth(label) / 2u, 48, label);
        }
    }
    K10_Fill(5, 46, 118, 1, K10_SET);

    for (unsigned i = 0; i < FM_CHANNELS_MAX; i++) {
        const unsigned offset = gFM_Channels[i] - lo;
        if (offset <= span)
            K10_Pixel(5u + offset * 117u / span, 41, K10_SET);
    }

    const unsigned x = 5u + (frequency - lo) * 117u / span;
    K10_Fill(x, 41, 1, 6, K10_SET);
    K10_Fill(x - 2u, 41, 5, 1, K10_SET);
    K10_Fill(x - 1u, 42, 3, 1, K10_SET);
}

// "MM.kkk" in big digits, the Hz beside it in the small font
static void DrawSWDigits(const char digits[8])
{
    const char big[] = { digits[0], digits[1], '.', digits[2], digits[3], digits[4], '\0' };
    const char hz[] = { digits[5], digits[6], digits[7], '\0' };

    UI_DisplayFrequency(big, SIDE_W + 6u, 2, false);
    Tiny(SIDE_W + 78u, 18, "MHZ");
    Tiny(SIDE_W + 78u, 25, hz);
}

// A typed frequency, from the left, exactly as typed: "531" kHz or "14.200" MHz
static void DrawSWEntry(void)
{
    const int point = K10_SW_EntryPoint();
    char big[10], small[4] = "";
    unsigned n = 0;

    for (unsigned i = 0; i < gInputBoxIndex; i++) {
        if ((int)i == point)
            big[n++] = '.';
        if (point >= 0 && (int)i >= point + 3) {
            small[i - (unsigned)point - 3u] = (char)('0' + gInputBox[i]);
            small[i - (unsigned)point - 2u] = '\0';
        } else {
            big[n++] = (char)('0' + gInputBox[i]);
        }
    }
    if (point == (int)gInputBoxIndex)
        big[n++] = '.';
    big[n] = '\0';
    UI_DisplayFrequency(big, SIDE_W + 6u, 2, false);
    Tiny(SIDE_W + 78u, 18, point < 0 ? "KHZ" : "MHZ");
    Tiny(SIDE_W + 78u, 25, small);
}

// The five settings of A/B: the chosen one inverted, its value below each name
static void DrawParamValues(void)
{
    static const char *const names[K10_SW_PARAMS] = { "BW", "STEP", "BFO", "SHIFT", "RIT" };
    unsigned x = SIDE_W + 3u;

    for (unsigned i = 0; i < K10_SW_PARAMS; i++) {
        char value[10];
        const unsigned tw = TinyWidth(names[i]);

        K10_SW_ParamText(i, value);
        Tiny(x + tw / 2u - TinyWidth(value) / 2u, 41, value);
        x += tw + 8u;
    }
}

static void DrawParamNames(void)
{
    static const char *const names[K10_SW_PARAMS] = { "BW", "STEP", "BFO", "SHIFT", "RIT" };
    unsigned x = SIDE_W + 3u;

    for (unsigned i = 0; i < K10_SW_PARAMS; i++) {
        const unsigned tw = TinyWidth(names[i]);

        Tiny(x, 33, names[i]);
        if ((int)i == K10_SW_Param())
            Pill(x, 33, tw);
        x += tw + 8u;
    }
}

// Values and signal level below the names; only these two lines are sent while
// the receiver plays, a whole screen is heard as a flutter
static void DrawMeter(void)
{
    const K10_SW_State_t *sw = K10_SW_State();
    char text[16];

    for (unsigned x = SIDE_W; x < 128; x++) {
        gFrameBuffer[5][x] = 0;
        gFrameBuffer[6][x] = 0;
    }
    DrawParamValues();
    K10_Dots(SIDE_W + 3u, 47, 103, false);
    sprintf(text, "S%u N%u", sw->rssi, sw->snr);
    Tiny(SIDE_W + 80u, 50, text);
    K10_Segments(SIDE_W + 3u, 49, 74, 6, sw->rssi >= 80 ? 100 : sw->rssi * 100u / 80u);
}

void UI_DisplaySWMeter(void)
{
#ifdef ENABLE_FEAT_F4HWN
    if (gKeypadLocked > 0)          // the unlock hint covers these lines
        return;
#endif
    DrawMeter();
    ST7565_BlitLine(5);
    ST7565_BlitLine(6);
}

static void DisplaySW(void)
{
    static const char *const modes[K10_SW_MODES] = { "AM", "LSB", "USB", "CW" };
    static const char *const bands[K10_SW_BANDS] = { "LW", "MW", "SW", "20m", "15m", "10m" };
    const K10_SW_State_t *sw = K10_SW_State();
    char text[24];

    UI_DisplayClear();
    DrawTabs(bands, K10_SW_BANDS, K10_SW_Band());
    DrawSideColumn(modes, K10_SW_MODES, sw->mode);
    DrawCorners(SIDE_W + 1u);

    if (sw->loading) {
        K10_TextBold(SIDE_W + 18u, 20, "LOADING...");
    } else if (K10_SW_InvalidShown()) {
        DrawInvalid(SIDE_W / 2u);
    } else if (gInputBoxIndex) {
        DrawSWEntry();
    } else {
        sprintf(text, "%8u", (unsigned)sw->hz);
        if (text[2] == ' ')
            text[2] = '0';                  // below 1 MHz: "0.531"
        if (text[1] == ' ')
            text[1] = '0';
        DrawSWDigits(text);
    }

    DrawParamNames();
    DrawMeter();

#ifdef ENABLE_FEAT_F4HWN
    UI_DisplayUnlockKeyboard(5);
#endif
    ST7565_BlitFullScreen();
}

void UI_DisplayFM(void)
{
    if (K10_SW_IsSelected()) {
        DisplaySW();
        return;
    }

    const uint16_t frequency = gEeprom.FM_FrequencyPlaying;
    char mode[16] = "VFO";
    char text[16] = "";

    UI_DisplayClear();
    DrawHeader("FM RADIO", "64-108");
    DrawCorners(0);

    if (gAskToSave)
        strcpy(mode, "SAVE?");
    else if (gAskToDelete)
        strcpy(mode, "DELETE?");
    else if (gFM_ScanState != FM_SCAN_OFF) {
        if (gFM_AutoScan)
            sprintf(mode, "AUTOSCAN %u", gFM_ChannelPosition);
        else
            strcpy(mode, "SCAN");
    } else if (gEeprom.FM_IsMrMode)
        sprintf(mode, "MEM CH%02u", gEeprom.FM_SelectedChannel + 1);
    else
        for (unsigned i = 0; i < FM_CHANNELS_MAX; i++)
            if (frequency == gFM_Channels[i]) {
                sprintf(mode, "VFO CH%02u", i + 1);
                break;
            }

    if (gAskToSave || (gEeprom.FM_IsMrMode && gInputBoxIndex > 0)) {
        if (gInputBoxIndex == 0)
            sprintf(text, "CH-%02u", gFM_ChannelPosition + 1);
        else
            sprintf(text, "CH-%c%c", gInputBox[0] == 10 ? '-' : '0' + gInputBox[0],
                                     gInputBox[1] == 10 ? '-' : '0' + gInputBox[1]);
    } else if (gAskToDelete)
        sprintf(text, "CH-%02u", gEeprom.FM_SelectedChannel + 1);

    if (K10_SW_InvalidShown())
        DrawInvalid(0);
    else if (text[0])
        K10_TextBold((128u - K10_TextWidth(text)) / 2u, 20, text);
    else {
        if (gInputBoxIndex == 0)
            sprintf(text, "%3d.%d", frequency / 10, frequency % 10);
        else {
            const char *ascii = INPUTBOX_GetAscii();
            sprintf(text, "%.3s.%.1s", ascii, ascii + 3);
        }
        UI_DisplayFrequency(text, 24, 2, gInputBoxIndex == 0);
        K10_Text(105, 23, "MHz");
    }

    DrawInfo(2, mode, "", "FM");
    DrawDial(frequency);

#ifdef ENABLE_FEAT_F4HWN
    UI_DisplayUnlockKeyboard(5);
#endif
    ST7565_BlitFullScreen();
}

#else

void UI_DisplayFM(void)
{
    // Keep these labels in sync with the limits in driver/bk1080.c.
    static const char BandNames[][10] = {
        "87.5-108M",
        "76-108M",
        "76-90M",
        "64-76M",
    };
    char String[16];
    char *pPrintStr = String;
    UI_DisplayClear();

#ifdef ENABLE_FEAT_F4HWN
    UI_DisplayUnlockKeyboard(5);
#endif

    UI_PrintString("FM", 2, 0, 0, 8);

    UI_PrintStringSmallNormal(BandNames[gEeprom.FM_Band], 1, 0, 6);

    //uint8_t spacings[] = {20,10,5};
    //sprintf(String, "%d0k", spacings[gEeprom.FM_Space % 3]);
    //UI_PrintStringSmallNormal(String, 127 - 4*7, 0, 6);

    if (gAskToSave) {
        pPrintStr = "SAVE?";
    } else if (gAskToDelete) {
        pPrintStr = "DEL?";
    } else if (gFM_ScanState == FM_SCAN_OFF) {
        if (gEeprom.FM_IsMrMode) {
            sprintf(String, "MR(CH%02u)", gEeprom.FM_SelectedChannel + 1);
            pPrintStr = String;
        } else {
            pPrintStr = "VFO";
            for (unsigned int i = 0; i < FM_CHANNELS_MAX; i++) {
                if (gEeprom.FM_FrequencyPlaying == gFM_Channels[i]) {
                    sprintf(String, "VFO(CH%02u)", i + 1);
                    pPrintStr = String;
                    break;
                }
            }
        }
    } else if (gFM_AutoScan) {
        sprintf(String, "A-SCAN(%u)", gFM_ChannelPosition);
        pPrintStr = String;
    } else {
        pPrintStr = "M-SCAN";
    }

    UI_PrintString(pPrintStr, 0, 127, 3, 10); // memory, vfo, scan

    if (gAskToSave || (gEeprom.FM_IsMrMode && gInputBoxIndex > 0)) {
        if (gInputBoxIndex == 0) {
            sprintf(String, "CH-%02u", gFM_ChannelPosition + 1);
        } else {
            String[0] = 'C';
            String[1] = 'H';
            String[2] = '-';
            for (unsigned int i = 0; i < 2; i++)
                String[i + 3] = (gInputBox[i] == 10) ? '-' : gInputBox[i] + '0';
            String[5] = '\0';
        }
    } else if (gAskToDelete) {
        sprintf(String, "CH-%02u", gEeprom.FM_SelectedChannel + 1);
    } else {
        if (gInputBoxIndex == 0) {
            sprintf(String, "%3d.%d", gEeprom.FM_FrequencyPlaying / 10, gEeprom.FM_FrequencyPlaying % 10);
        } else {
            const char * ascii = INPUTBOX_GetAscii();
            sprintf(String, "%.3s.%.1s",ascii, ascii + 3);
        }

        UI_DisplayFrequency(String, 36, 1, gInputBoxIndex == 0);  // frequency
        ST7565_BlitFullScreen();
        return;
    }

    UI_PrintString(String, 0, 127, 1, 10);

    ST7565_BlitFullScreen();
}

#endif  // ENABLE_K10

#endif
