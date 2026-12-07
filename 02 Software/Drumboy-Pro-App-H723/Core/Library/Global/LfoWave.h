#ifndef __LFO_WAVE_H
#define __LFO_WAVE_H

// The LFO waves (V1.24, backlog 78, sprint 2: room in the flash). Until V1.23 the five waves were a table of 5 x 3200 floats,
// 64 KB of flash. Now SINE, TRI, SAW and SQR are worked out from their formulas, entry for entry the same values, bit for bit
// (test_lfowave compares all 12,800 with the old tables' fingerprints); RANDOM stays a table (Lfo.h, 12.8 KB).
//   - SINE: 0.5 + 0.5 sin(2 pi i / 3200) rounded to seven decimals, as the table was written. Worked out once at start-up into
//     a RAM table (lfoSineFill): a sine in double is too slow to work out at every hit. The rounding is done in double, far
//     from any tie (the test checks the margins), so the device's sin() gives the same floats as the PC's.
//   - TRI: 0.5 up to 1 at a quarter, down to 0 at three quarters, back to 0.5; SAW: 0.5 up to 1, then from 0 up to 0.5;
//     SQR: 1 for the first half, 0 for the second. Exact fractions of 1600 and 3200, worked out at each read.
// Hardware-free (02 Software/tests/test_lfowave.cpp).

#include <math.h>
#include <stdint.h>

#include "Lfo.h"

const uint16_t kLfoWaveSize = 3200;  // the entries of a wave (kLfoTableSize in LfoMod.h)
const uint8_t kLfoWaves = 5;         // SINE, TRI, SAW, SQR, RANDOM

// The SINE's entry i, from its formula (double, then the seven decimals of the old table, then float).
inline float lfoSineEntry(uint16_t i_) {
    const double v = 0.5 + 0.5 * sin(6.283185307179586 * static_cast<double>(i_) / 3200.0);
    const double n = floor(v * 1.0e7 + 0.5);  // never near a tie: the nearest of the seven-decimal values
    return static_cast<float>(n / 1.0e7);
}

// Fills a table of kLfoWaveSize entries with the SINE (once, at start-up).
inline void lfoSineFill(float* out_) {
    for (uint16_t i = 0; i < kLfoWaveSize; i++) out_[i] = lfoSineEntry(i);
}

// The wave type_ (0 SINE .. 4 RANDOM) at entry i_ (0 .. 3199); sine_ the table lfoSineFill made.
inline float lfoWave(const float* sine_, uint8_t type_, uint16_t i_) {
    if (i_ >= kLfoWaveSize) i_ = static_cast<uint16_t>(i_ % kLfoWaveSize);
    switch (type_) {
        case 0: return sine_[i_];
        case 1: {  // the integers below are exact in double, the quotient correctly rounded, so the float is the old entry
            const uint16_t k = (i_ <= 800) ? static_cast<uint16_t>(800 + i_) : ((i_ <= 2400) ? static_cast<uint16_t>(2400 - i_) : static_cast<uint16_t>(i_ - 2400));
            return static_cast<float>(static_cast<double>(k) / 1600.0);
        }
        case 2: return static_cast<float>(static_cast<double>((i_ + 1600) % 3200) / 3200.0);
        case 3: return (i_ < 1600) ? 1.0f : 0.0f;
        default: return kLfoRandomData[i_];
    }
}

#endif
