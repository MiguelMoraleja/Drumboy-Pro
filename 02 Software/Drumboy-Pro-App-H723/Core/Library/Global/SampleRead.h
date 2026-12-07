#ifndef __SAMPLE_READ_H
#define __SAMPLE_READ_H

// How a pitched sample is read (V1.24, backlog 78, sprint 2 "Samples in high quality").
//
// Until V1.23 a sample played at another PITCH (or backwards, PING, PONG) was read with straight-line interpolation between
// two frames and nothing else: pitched up, everything above the new Nyquist folded back as inharmonic aliasing (at +24
// semitones, x 4, everything above 5.5 kHz of the sample); pitched down, the steps of the lines left images and dulled the top.
// The read position was a float, which at 30 s into a sample resolves only an eighth of a frame.
// Now (after the manufacturer's V1.10 design, with a longer kernel, up to x 4, stereo, and the same read below x 1):
//   - x 1 on a frame (the usual case, PITCH 0): the frames as they are;
//   - any other speed: a windowed sinc (Kaiser, beta 8) with 8 zero crossings each side and its cut-off at 0.95 of the
//     lower of the two Nyquists (the sample's, or the new one when it is read faster), so what a faster read would fold
//     back is filtered away first and a slower read leaves no images. 18 taps at x 1 and below, 34 at x 2, 68 at x 4.
//     The weights are worked out once per output sample and used for both channels of a stereo sample, and normalised so
//     a constant comes out unchanged whatever the fraction;
//   - reads past the sample's first or last frame hold that frame (never memory outside the sample);
//   - the position is a double (BeatPlayData::counter), exact to well under a millionth of a frame at any length.
// Why 8 zero crossings and not the manufacturer's 6 (owner's rule: sound first; numbers from the kernel's response, test_sampleread
// measures them): an alias that would land at 15 kHz is 83 dB down instead of 59, and the top keeps more of its level (-0.7 dB at
// 0.8 of the Nyquist instead of -1.4) for a third more taps. Why the sinc below x 1 instead of their Hermite: Hermite leaves the
// image of a 15 kHz partial read at x 0.5 only 16 dB down and loses 1.6 dB of it; the sinc puts the image under -80 dB.
// The kernel table is worked out at start-up (sincTableFill, 9 KB of RAM, no flash).
// Speed (the sound is the same either way): in the usual case (every tap inside the sample, no RESOLUTION) one pass works out
// each weight and multiplies both channels with it at once; the taps' distances are stepped with integers (2^-20 of a table
// point), each table point holds its value and its step next to each other, and the table runs on past the kernel's end with
// zeros, so no tap needs a bound check.
//
// Hardware-free (02 Software/tests/test_sampleread.cpp).

#include <math.h>
#include <stdint.h>

#include "DspMath.h"

const int32_t kSincZeros = 8;                    // zero crossings each side
const int32_t kSincRes = 128;                    // table points per zero crossing (linearly interpolated)
const int32_t kSincLen = kSincZeros * kSincRes;  // the half kernel's end: 0 from here on
constexpr float kSincCut = 0.95f;                // the cut-off: 0.95 of the Nyquist
const double kSincBeta = 8.0;                    // Kaiser window
constexpr float kSampleReadMaxRate = 4.0f;       // PITCH +24 semitones
const int32_t kSincMaxSpan = 34;                 // taps each side at x 4: ceil(8 x 4 / 0.95)
static_assert(static_cast<float>(kSincMaxSpan) * kSincCut >= static_cast<float>(kSincZeros) * kSampleReadMaxRate, "the span covers the kernel at x 4");
// A tap lies less than span x step table points from the centre: span < 8 rate / 0.95 + 1 and step = 0.95 x 128 / rate, so
// less than 1024 + 0.95 x 128 = 1145.6 points at x 1 (less further up). The table runs past that with zeros.
const int32_t kSincTablePts = kSincLen + kSincRes + 16;
static_assert(static_cast<float>(kSincLen) + kSincCut * static_cast<float>(kSincRes) + 2.0f < static_cast<float>(kSincTablePts), "no tap reads past the table");

// The half kernel sinc(u) x Kaiser(u / 8) at u = i / kSincRes (w), and the step to the next point divided by 2^20 (dq): a tap's
// distance from the centre is a whole number of 2^-20 table points (kSincFracBits), its fraction an integer below 2^20, so
// w + fraction x dq is one multiply-add (exact scaling by a power of two: the same value as (fraction / 2^20) x the step).
const int32_t kSincFracBits = 20;
const uint32_t kSincFracMask = (1u << kSincFracBits) - 1u;
constexpr float kSincFracScale = 1.0f / static_cast<float>(1u << kSincFracBits);
static_assert(static_cast<double>(kSincTablePts) * static_cast<double>(1u << kSincFracBits) < 2147483648.0, "a distance fits 31 bits");
struct SincPoint {
    float w;
    float dq;
};
struct SincTable {
    alignas(8) SincPoint p[kSincTablePts];
};

inline double sincBesselI0(double x_) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; k++) {
        const double h = x_ / (2.0 * static_cast<double>(k));
        term *= h * h;
        sum += term;
    }
    return sum;
}

// Once, at start-up.
inline void sincTableFill(SincTable& t_) {
    const double i0b = sincBesselI0(kSincBeta);
    for (int32_t i = 0; i < kSincTablePts; i++) {
        float w = 0.0f;
        if (i < kSincLen) {
            const double u = static_cast<double>(i) / static_cast<double>(kSincRes);
            const double pu = 3.14159265358979323846 * u;
            const double sinc = (i == 0) ? 1.0 : (sin(pu) / pu);
            const double r = u / static_cast<double>(kSincZeros);
            w = static_cast<float>(sinc * sincBesselI0(kSincBeta * sqrt(fmax(0.0, 1.0 - r * r))) / i0b);
        }
        t_.p[i].w = w;
    }
    for (int32_t i = 0; i + 1 < kSincTablePts; i++) t_.p[i].dq = (t_.p[i + 1].w - t_.p[i].w) * kSincFracScale;
    t_.p[kSincTablePts - 1].dq = 0.0f;
}

// The kernel a_ / 2^20 table points from the centre.
DSPINLINE float sincWeight(const SincTable& t_, uint32_t a_) {
    const SincPoint& q = t_.p[a_ >> kSincFracBits];
    return q.w + static_cast<float>(a_ & kSincFracMask) * q.dq;
}

// A frame, through the RESOLUTION (bit crush) when it is set (mask_ 0x00FFFFFF: untouched).
DSPINLINE float sampleFrame(const float* data_, int32_t i_, uint32_t mask_) {
    const float v = data_[i_];
    return (mask_ == 0x00FFFFFFu) ? v : quantize24(v, mask_);
}

// ---- the taps of an output sample --------------------------------------------------------------------------------------------
// At position i0 + frac read at a rate in [1, 4] (below x 1 the kernel of x 1: the sample's own Nyquist), the taps are the
// frames i0 - span + 1 .. i0 + span. Tap k of the first half lies (span - 1 - k + frac) frames before the position, tap k of
// the second half (k - span + 1 - frac) frames after it. In 2^-20 table points: (span - 1 - k) S + F and (k - span + 1) S - F,
// with S a frame (step table points) and F the fraction's part (F < S), so the distances are stepped exactly with integers.
struct SincGeom {
    int32_t span;  // taps each side
    uint32_t s;    // one frame in 2^-20 table points
    uint32_t f;    // the fraction in 2^-20 table points
};

DSPINLINE SincGeom sincGeom(float rate_, float frac_) {
    if (!(rate_ >= 1.0f)) rate_ = 1.0f;
    if (rate_ > kSampleReadMaxRate) rate_ = kSampleReadMaxRate;
    const float step = (kSincCut / rate_) * static_cast<float>(kSincRes);  // table points per frame
    SincGeom g;
    g.span = static_cast<int32_t>(ceilf(static_cast<float>(kSincZeros) * rate_ / kSincCut));
    if (g.span > kSincMaxSpan) g.span = kSincMaxSpan;
    g.s = static_cast<uint32_t>(step * static_cast<float>(1u << kSincFracBits) + 0.5f);
    g.f = static_cast<uint32_t>(frac_ * step * static_cast<float>(1u << kSincFracBits) + 0.5f);
    if (g.f > g.s) g.f = g.s;
    return g;
}

// The usual case: every tap a frame of the sample and no RESOLUTION. Each weight is worked out once and used for both channels.
template <bool kStereo>
inline float sincReadInside(const SincTable& t_, const float* l_, const float* r_, const SincGeom& g_, float& outR_) {
    float sum = 0.0f, accL = 0.0f, accR = 0.0f;
    uint32_t a = static_cast<uint32_t>(g_.span - 1) * g_.s + g_.f;  // falling to F
    for (int32_t k = 0; k < g_.span; k++) {
        const float w = sincWeight(t_, a);
        sum += w;
        accL += l_[k] * w;
        if (kStereo) accR += r_[k] * w;
        a -= g_.s;
    }
    a = g_.s - g_.f;  // rising to span S - F
    for (int32_t k = g_.span; k < 2 * g_.span; k++) {
        const float w = sincWeight(t_, a);
        sum += w;
        accL += l_[k] * w;
        if (kStereo) accR += r_[k] * w;
        a += g_.s;
    }
    const float norm = 1.0f / sum;  // a constant comes out unchanged whatever the fraction (the sum is near rate / 0.95, never 0)
    if (kStereo) outR_ = accR * norm;
    return accL * norm;
}

// Near the sample's edges or with RESOLUTION: the same weights, a tap outside the sample holds the first or last frame.
struct SincTaps {
    int32_t first;  // the frame of the first tap
    int32_t n;      // taps
    float norm;     // 1 / the sum of the weights
    float w[2 * kSincMaxSpan];
};

inline void sincTaps(const SincTable& t_, int32_t i0_, const SincGeom& g_, SincTaps& out_) {
    out_.first = i0_ - g_.span + 1;
    out_.n = 2 * g_.span;
    float sum = 0.0f;
    uint32_t a = static_cast<uint32_t>(g_.span - 1) * g_.s + g_.f;
    for (int32_t k = 0; k < g_.span; k++) {
        out_.w[k] = sincWeight(t_, a);
        sum += out_.w[k];
        a -= g_.s;
    }
    a = g_.s - g_.f;
    for (int32_t k = g_.span; k < 2 * g_.span; k++) {
        out_.w[k] = sincWeight(t_, a);
        sum += out_.w[k];
        a += g_.s;
    }
    out_.norm = 1.0f / sum;
}

inline float sincApply(const SincTaps& t_, const float* data_, int32_t last_, uint32_t mask_) {
    float acc = 0.0f;
    for (int32_t k = 0; k < t_.n; k++) {
        int32_t j = t_.first + k;
        j = (j < 0) ? 0 : ((j > last_) ? last_ : j);
        acc += sampleFrame(data_, j, mask_) * t_.w[k];
    }
    return acc * t_.norm;
}

// The general read (any position, RESOLUTION or not); sampleRead takes it only when it has to.
inline float sampleReadClamped(const SincTable& t_, const float* l_, const float* r_, int32_t last_, int32_t i0_, const SincGeom& g_, uint32_t mask_, float& outR_) {
    SincTaps t;
    sincTaps(t_, i0_, g_, t);
    if (r_ != nullptr) outR_ = sincApply(t, r_, last_, mask_);
    return sincApply(t, l_, last_, mask_);
}

// ---- the read ------------------------------------------------------------------------------------------------------------------
// One output frame of a mono (r_ nullptr) or stereo sample at position pos_ (0 <= pos_ <= last_) read at rate_; the right
// channel's value goes to outR_.
inline float sampleRead(const SincTable& t_, const float* l_, const float* r_, int32_t last_, double pos_, float rate_, uint32_t mask_, float& outR_) {
    if (last_ < 0) {  // no frames: silence
        outR_ = 0.0f;
        return 0.0f;
    }
    if (pos_ < 0.0) pos_ = 0.0;
    if (pos_ > static_cast<double>(last_)) pos_ = static_cast<double>(last_);
    const int32_t i0 = static_cast<int32_t>(pos_);
    const float frac = static_cast<float>(pos_ - static_cast<double>(i0));
    if ((rate_ == 1.0f) && (frac == 0.0f)) {  // x 1 on a frame (then every frame of the run is): the frames themselves
        if (r_ != nullptr) outR_ = sampleFrame(r_, i0, mask_);
        return sampleFrame(l_, i0, mask_);
    }
    const SincGeom g = sincGeom(rate_, frac);
    const int32_t first = i0 - g.span + 1;
    if ((first >= 0) && (first + 2 * g.span - 1 <= last_) && (mask_ == 0x00FFFFFFu)) {
        if (r_ != nullptr) return sincReadInside<true>(t_, l_ + first, r_ + first, g, outR_);
        return sincReadInside<false>(t_, l_ + first, nullptr, g, outR_);
    }
    return sampleReadClamped(t_, l_, r_, last_, i0, g, mask_, outR_);
}

#endif
