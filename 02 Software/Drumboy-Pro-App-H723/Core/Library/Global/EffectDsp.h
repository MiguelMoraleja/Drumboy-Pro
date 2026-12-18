// The effects' sound-quality pieces (V1.26, backlog 82), hardware-free so they are tested on a PC (test_effectdsp).
//
//   fxReadCubic   a fractional read of a circular buffer between four samples (Catmull-Rom). CHORUS and FLANGER read their moving
//                 delay with it; until V1.26 they read between two samples (linear), which dulls the highs by up to 6 dB as the read
//                 point moves (most at half a sample) and so puts a flutter of the top end on every sweep.
//   fxSineShift   the CHORUS's sweep as a sine. Until V1.26 it was a triangle: the delay moved at a constant speed and turned at once,
//                 so the pitch jumped from sharp to flat twice a cycle. Same range and the same period.
//   FxAdaa        first-order antiderivative anti-aliasing (Parker, Zavalishin and Le Bihan, DAFx 2016) of the OVERDRIVE's and the
//                 DISTORTION's curves: the output is the mean of the curve between the last input and this one, (F(x1) - F(x0)) /
//                 (x1 - x0) with F the curve's antiderivative. A hard curve run at 44.1 kHz makes harmonics above the top of the band
//                 that fold back as inharmonic tones (the harsh, "digital" part of a cheap distortion); this takes most of them away
//                 for a few operations and half a sample of delay, so a dry/wet mix does not comb-filter as an oversampler's longer
//                 delay would.
#ifndef __EFFECTDSP_H
#define __EFFECTDSP_H

#include <math.h>
#include <stdint.h>

#include "DspMath.h"

// pos_ in [0, size_): the sample at floor(pos_) and the fraction after it; the buffer is circular.
inline float fxReadCubic(const float* buf_, int32_t size_, float pos_) {
    int32_t i1 = static_cast<int32_t>(pos_);
    const float f = pos_ - static_cast<float>(i1);
    if (i1 >= size_) i1 -= size_;
    if (i1 < 0) i1 += size_;
    const int32_t i0 = (i1 == 0) ? size_ - 1 : i1 - 1;
    const int32_t i2 = (i1 + 1 >= size_) ? i1 + 1 - size_ : i1 + 1;
    const int32_t i3 = (i2 + 1 >= size_) ? i2 + 1 - size_ : i2 + 1;
    const float y0 = buf_[i0], y1 = buf_[i1], y2 = buf_[i2], y3 = buf_[i3];
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

// The chorus sweep: the triangle that went from min_ to max_ by inc_ per sample (a period of 2 (max - min) / inc samples) as a sine
// of the same range and period. phase_ is the cycle (0..1), kept by the caller; sin01_ is a sine of a cycle fraction (sinFast).
template <typename Sin>
inline float fxSineShift(float& phase_, float min_, float max_, float inc_, Sin sin01_) {
    const float span = max_ - min_;
    if (!(span > 0.0f)) return min_;
    phase_ += fabsf(inc_) / (2.0f * span);
    if (phase_ >= 1.0f) phase_ -= 1.0f;
    if (!(phase_ >= 0.0f) || !(phase_ < 1.0f)) phase_ = 0.0f;  // (a NaN or a jump: start the cycle again)
    return min_ + 0.5f * span * (1.0f + sin01_(phase_));
}

struct FxAdaa {
    float x1 = 0.0f, f1 = 0.0f;  // the last input and the curve's antiderivative there
    void reset() { x1 = f1 = 0.0f; }
};

// The OVERDRIVE's curve (DspMath.h overdriveShape): t (u - u^3 / 3) for |u| <= 1, u = x / t, then flat at 2t/3. Its antiderivative:
// t^2 (u^2 / 2 - u^4 / 12) inside, t^2 (5/12 + 2/3 (|u| - 1)) outside (even, continuous).
inline float fxOverdriveF(float x_, float t_) {
    const float u = x_ / t_, a = fabsf(u);
    if (a > 1.0f) return t_ * t_ * (0.41666667f + 0.66666667f * (a - 1.0f));
    const float u2 = u * u;
    return t_ * t_ * u2 * (0.5f - u2 * 0.083333333f);
}

inline float fxOverdriveAdaa(FxAdaa& s_, float x_, float t_) {
    const float t = (t_ > 1.0e-4f) ? t_ : 1.0e-4f;
    const float f = fxOverdriveF(x_, t);
    const float dx = x_ - s_.x1;
    float y;
    if (fabsf(dx) > 1.0e-3f * (t + fabsf(x_))) {  // (below: the division would lose the curve to rounding; the middle is as good)
        y = (f - s_.f1) / dx;
    } else {
        y = overdriveShape(0.5f * (x_ + s_.x1), t);  // the two inputs (nearly) the same: the curve at their middle
    }
    s_.x1 = x_;
    s_.f1 = f;
    return finiteOrZero(y);
}

// The DISTORTION's curve: atan(d). Its antiderivative d atan(d) - ln(1 + d^2) / 2. The caller scales by 2/pi and the threshold.
inline float fxAtanF(float d_) { return d_ * atanf(d_) - 0.5f * logf(1.0f + d_ * d_); }

inline float fxAtanAdaa(FxAdaa& s_, float d_) {
    const float f = fxAtanF(d_);
    const float dd = d_ - s_.x1;
    float y;
    if (fabsf(dd) > 1.0e-3f * (1.0f + fabsf(d_))) {
        y = (f - s_.f1) / dd;
    } else {
        y = atanf(0.5f * (d_ + s_.x1));
    }
    s_.x1 = d_;
    s_.f1 = f;
    return finiteOrZero(y);
}

#endif
