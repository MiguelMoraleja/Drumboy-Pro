// Space reverb (V1.22, backlog 77) and the feedback delay network both ROOM and SPACE are built on (V1.26, backlog 82).
// Hardware-free so it can be tested on a PC and heard there first (02 Software/tools/reverb_audition.cpp).
//
// A feedback delay network is the family of reverbs behind most smooth tails. Four things make it sound so:
//   1. the input goes through four allpass diffusers first, so the loops are fed a smeared signal, not a click;
//   2. 8 delay lines (mutually prime lengths) are tied together by an orthogonal matrix (the 8x8 Hadamard matrix, 24 additions), so every
//      line feeds every other at once and the echoes multiply instead of repeating;
//   3. the delay lines are read at a position that drifts slowly (Catmull-Rom interpolated), which turns the fixed resonances into a
//      moving, smooth density: no ringing at one pitch;
//   4. the left and the right output are different sums of the same eight lines (orthogonal sign patterns), so the tail is decorrelated:
//      real width, nothing is a delayed copy of the other side.
// Each line has its own absorption: the decay time at low frequencies (DECAY) and a lowpass in the line that makes the highs die
// sooner (DAMPING), designed from the line length (Jot's method), so every line loses the same amount per second.
//
// The layout (the lines' and the diffusers' lengths, the drift's headroom, the smallest size) is what makes a ROOM (short lines, a
// little drift, RoomReverb.h adds the early reflections) or a SPACE (long lines, longer diffusers, a drift that can be heard as a slow
// shimmer). V1.26: the SPACE's diffusers are longer (a softer onset) and DRIFT reaches 24 samples instead of 8 (its pitch
// movement went from a fraction of a cent, which nobody hears, to a few cents).
//
// SIZE: the lines are allocated at their longest and read at `sizeScale` times that. A change of the scale glides (a few hundredths of a
// sample per sample, so a turn of the knob bends the tail a little and never clicks) and the absorption is designed for the length it is
// going to.
//
// The drift oscillators are rotating phasors (four multiplications each, renormalised once per block with renorm()) instead of a sinf
// for each line and sample: the same sine.
#ifndef __SPACEREVERB_H
#define __SPACEREVERB_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "DspMath.h"

const uint8_t kSpaceLines = 8;
const uint8_t kSpaceDiffusers = 4;
const float kSpaceScaleSlew = 1.5e-5f;  // the size scale moves at most this much in one sample (0.05 sample per sample on the longest line)

struct FdnLayout {
    uint16_t line[kSpaceLines];          // the lines at their longest (samples at 44.1 kHz)
    uint16_t diffuser[kSpaceDiffusers];  // the input diffusers
    uint16_t headroom;                   // samples a line is longer than its longest delay: the drift's room (the depth is at most headroom - 4)
    float scaleMin;                      // the shortest the lines are read, as a fraction of their longest (SIZE 0)
    constexpr uint32_t floats() const {
        return static_cast<uint32_t>(line[0]) + line[1] + line[2] + line[3] + line[4] + line[5] + line[6] + line[7] + kSpaceLines * headroom + diffuser[0] +
               diffuser[1] + diffuser[2] + diffuser[3];
    }
    constexpr float depthMax() const { return static_cast<float>(headroom) - 4.0f; }
};

// SPACE: prime lengths, 33 to 76 ms at their longest (SIZE 100); at SIZE 0 they are 0.55 of that (18 to 42 ms). Diffusers 3.4 to 9 ms
// (until V1.26 2.6 to 7.5 ms). 20,644 floats.
static constexpr FdnLayout kSpaceLayout = {{1451, 1741, 2017, 2311, 2579, 2851, 3089, 3331}, {149, 211, 293, 397}, 28, 0.55f};
// ROOM: prime lengths, 9.5 to 32 ms at their longest; at SIZE 0 half of that. Diffusers 1.5 to 4.8 ms.
static constexpr FdnLayout kRoomLayout = {{421, 557, 673, 821, 953, 1097, 1249, 1399}, {67, 109, 151, 211}, 8, 0.5f};

const uint16_t kSpaceModHeadroom = kSpaceLayout.headroom;
const float kSpaceScaleMin = kSpaceLayout.scaleMin;

constexpr uint32_t spaceMemoryFloats() { return kSpaceLayout.floats(); }

struct SpaceSettings {
    float decaySec;     // the reverb time at low frequencies (RT60)
    float highRatio;    // the reverb time at the highest frequencies as a fraction of it (DAMPING: 1 = no damping, 0.1 = dark)
    float diffusion;    // the diffusers' coefficient, 0..0.8
    float modDepth;     // samples the lines drift (0 = none)
    float modRateHz;    // the slowest drift; each line has its own, 1x to 3x this
    float sizeScale;    // scaleMin..1: the lines' length as a fraction of the layout's
};

struct SpaceReverb {
    const FdnLayout* lay = &kSpaceLayout;
    float* mem = nullptr;
    float* line[kSpaceLines];
    uint16_t lineSize[kSpaceLines];
    uint16_t pos[kSpaceLines];
    float gain[kSpaceLines], pole[kSpaceLines], lpState[kSpaceLines];
    float* dif[kSpaceDiffusers];
    uint16_t difPos[kSpaceDiffusers];
    float difCoef = 0.6f;
    float lfoC[kSpaceLines], lfoS[kSpaceLines], lfoCr[kSpaceLines], lfoSr[kSpaceLines];  // each drift: a phasor and its rotation per sample
    float modDepth = 0.0f;
    float scale = 1.0f, scaleTarget = 1.0f;
    float dcL = 0.0f, dcR = 0.0f, dcInL = 0.0f, dcInR = 0.0f;
    float sampleRate = 44100.0f;

    // memory_ must hold layout_.floats() floats.
    DSPNOINLINE void init(float* memory_, const SpaceSettings& s_, float sampleRate_, const FdnLayout& layout_ = kSpaceLayout) {
        lay = &layout_;
        mem = memory_;
        sampleRate = sampleRate_;
        float* p = memory_;
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            lineSize[i] = static_cast<uint16_t>(lay->line[i] + lay->headroom);
            line[i] = p;
            p += lineSize[i];
            pos[i] = 0;
            lpState[i] = 0.0f;
            const float phase = 6.2831853f * static_cast<float>(i) * 0.125f;  // spread round the cycle
            lfoC[i] = cosf(phase);
            lfoS[i] = sinf(phase);
            lfoCr[i] = 1.0f;
            lfoSr[i] = 0.0f;
        }
        for (uint8_t i = 0; i < kSpaceDiffusers; i++) {
            dif[i] = p;
            p += lay->diffuser[i];
            difPos[i] = 0;
        }
        memset(memory_, 0, sizeof(float) * lay->floats());
        dcL = dcR = dcInL = dcInR = 0.0f;
        scale = scaleTarget = clampScale(s_.sizeScale);
        set(s_);
    }

    float clampScale(float s_) const { return !(s_ > lay->scaleMin) ? lay->scaleMin : ((s_ > 1.0f) ? 1.0f : s_); }

    // The settings that can change while it runs.
    DSPNOINLINE void set(const SpaceSettings& s_) {
        difCoef = (s_.diffusion < 0.0f) ? 0.0f : ((s_.diffusion > 0.8f) ? 0.8f : s_.diffusion);
        const float depthMax = lay->depthMax();
        modDepth = !(s_.modDepth > 0.0f) ? 0.0f : ((s_.modDepth > depthMax) ? depthMax : s_.modDepth);
        scaleTarget = clampScale(s_.sizeScale);
        // Each line loses the same amount per second: gain = 10^(-3 tau / RT60) at DC; the lowpass pole is set so that the gain at Nyquist is
        // highRatio's share of the decay time (Jot): (1 - p) / (1 + p) = gain(Nyquist) / gain(DC).
        const float rtLow = !(s_.decaySec > 0.05f) ? 0.05f : s_.decaySec;
        const float ratio = !(s_.highRatio > 0.02f) ? 0.02f : ((s_.highRatio > 1.0f) ? 1.0f : s_.highRatio);
        const float rate = !(s_.modRateHz > 0.0f) ? 0.0f : s_.modRateHz;
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float tau = static_cast<float>(lay->line[i]) * scaleTarget / sampleRate;
            const float gDc = powf(10.0f, -3.0f * tau / rtLow);
            const float gNy = powf(10.0f, -3.0f * tau / (rtLow * ratio));
            const float r = gNy / gDc;
            gain[i] = gDc;
            pole[i] = (1.0f - r) / (1.0f + r);
            const float angle = 6.2831853f * rate * (1.0f + 2.0f * static_cast<float>((i * 5) % 8) / 7.0f) / sampleRate;  // 1x to 3x
            lfoCr[i] = cosf(angle);
            lfoSr[i] = sinf(angle);
        }
    }

    // Once per block: keeps each phasor on the unit circle.
    void renorm() {
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float m = lfoC[i] * lfoC[i] + lfoS[i] * lfoS[i];
            if (!(m > 0.5f) || !(m < 2.0f)) {  // never happens; a phasor that has left the circle starts again
                lfoC[i] = 1.0f;
                lfoS[i] = 0.0f;
            } else {
                const float k = 1.5f - 0.5f * m;
                lfoC[i] *= k;
                lfoS[i] *= k;
            }
        }
    }

    // A fractional read, Catmull-Rom between four samples; `delay_` samples behind the write position (>= 2).
    static float readCubic(const float* buf_, uint16_t size_, uint16_t writePos_, float delay_) {
        const float fpos0 = static_cast<float>(writePos_) - delay_;
        const float fpos = (fpos0 < 0.0f) ? fpos0 + static_cast<float>(size_) : fpos0;
        int32_t i1 = static_cast<int32_t>(fpos);
        const float f = fpos - static_cast<float>(i1);
        const int32_t size = size_;
        if (i1 >= size) i1 = 0;
        const int32_t i0 = (i1 == 0) ? size - 1 : i1 - 1;
        const int32_t i2 = (i1 + 1 >= size) ? i1 + 1 - size : i1 + 1;
        const int32_t i3 = (i2 + 1 >= size) ? i2 + 1 - size : i2 + 1;
        const float y0 = buf_[i0], y1 = buf_[i1], y2 = buf_[i2], y3 = buf_[i3];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // One sample in (mono), two out.
    void process(float in_, float& outL_, float& outR_) {
        // 0. the size glides to its new value
        if (scale != scaleTarget) {
            const float diff = scaleTarget - scale;
            scale = (fabsf(diff) <= kSpaceScaleSlew) ? scaleTarget : ((diff > 0.0f) ? scale + kSpaceScaleSlew : scale - kSpaceScaleSlew);
        }
        // 1. diffusion
        float x = in_;
        for (uint8_t i = 0; i < kSpaceDiffusers; i++) {
            const float d = dif[i][difPos[i]];
            const float w = x - difCoef * d;
            dif[i][difPos[i]] = w;
            x = difCoef * w + d;
            if (++difPos[i] >= lay->diffuser[i]) difPos[i] = 0;
        }
        // 2. the lines, read where they drift to
        float y[kSpaceLines];
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float nc = lfoC[i] * lfoCr[i] - lfoS[i] * lfoSr[i];
            const float ns = lfoS[i] * lfoCr[i] + lfoC[i] * lfoSr[i];
            lfoC[i] = nc;
            lfoS[i] = ns;
            const float delay = static_cast<float>(lay->line[i]) * scale + modDepth * ns;
            y[i] = readCubic(line[i], lineSize[i], pos[i], delay);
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
