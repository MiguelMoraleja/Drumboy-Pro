#ifndef __OUTPUT_TONE_H
#define __OUTPUT_TONE_H

// OUT TONE and IN TONE (V1.23, owner's decision 2026-12-06, backlog 78): the low-passes of the master output and of the line-in,
// fixed since the original firmware, become settings of the unit (I/O page, kept in System.rwp, not in songs).
//   - OUT TONE: 8.5 (the old filter), 10, 12, 14, 16 or 18 kHz, or OFF. The same 12 dB low-pass (Q 0.707) as the biquad that
//     ran: a TPT state-variable section (GlidePass.h), the same response. A new value glides (20 ms), OFF <-> on fades (10 ms).
//   - IN TONE: 8 (the old filter), 10, 12, 14, 16 or 18 kHz, or OFF. The same 6 dB one-pole as before, its coefficient set so the
//     value is its -3 dB point (0.6439 at 8 kHz; the old constant 0.643923 was the same filter). A new value glides (20 ms),
//     OFF <-> on fades (10 ms).
// The first value of each is the default, so a unit sounds as before until its owner changes them.
//
// Hardware-free (02 Software/tests/test_outputtone.cpp).

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "GlidePass.h"

const uint8_t kToneSettings = 7;  // the values of OUT TONE and IN TONE: 0 the old filter, then brighter, 6 OFF
const uint8_t kToneOff = kToneSettings - 1;
const uint8_t kOutToneDefault = 0;
const uint8_t kInToneDefault = 0;
const float kToneGlideMs = 20.0f;
const float kToneFadeMs = 10.0f;
const float kOutToneQ = 0.70710678f;

const float kOutToneHz[kToneSettings] = {8500.0f, 10000.0f, 12000.0f, 14000.0f, 16000.0f, 18000.0f, 0.0f};
const float kInToneHz[kToneSettings] = {8000.0f, 10000.0f, 12000.0f, 14000.0f, 16000.0f, 18000.0f, 0.0f};
const char* const kOutToneName[kToneSettings] = {"       8.5", "        10", "        12", "        14", "        16", "        18", "       OFF"};
const char* const kInToneName[kToneSettings] = {"         8", "        10", "        12", "        14", "        16", "        18", "       OFF"};

inline uint8_t toneSetting(uint8_t v_) { return (v_ < kToneSettings) ? v_ : 0; }

// ---- OUT TONE ---------------------------------------------------------------------------------------------------------------
inline void outToneInit(GlidePass& t_, float rate_, uint16_t block_) {
    glidePassInit(t_, rate_, block_, 1, kOutToneQ, kToneGlideMs, kToneFadeMs, kOutToneHz[kOutToneDefault]);
    t_.mix = 1.0f;  // on from the start, as the old filter
}

// One block of the master pair in place.
inline void outToneRun(GlidePass& t_, uint8_t setting_, float* l_, float* r_, uint16_t n_) {
    glidePassRun(t_, kOutToneHz[toneSetting(setting_)], l_, r_, n_);
}

// ---- IN TONE: the one-pole low-pass y += a (x - y) ------------------------------------------------------------------------
// The coefficient whose response is -3 dB at hz_.
inline float onePoleCoef(float hz_, float rate_) {
    if (hz_ > 0.49f * rate_) hz_ = 0.49f * rate_;
    const float d = 2.0f - cosf(6.2831853f * hz_ / rate_);
    return 1.0f - (d - sqrtf(d * d - 1.0f));
}

struct OnePoleTone {
    float cGlide, fadeStep, rate;  // constants (onePoleToneInit)
    float logHz;                   // the -3 dB point, log2 Hz
    float a;                       // the coefficient at the end of the last block
    float mix;                     // the filtered signal's share: 0 (OFF) to 1
    float s;                       // the state
};

inline void onePoleToneInit(OnePoleTone& t_, float rate_, uint16_t block_) {
    t_ = OnePoleTone();
    t_.rate = rate_;
    t_.cGlide = glideBlockCoef(kToneGlideMs, rate_, block_);
    t_.fadeStep = static_cast<float>(block_) / (kToneFadeMs * 0.001f * rate_);
    t_.logHz = log2f(kInToneHz[kInToneDefault]);
    t_.a = onePoleCoef(kInToneHz[kInToneDefault], rate_);
    t_.mix = 1.0f;  // on from the start, as the old filter
}

// One block in place (n_ the same every call), IN TONE setting_.
inline void onePoleToneRun(OnePoleTone& t_, uint8_t setting_, float* x_, uint16_t n_) {
    const float hz = kInToneHz[toneSetting(setting_)];
    const bool on = (hz > 0.0f);
    const float mix0 = t_.mix;
    if (on && !(mix0 > 0.0f)) {  // from OFF: the cutoff starts where it is set, the state at the signal
        t_.logHz = log2f(hz);
        t_.a = onePoleCoef(hz, t_.rate);
        t_.s = x_[0];
    }
    const float mix1 = on ? fminf(mix0 + t_.fadeStep, 1.0f) : fmaxf(mix0 - t_.fadeStep, 0.0f);
    t_.mix = mix1;
    if (!(mix0 > 0.0f) && !(mix1 > 0.0f)) return;
    const float a0 = t_.a;
    if (on) {
        const float target = log2f(hz);
        if (t_.logHz != target) {
            const float d = target - t_.logHz;
            t_.logHz = (fabsf(d) < 1.0e-4f) ? target : (t_.logHz + t_.cGlide * d);
            t_.a = onePoleCoef(exp2f(t_.logHz), t_.rate);
        }
    }
    const float invN = 1.0f / static_cast<float>(n_);
    const float da = (t_.a - a0) * invN, dMix = (mix1 - mix0) * invN;
    float a = a0, m = mix0, s = t_.s;
    for (uint16_t i = 0; i < n_; i++) {
        a += da;
        m += dMix;
        const float g = m * m * (3.0f - 2.0f * m);  // the fade on an S-curve
        const float v = x_[i];
        s += a * (v - s);
        x_[i] = v + g * (s - v);
    }
    t_.s = finiteOrZero(s);
}

#endif
