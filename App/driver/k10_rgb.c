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

#include "driver/k10_rgb.h"
#include "driver/py25q16.h"
#include "py32f071_ll_bus.h"
#include "py32f071_ll_gpio.h"
#include "py32f071_ll_tim.h"

// Pins and timer channels as in the stock firmware:
// red PB6 TIM1_CH3, green PA15 TIM2_CH1, blue PB5 TIM3_CH2.
#define RGB_ADDR    0x0E0F20u   // behind the K10 time zone and Si4732 bytes
#define RGB_MAGIC   0xC1u

uint8_t gK10Colors[K10_COLOR_COUNT][3] = {
    [K10_COLOR_DISPLAY] = { 100, 100,  55 },
    [K10_COLOR_RX]      = {   0, 100,   0 },
    [K10_COLOR_TX]      = { 100,  60,  50 },
};

static const uint8_t *sPreview;

static void pwm_channel(TIM_TypeDef *tim, uint32_t channel)
{
    LL_TIM_SetPrescaler(tim, 0);
    LL_TIM_SetAutoReload(tim, K10_RGB_PWM_ARR - 1u);
    LL_TIM_OC_SetMode(tim, channel, LL_TIM_OCMODE_PWM1);
    LL_TIM_OC_EnablePreload(tim, channel);
    LL_TIM_CC_EnableChannel(tim, channel);
    LL_TIM_GenerateEvent_UPDATE(tim);
    LL_TIM_EnableCounter(tim);
}

void K10_RGB_Init(void)
{
    LL_APB1_GRP2_EnableClock(LL_APB1_GRP2_PERIPH_TIM1);
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM2 | LL_APB1_GRP1_PERIPH_TIM3);

    pwm_channel(TIM1, LL_TIM_CHANNEL_CH3);
    LL_TIM_EnableAllOutputs(TIM1);
    pwm_channel(TIM2, LL_TIM_CHANNEL_CH1);
    pwm_channel(TIM3, LL_TIM_CHANNEL_CH2);
    K10_RGB_Output(K10_COLOR_OFF);

    LL_GPIO_SetAFPin_0_7(GPIOB, LL_GPIO_PIN_6, LL_GPIO_AF11_TIM1);
    LL_GPIO_SetAFPin_8_15(GPIOA, LL_GPIO_PIN_15, LL_GPIO_AF2_TIM2);
    LL_GPIO_SetAFPin_0_7(GPIOB, LL_GPIO_PIN_5, LL_GPIO_AF1_TIM3);
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_6, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_15, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_5, LL_GPIO_MODE_ALTERNATE);
}

void K10_RGB_Preview(const uint8_t *rgb) { sPreview = rgb; }

void K10_RGB_Output(uint8_t color)
{
    static const uint8_t off[3];
    const uint8_t *rgb = color >= K10_COLOR_COUNT ? off : sPreview ? sPreview : gK10Colors[color];

    LL_TIM_OC_SetCompareCH3(TIM1, rgb[0] * K10_RGB_PWM_ARR / 100u);
    LL_TIM_OC_SetCompareCH1(TIM2, rgb[1] * K10_RGB_PWM_ARR / 100u);
    LL_TIM_OC_SetCompareCH2(TIM3, rgb[2] * K10_RGB_PWM_ARR / 100u);
}

void K10_RGB_Load(void)
{
    uint8_t rec[1 + sizeof(gK10Colors)];

    PY25Q16_ReadBuffer(RGB_ADDR, rec, sizeof(rec));
    if (rec[0] != RGB_MAGIC)
        return;
    for (unsigned i = 1; i < sizeof(rec); i++)
        if (rec[i] > 100)
            return;
    memcpy(gK10Colors, rec + 1, sizeof(gK10Colors));
}

void K10_RGB_Save(void)
{
    uint8_t rec[1 + sizeof(gK10Colors)] = { RGB_MAGIC };

    memcpy(rec + 1, gK10Colors, sizeof(gK10Colors));
    PY25Q16_WriteBuffer(RGB_ADDR, rec, sizeof(rec), false);
}
