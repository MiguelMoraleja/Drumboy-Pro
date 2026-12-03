// Spring reverb (V1.22 audition, backlog 77): the sound of a spring tank, as a waveguide. Hardware-free so it can be tested on a PC
// (02 Software/tests) and heard there first (02 Software/tools/reverb_audition.cpp).
//
// A spring is a long delay in which the high frequencies travel faster than the low ones (dispersion): a click goes in and comes back
// as a short falling or rising chirp, "boing", again and again with less each time. Abel, Berners, Costello and Smith ("Spring reverb
// emulation using dispersive allpass filters in a waveguide structure", AES 2006) and Valimaki, Parker and Abel ("Parametric spring
// reverberation effect", JAES 2010) model it as a feedback loop of
//     a delay (the round trip of the spring)  +  a cascade of first-order allpass sections (the dispersion)  +  a lowpass (the loss)
// which is what is built here. Each section is A(z) = (a + z^-1) / (1 + a z^-1) with a < 0: its delay is large at low frequencies and
// small at high ones, kStages of them make the chirp, and the loop makes it repeat. The input goes through a band (a spring tank's
// transducers pass about 100 Hz to 5 kHz) and a mild soft clip (the crack of a hard hit), and the two channels are two springs of
// different length, as in a dual-spring tank, so the stereo image is real and not a delayed copy.
//
// Memory: a spring needs its loop (about 30 to 50 ms) and 4 bytes for each allpass state: 2 springs of 2,000 samples = 16 KB.
// CPU: kStages first-order sections per sample and channel (about 4 floating point operations each).
#ifndef __SPRINGREVERB_H
#define __SPRINGREVERB_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "DspMath.h"

const uint16_t kSpringMaxStages = 128;

struct SpringSettings {
    uint16_t loopLen;    // the delay of the loop in samples (about 15 to 40 ms); the dispersion adds its own delay to each round trip
    uint8_t stages;      // dispersive sections (the chirp: more is a longer, smoother "drip")
    float disp;          // the sections' coefficient a, -0.9 .. -0.3 (more negative: more delay at low frequencies, the chirp's corner moves down)
    float loopGain;      // what is fed back each round, 0..0.99 (the decay)
    float lossHz;        // the loop's lowpass: each round trip is duller
    float inHpHz;        // the transducer's band: low cut ...
    float inLpHz;        // ... and high cut
    float drive;         // input soft clip: 1 = almost none, 3 = a hard hit cracks
};

// One spring. The memory (loopLen + kStages floats) is given at init.
struct SpringLine {
    float* line = nullptr;
    uint16_t lineLen = 0;
    uint16_t pos = 0;
    uint8_t stages = 0;
    float a = -0.6f, g = 0.8f;
    float w[kSpringMaxStages];  // the sections' states
    float lossState = 0.0f, lossCoef = 0.0f;
    float hpState = 0.0f, hpCoef = 0.0f, lpState = 0.0f, lpCoef = 0.0f;
    float dcIn = 0.0f, dcOut = 0.0f;
    float drive = 1.0f, invDrive = 1.0f;

    void init(float* memory_, const SpringSettings& s_, float sampleRate_) {
        line = memory_;
        lineLen = s_.loopLen;
        pos = 0;
        memset(line, 0, sizeof(float) * lineLen);
        memset(w, 0, sizeof w);
        lossState = hpState = lpState = dcIn = dcOut = 0.0f;
        set(s_, sampleRate_);
    }

    // The settings that can change while it runs (the length cannot).
    void set(const SpringSettings& s_, float sampleRate_) {
        stages = (s_.stages > kSpringMaxStages) ? kSpringMaxStages : s_.stages;
        a = s_.disp;
        g = s_.loopGain;
        lossCoef = onePole(s_.lossHz, sampleRate_);
        hpCoef = onePole(s_.inHpHz, sampleRate_);
        lpCoef = onePole(s_.inLpHz, sampleRate_);
        drive = (s_.drive < 0.5f) ? 0.5f : s_.drive;
        invDrive = 1.0f / drive;
    }

    static float onePole(float hz_, float sampleRate_) { return 1.0f - expf(-6.2831853f * hz_ / sampleRate_); }

    // One sample in, one sample out.
    float process(float in_) {
        // the transducer's band, and the crack of a hard hit
        lpState += lpCoef * (in_ - lpState);
        hpState += hpCoef * (lpState - hpState);
        float x = lpState - hpState;
        x = tanhSoft(x * drive) * invDrive;
        // the loop: what comes round the spring ...
        float s = line[pos];
        for (uint8_t k = 0; k < stages; k++) {  // ... is spread by the dispersion ...
            const float wk = s - a * w[k];
            const float y = a * wk + w[k];
            w[k] = wk;
            s = y;
        }
        lossState += lossCoef * (s - lossState);  // ... loses its highs ...
        s = lossState;
        // (a DC blocker keeps the loop clean at its low end)
        const float dc = s - dcIn + 0.995f * dcOut;
        dcIn = s;
        dcOut = dc;
        s = dc;
        line[pos] = finiteOrZero(x + g * s);  // ... and goes round again with the input added.
        if (++pos >= lineLen) pos = 0;
        return s;
    }

    static float tanhSoft(float x_) {  // x (1 - x^2/3) up to 1, then flat: cheap and smooth enough for a soft clip
        if (x_ > 1.0f) return 0.66666667f;
        if (x_ < -1.0f) return -0.66666667f;
        return x_ - x_ * x_ * x_ * 0.33333333f;
    }
};

// What a tank sounds like, as two springs (left and right) with different lengths. Both are the same kind, so the pair is a tank.
inline SpringSettings springTight(uint16_t loopLen_) { return SpringSettings{loopLen_, 64, -0.62f, 0.88f, 3800.0f, 140.0f, 5200.0f, 1.8f}; }
inline SpringSettings springLong(uint16_t loopLen_) { return SpringSettings{loopLen_, 96, -0.70f, 0.93f, 2600.0f, 110.0f, 4200.0f, 2.2f}; }

#endif
