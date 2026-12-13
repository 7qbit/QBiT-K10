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
static void DrawBar(unsigned y, const char *left, const char *right)
{
    K10_Text(2, y + 1u, left);
    K10_Text(126u - K10_TextWidth(right), y + 1u, right);
    K10_Fill(0, y, 128, 9, K10_XOR);
}

// Tuning dial: 1 MHz ticks, a dot above each stored station, the needle
static void DrawDial(uint16_t frequency)
{
    const uint16_t lo = BK1080_GetFreqLoLimit(gEeprom.FM_Band);
    const uint16_t span = BK1080_GetFreqHiLimit(gEeprom.FM_Band) - lo;

    for (uint16_t f = (lo + 9u) / 10u * 10u; f <= lo + span; f += 10) {
        const unsigned h = f % 50u ? 2 : 4;
        K10_Fill(3u + (f - lo) * 121u / span, 44u - h, 1, h, K10_SET);
    }
    K10_Fill(3, 44, 122, 1, K10_SET);

    for (unsigned i = 0; i < FM_CHANNELS_MAX; i++) {
        const unsigned offset = gFM_Channels[i] - lo;
        if (offset <= span)
            K10_Pixel(3u + offset * 121u / span, 37, K10_SET);
    }

    const unsigned x = 3u + (frequency - lo) * 121u / span;
    K10_Fill(x, 36, 1, 10, K10_SET);
    K10_Fill(x - 1u, 34, 3, 2, K10_SET);
}

// Signal level below the frequency; only these two lines are sent while the
// receiver plays, a whole screen is heard as a flutter
static void DrawMeter(void)
{
    const K10_SW_State_t *sw = K10_SW_State();
    char text[24];

    memset(gFrameBuffer[5], 0, sizeof(gFrameBuffer[5]) * 2);
    sprintf(text, "RSSI %u  SNR %u", sw->rssi, sw->snr);
    K10_Text(2, 41, text);
    K10_Segments(0, 49, 128, 6, sw->rssi >= 80 ? 100 : sw->rssi * 100u / 80u);
}

void UI_DisplaySWMeter(void)
{
    DrawMeter();
    ST7565_BlitLine(5);
    ST7565_BlitLine(6);
}

static void DisplaySW(void)
{
    static const char modes[K10_SW_MODES][4] = { "AM", "LSB", "USB", "CW" };
    const K10_SW_State_t *sw = K10_SW_State();
    char text[24];

    UI_DisplayClear();
    sprintf(text, "BW %s", sw->bandwidth);
    DrawBar(0, "SW RADIO", text);

    for (unsigned m = 0; m < K10_SW_MODES; m++) {
        K10_Text(m * 32u + 16u - K10_TextWidth(modes[m]) / 2u, 10, modes[m]);
        if (m == sw->mode)
            K10_Fill(m * 32u + 1u, 9, 30, 9, K10_XOR);
    }

    if (sw->loading) {
        K10_TextBold(20, 27, "LOADING SSB...");
    } else if (gInputBoxIndex) {
        char *p = text + sprintf(text, "> ");
        for (unsigned i = 0; i < gInputBoxIndex; i++)
            *p++ = (char)('0' + gInputBox[i]);
        strcpy(p, "_ kHz");
        K10_TextBold(20, 27, text);
    } else {
        const unsigned khz = sw->hz / 1000u;
        if (sw->mode == K10_SW_AM)
            sprintf(text, "%u", khz);
        else
            sprintf(text, "%u.%02u", khz, (unsigned)(sw->hz % 1000u / 10u));
        const unsigned width = 13u * strlen(text) - (sw->mode == K10_SW_AM ? 0u : 10u);
        UI_DisplayFrequency(text, (uint8_t)((104u - width) / 2u), 2, false);
        K10_Text(108, 25, "kHz");
    }

    if (sw->stepHz >= 1000u)
        sprintf(text, "STEP %uk", sw->stepHz / 1000u);
    else
        sprintf(text, "STEP %u", sw->stepHz);
    K10_Text(2, 33, text);
    DrawMeter();

    ST7565_BlitFullScreen();
}

void UI_DisplayFM(void)
{
    if (K10_SW_IsSelected()) {
        DisplaySW();
        return;
    }

    static const char BandNames[][10] = { "87.5-108", "76-108", "76-90", "64-76" };
    const uint16_t frequency = gEeprom.FM_FrequencyPlaying;
    char mode[16] = "VFO";
    char text[16] = "";

    UI_DisplayClear();
    DrawBar(0, "FM RADIO", BandNames[gEeprom.FM_Band]);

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

    if (text[0])
        K10_TextBold((128u - K10_TextWidth(text)) / 2u, 20, text);
    else {
        if (gInputBoxIndex == 0)
            sprintf(text, "%3d.%d", frequency / 10, frequency % 10);
        else {
            const char *ascii = INPUTBOX_GetAscii();
            sprintf(text, "%.3s.%.1s", ascii, ascii + 3);
        }
        UI_DisplayFrequency(text, 24, 1, gInputBoxIndex == 0);
        K10_Text(104, 17, "MHz");
    }

    DrawDial(frequency);
    DrawBar(47, mode, "");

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
