/* Copyright 2021 MT / deepinthewoods
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

// Exact upstream YMDK/Idobao ID75 (APM32F103CBT6 / STM32F103CBT6) WS2812 PWM pinout
#define WS2812_PWM_DRIVER PWMD4
#define WS2812_PWM_CHANNEL 4
#define WS2812_PWM_PAL_MODE 2
#define WS2812_PWM_DMA_STREAM STM32_DMA1_STREAM7
#define WS2812_PWM_DMA_CHANNEL 7

// MIDI musical controller features
#define MIDI_BASIC
#define MIDI_ADVANCED

// Pack 2nd-order Markov transitions to 1 byte (5-bit state + 3-bit LED brightness)
// Saves ~20.5 KB Flash so all 20 modes + full 2nd-order Markov fit inside 112 KB usable Flash
#define ID75_COMPACT_MARKOV
