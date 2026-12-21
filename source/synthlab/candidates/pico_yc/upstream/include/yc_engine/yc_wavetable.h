// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71



// include/yc_engine/yc_wavetable.h
#pragma once
#include <cstring>
#include "yc_core.h"
#include "yc_lut_data.h"

inline float yc_wavetable_ram[YC_WAVETABLE_SIZE];
// TrackWerk: YC_WAVE_TABLE(state) is the table the tone generator and the percussion read. TrackWerk defines it as
// the state's own const table, so voices with different waves (on other threads too) share no RAM mirror.
#ifndef YC_WAVE_TABLE
#define YC_WAVE_TABLE(state) yc_wavetable_ram
#endif

static inline void yc_wavetable_select(uint8_t wave) {
    if (wave >= YC_NUM_WAVE_TYPES) wave = 0;
    std::memcpy(yc_wavetable_ram, yc_wavetables[wave], sizeof(float) * YC_WAVETABLE_SIZE);
}

