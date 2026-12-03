// Space reverb (V1.22 audition, backlog 77): a feedback delay network, the family of reverbs behind most smooth, long, "spacey" tails.
// Hardware-free so it can be tested on a PC and heard there first (02 Software/tools/reverb_audition.cpp).
//
// Why the current reverb (the original Freeverb layout: 8 parallel comb filters and 4 allpass filters, a mono input, its right channel
// the left one delayed) sounds the way it does: 8 undisturbed echo loops ring at their own frequencies (a metallic "boing" on a drum),
// and the two channels are the same signal, 0 to 20 ms apart. This one differs in four ways:
//   1. the input goes through four allpass diffusers first, so the loops are fed a smeared signal, not a click;
//   2. 8 delay lines (mutually prime lengths) are tied together by an orthogonal matrix (the 8x8 Hadamard matrix, 24 additions), so every
//      line feeds every other at once and the echoes multiply instead of repeating;
//   3. the delay lines are read at a position that drifts slowly (a fraction of a sample to a few samples, a few tenths of a Hertz,
//      Catmull-Rom interpolated), which turns the few fixed resonances into a moving, smooth density: no ringing at one pitch;
//   4. the left and the right output are different sums of the same eight lines (orthogonal sign patterns), so the tail is decorrelated:
//      real width, nothing is a delayed copy of the other side.
// Each line has its own absorption: the decay time at low frequencies (DECAY) and a lowpass in the line that makes the highs die
// sooner (DAMPING), designed from the line length (Jot's method), so every line loses the same amount per second.
//
// Memory: the lines plus the diffusers. kSpaceSmall fits the 53 KB the room reverb's combs and allpass filters use now (13,200 floats);
// kSpaceLarge is 1.6 times longer lines (denser, smoother, 21,000 floats).
#ifndef __SPACEREVERB_H
#define __SPACEREVERB_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "DspMath.h"

const uint8_t kSpaceLines = 8;
const uint8_t kSpaceDiffusers = 4;
const uint16_t kSpaceModHeadroom = 16;  // samples a line is longer than its delay, for the modulation

struct SpaceLayout {
    uint16_t line[kSpaceLines];
    uint16_t diffuser[kSpaceDiffusers];
    uint32_t floats() const {
        uint32_t n = 0;
        for (uint8_t i = 0; i < kSpaceLines; i++) n += line[i] + kSpaceModHeadroom;
        for (uint8_t i = 0; i < kSpaceDiffusers; i++) n += diffuser[i];
        return n;
    }
};

// Prime lengths, 20 to 50 ms (small) and 32 to 80 ms (large) at 44.1 kHz.
static const SpaceLayout kSpaceSmall = {{907, 1087, 1259, 1447, 1607, 1783, 1933, 2083}, {113, 167, 241, 331}};
static const SpaceLayout kSpaceLarge = {{1451, 1741, 2017, 2311, 2579, 2851, 3089, 3331}, {113, 167, 241, 331}};

struct SpaceSettings {
    float decaySec;     // the reverb time at low frequencies (RT60)
    float highRatio;    // the reverb time at the highest frequencies as a fraction of it (DAMPING: 1 = no damping, 0.1 = dark)
    float diffusion;    // the diffusers' coefficient, 0..0.8
    float modDepth;     // samples the lines drift (0 = none)
    float modRateHz;    // the slowest drift; each line has its own, 1x to 3x this
};

struct SpaceReverb {
    float* mem = nullptr;
    SpaceLayout layout;
    float* line[kSpaceLines];
    uint16_t lineSize[kSpaceLines];
    uint16_t pos[kSpaceLines];
    float gain[kSpaceLines], pole[kSpaceLines], lpState[kSpaceLines];
    float* dif[kSpaceDiffusers];
    uint16_t difPos[kSpaceDiffusers];
    float difCoef = 0.6f;
    float lfoPhase[kSpaceLines], lfoInc[kSpaceLines];
    float modDepth = 0.0f;
    float dcL = 0.0f, dcR = 0.0f, dcInL = 0.0f, dcInR = 0.0f;
    float sampleRate = 44100.0f;

    // memory_ must hold layout_.floats() floats.
    void init(float* memory_, const SpaceLayout& layout_, const SpaceSettings& s_, float sampleRate_) {
        mem = memory_;
        layout = layout_;
        sampleRate = sampleRate_;
        float* p = memory_;
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            lineSize[i] = static_cast<uint16_t>(layout.line[i] + kSpaceModHeadroom);
            line[i] = p;
            p += lineSize[i];
            pos[i] = 0;
            lpState[i] = 0.0f;
            lfoPhase[i] = static_cast<float>(i) * 0.125f;  // spread round the cycle
        }
        for (uint8_t i = 0; i < kSpaceDiffusers; i++) {
            dif[i] = p;
            p += layout.diffuser[i];
            difPos[i] = 0;
        }
        memset(memory_, 0, sizeof(float) * layout.floats());
        dcL = dcR = dcInL = dcInR = 0.0f;
        set(s_);
    }

    // The settings that can change while it runs.
    void set(const SpaceSettings& s_) {
        difCoef = (s_.diffusion < 0.0f) ? 0.0f : ((s_.diffusion > 0.8f) ? 0.8f : s_.diffusion);
        modDepth = (s_.modDepth < 0.0f) ? 0.0f : ((s_.modDepth > static_cast<float>(kSpaceModHeadroom) * 0.5f) ? static_cast<float>(kSpaceModHeadroom) * 0.5f : s_.modDepth);
        // Each line loses the same amount per second: gain = 10^(-3 tau / RT60) at DC; the lowpass pole is set so that the gain at Nyquist is
        // highRatio's share of the decay time (Jot): (1 - p) / (1 + p) = gain(Nyquist) / gain(DC).
        const float rtLow = (s_.decaySec < 0.05f) ? 0.05f : s_.decaySec;
        const float ratio = (s_.highRatio < 0.02f) ? 0.02f : ((s_.highRatio > 1.0f) ? 1.0f : s_.highRatio);
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float tau = static_cast<float>(layout.line[i]) / sampleRate;
            const float gDc = powf(10.0f, -3.0f * tau / rtLow);
            const float gNy = powf(10.0f, -3.0f * tau / (rtLow * ratio));
            const float r = gNy / gDc;
            gain[i] = gDc;
            pole[i] = (1.0f - r) / (1.0f + r);
            lfoInc[i] = s_.modRateHz * (1.0f + 2.0f * static_cast<float>((i * 5) % 8) / 7.0f) / sampleRate;  // 1x to 3x
        }
    }

    // A fractional read, Catmull-Rom between four samples; `delay_` samples behind the write position (>= 2).
    static float readCubic(const float* buf_, uint16_t size_, uint16_t writePos_, float delay_) {
        const float fpos = static_cast<float>(writePos_) - delay_;
        float base = floorf(fpos);
        const float f = fpos - base;
        int32_t i1 = static_cast<int32_t>(base);
        while (i1 < 0) i1 += size_;
        while (i1 >= size_) i1 -= size_;
        const int32_t i0 = (i1 == 0) ? size_ - 1 : i1 - 1;
        const int32_t i2 = (i1 + 1 >= size_) ? i1 + 1 - size_ : i1 + 1;
        const int32_t i3 = (i2 + 1 >= size_) ? i2 + 1 - size_ : i2 + 1;
        const float y0 = buf_[i0], y1 = buf_[i1], y2 = buf_[i2], y3 = buf_[i3];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // One sample in (mono), two out.
    void process(float in_, float& outL_, float& outR_) {
        // 1. diffusion
        float x = in_;
        for (uint8_t i = 0; i < kSpaceDiffusers; i++) {
            const float d = dif[i][difPos[i]];
            const float w = x - difCoef * d;
            dif[i][difPos[i]] = w;
            x = difCoef * w + d;
            if (++difPos[i] >= layout.diffuser[i]) difPos[i] = 0;
        }
        // 2. the lines, read where they drift to
        float y[kSpaceLines];
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            lfoPhase[i] += lfoInc[i];
            if (lfoPhase[i] >= 1.0f) lfoPhase[i] -= 1.0f;
            const float mod = modDepth * sinf(6.2831853f * lfoPhase[i]);
            const float delay = static_cast<float>(layout.line[i]) + mod;
            y[i] = (modDepth > 0.0f) ? readCubic(line[i], lineSize[i], pos[i], delay) : line[i][(pos[i] + lineSize[i] - layout.line[i]) % lineSize[i]];
        }
        // 3. the matrix (a fast Walsh-Hadamard transform of the eight outputs, scaled to keep the energy), absorption, and the input
        float h[kSpaceLines];
        memcpy(h, y, sizeof h);
        for (uint8_t len = 1; len < kSpaceLines; len = static_cast<uint8_t>(len * 2)) {
            for (uint8_t i = 0; i < kSpaceLines; i = static_cast<uint8_t>(i + 2 * len)) {
                for (uint8_t j = i; j < i + len; j++) {
                    const float a = h[j], b = h[j + len];
                    h[j] = a + b;
                    h[j + len] = a - b;
                }
            }
        }
        static const float sIn[kSpaceLines] = {1, -1, 1, 1, -1, 1, -1, -1};  // how the input is shared out
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float fb = h[i] * 0.35355339f;
            lpState[i] = (1.0f - pole[i]) * fb + pole[i] * lpState[i];  // the highs die sooner ...
            line[i][pos[i]] = finiteOrZero(gain[i] * lpState[i] + sIn[i] * x * 0.35f);  // ... and the input joins
            if (++pos[i] >= lineSize[i]) pos[i] = 0;
        }
        // 4. two decorrelated outputs (orthogonal sign patterns)
        static const float sL[kSpaceLines] = {1, 1, -1, -1, 1, -1, 1, -1};
        static const float sR[kSpaceLines] = {1, -1, 1, -1, -1, 1, 1, -1};
        float l = 0.0f, r = 0.0f;
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            l += sL[i] * y[i];
            r += sR[i] * y[i];
        }
        l *= 0.35f;
        r *= 0.35f;
        // a DC blocker
        dcL = l - dcInL + 0.995f * dcL;
        dcInL = l;
        dcR = r - dcInR + 0.995f * dcR;
        dcInR = r;
        outL_ = dcL;
        outR_ = dcR;
    }
};

#endif
