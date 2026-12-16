#ifndef __FILTER_GLIDE_H
#define __FILTER_GLIDE_H

// FILTER 1 and 2 in the audio path (V1.23, backlog 78, sprint 1): the same filters, without clicks or zipper.
//
// Until V1.22 the main loop wrote new biquad coefficients whenever the cutoff, the resonance, an LFO or the jog wheel
// moved them, and the audio used them from the next sample: a sweep went in steps (the jog wheel up to eight steps of
// the cutoff table per click), a SLOPE change clicked, a TYPE change dipped to the dry signal and back.
//
// Now the main loop only says where the filter should be (TYPE, SLOPE, cutoff in Hz, Q, DRIVE) and the audio path
// gets there by itself, once per 32-sample block:
//   - the cutoff glides on a log axis (10 ms, at most 0.15 octave a block, so 10 octaves take about 50 ms), the Q
//     glides (15 ms), DRIVE glides (10 ms) and its gain is ramped through the block;
//   - the coefficients are ramped sample by sample from the block's start to its end;
//   - a new TYPE or SLOPE is crossfaded (20 ms, S-curve): the old structure plays on frozen, the new one fades in.
// The filter is a TPT state-variable filter (Zavalishin / Simper): the bilinear transform, prewarped at the cutoff, of
// the same analog filters as the RBJ biquads of FilterCurve.h, so at rest it has exactly the response the FILTER page
// draws (test_filterglide compares the two); its states are integrator charges, so moving coefficients leave no
// transients behind. 6 dB low / high-pass: the TPT one-pole (the bilinear first order of FilterCurve.h). The sections
// and their Qs are those of filterDesign(): 6 dB band types one section at half the Q, 12 dB one section, 24 dB
// low / high-pass Q 0.54 then 1.85 x Q, 24 dB band types the same section twice.
//
// Hardware-free (02 Software/tests/test_filterglide.cpp). One FilterGlide per filter; glideBlock() once per block, then
// glideRun() for each channel; the dry / wet mix stays with the caller.

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "FilterCurve.h"

const float kGlideFreqMs = 10.0f;      // cutoff time constant
const float kGlideQMs = 15.0f;         // resonance
const float kGlideDriveMs = 10.0f;     // drive
const float kGlideMaxOctaves = 0.15f;  // largest cutoff step per block
const float kGlideFadeMs = 20.0f;      // TYPE / SLOPE crossfade
const uint8_t kGlideMaxBlock = 64;     // longest block glideRun() takes

struct GlideSvf {
    float k, a1, a2, a3;  // 1 / Q and the TPT gains
};

struct GlideSvfState {
    float ic1, ic2;
};

// What a filter runs: the structure (kind and output) and its coefficients.
struct GlideShape {
    uint8_t kind;  // 0 pass, 1 one-pole, 2 one section, 3 two sections
    uint8_t out;   // 1 low-pass, 2 high-pass, 3 band-pass, 4 band-stop
    GlideSvf s1, s2;
    float op;      // one-pole gain g / (1 + g)
};

// The states of one structure on one channel.
struct GlideChannel {
    GlideSvfState s1, s2;
    float op;
};

struct FilterGlide {
    // constants of the block length and sample rate (glideInit)
    float cFreq, cQ, cDrive, fadeStep, rate;
    // smoothed values
    float logHz, q, drive, driveStart;
    // the running structure: its coefficients at the end of this block, and at its start (the ramp)
    GlideShape cur;
    GlideSvf s1Start, s2Start;
    float opStart;
    uint8_t type, slope;          // what cur was designed for
    uint8_t seenType, seenSlope;  // what was asked last block: a change is taken once it stood for a block
    // a crossfade from an old structure (frozen coefficients, its own states)
    GlideShape old;
    float fade, fadeStart;        // 0 .. 1, the new structure's share at the end / start of the block
    bool fading;
    bool running;                 // false: the next block starts from the targets (no glide) with clear states
    GlideChannel ch[2], oldCh[2];
    // what the last glideBlock() did to the states, so copies of them (the stems, StemSplit.h) can do the same:
    // 0 nothing, 1 cleared (a start), 2 a new structure took over (swapOldKind the one it replaced)
    uint8_t event, swapOldKind;
};

inline float glideBlockCoef(float ms_, float rate_, uint16_t block_) { return 1.0f - expf(-static_cast<float>(block_) / (ms_ * 0.001f * rate_)); }

inline void glideInit(FilterGlide& g_, float rate_, uint16_t block_) {
    g_ = FilterGlide();
    g_.rate = rate_;
    g_.cFreq = glideBlockCoef(kGlideFreqMs, rate_, block_);
    g_.cQ = glideBlockCoef(kGlideQMs, rate_, block_);
    g_.cDrive = glideBlockCoef(kGlideDriveMs, rate_, block_);
    g_.fadeStep = static_cast<float>(block_) / (kGlideFadeMs * 0.001f * rate_);
    g_.running = false;
}

inline void glideSvfDesign(GlideSvf& c_, float g_, float q_) {
    c_.k = 1.0f / q_;
    c_.a1 = 1.0f / (1.0f + g_ * (g_ + c_.k));
    c_.a2 = g_ * c_.a1;
    c_.a3 = g_ * c_.a2;
}

// The structure filterDesign() uses for TYPE type_ and SLOPE slope_ (GlideShape::kind).
inline uint8_t glideKind(uint8_t type_, uint8_t slope_) {
    if ((type_ < 1) || (type_ > 4)) return 0;
    if (slope_ == 0) return (type_ >= 3) ? 2 : 1;
    return (slope_ == 1) ? 2 : 3;
}

// The structure and coefficients of filterDesign() for TYPE type_ (1 to 4), SLOPE slope_ (0 to 2) at hz_ and q_.
inline void glideDesign(GlideShape& s_, uint8_t type_, uint8_t slope_, float hz_, float q_, float rate_) {
    s_ = GlideShape();
    if ((type_ < 1) || (type_ > 4)) return;  // kind 0: the signal passes
    if (hz_ > 0.45f * rate_) hz_ = 0.45f * rate_;
    if (hz_ < 1.0f) hz_ = 1.0f;
    if (q_ < 0.05f) q_ = 0.05f;
    const float g = tanf(3.14159265f * hz_ / rate_);
    const bool band = (type_ >= 3);
    s_.out = type_;
    if (slope_ == 0) {
        if (band) {
            s_.kind = 2;
            glideSvfDesign(s_.s1, g, q_ * 0.5f);
        } else {
            s_.kind = 1;
            s_.op = g / (1.0f + g);
        }
    } else if (slope_ == 1) {
        s_.kind = 2;
        glideSvfDesign(s_.s1, g, q_);
    } else {
        s_.kind = 3;
        if (band) {
            glideSvfDesign(s_.s1, g, q_);
            s_.s2 = s_.s1;
        } else {
            glideSvfDesign(s_.s1, g, kFilterStage1Q);
            glideSvfDesign(s_.s2, g, q_ * kFilterStage2QScale);
        }
    }
}

// One TPT state-variable section, output out_ (1 LP, 2 HP, 3 BP with 0 dB peak, 4 notch).
DSPINLINE float glideSvfRun(const GlideSvf& c_, GlideSvfState& s_, float x_, uint8_t out_) {
    const float v3 = x_ - s_.ic2;
    const float v1 = c_.a1 * s_.ic1 + c_.a2 * v3;
    const float v2 = s_.ic2 + c_.a2 * s_.ic1 + c_.a3 * v3;
    s_.ic1 = 2.0f * v1 - s_.ic1;
    s_.ic2 = 2.0f * v2 - s_.ic2;
    switch (out_) {
        case 1: return v2;
        case 2: return x_ - c_.k * v1 - v2;
        case 3: return c_.k * v1;
        default: return x_ - c_.k * v1;
    }
}

DSPINLINE float glideOnePoleRun(float g_, float& s_, float x_, bool high_) {
    const float v = (x_ - s_) * g_;
    const float lp = v + s_;
    s_ = lp + v;
    return high_ ? (x_ - lp) : lp;
}

// One sample through a structure whose coefficients are given (already ramped).
DSPINLINE float glideShapeRun(uint8_t kind_, uint8_t out_, const GlideSvf& c1_, const GlideSvf& c2_, float op_, GlideChannel& st_, float x_) {
    switch (kind_) {
        case 1: return glideOnePoleRun(op_, st_.op, x_, out_ == 2);
        case 2: return glideSvfRun(c1_, st_.s1, x_, out_);
        case 3: return glideSvfRun(c2_, st_.s2, glideSvfRun(c1_, st_.s1, x_, out_), out_);
        default: return x_;
    }
}

inline void glideClear(GlideChannel& c_) { c_ = GlideChannel(); }

// A new structure takes over (a TYPE or SLOPE change): the old one keeps its states, the new one starts from them where
// it has the same parts (the state-variable core is the same for every output), from clear ones elsewhere.
inline void glideSwapStates(GlideChannel& ch_, GlideChannel& old_, uint8_t oldKind_, uint8_t newKind_) {
    old_ = ch_;
    if ((newKind_ == 1) || (oldKind_ <= 1)) glideClear(ch_);
    else if ((newKind_ == 3) && (oldKind_ != 3)) ch_.s2 = GlideSvfState();
}

// Once per block, before glideRun(): moves the cutoff, Q and DRIVE toward hz_, q_ and drive_ (0 to 100), takes a new
// TYPE / SLOPE (starting a crossfade) and designs the block's end coefficients. running_ false (the filter did not run
// last block, or was reset): starts at the targets with clear states.
inline void glideBlock(FilterGlide& g_, uint8_t type_, uint8_t slope_, float hz_, float q_, float drive_) {
    const float logT = log2f((hz_ < 1.0f) ? 1.0f : hz_);
    g_.event = 0;
    if (!g_.running) {
        g_.event = 1;
        g_.logHz = logT;
        g_.q = q_;
        g_.drive = g_.driveStart = drive_;
        g_.type = g_.seenType = type_;
        g_.slope = g_.seenSlope = slope_;
        g_.fading = false;
        g_.fade = g_.fadeStart = 1.0f;
        for (uint8_t c = 0; c < 2; c++) glideClear(g_.ch[c]), glideClear(g_.oldCh[c]);
        glideDesign(g_.cur, type_, slope_, exp2f(g_.logHz), g_.q, g_.rate);
        g_.s1Start = g_.cur.s1, g_.s2Start = g_.cur.s2, g_.opStart = g_.cur.op;
        g_.running = true;
        return;
    }
    // the ramp of this block starts where the last one ended
    g_.s1Start = g_.cur.s1, g_.s2Start = g_.cur.s2, g_.opStart = g_.cur.op;
    g_.driveStart = g_.drive;

    // crossfade in progress
    g_.fadeStart = g_.fade;
    if (g_.fading) {
        g_.fade += g_.fadeStep;
        if (g_.fade >= 1.0f) g_.fade = 1.0f;
    }

    // a new TYPE / SLOPE, once it stood for one block (a song load writes TYPE and SLOPE one after the other: one
    // crossfade, not two) and no crossfade runs
    const bool stable = (type_ == g_.seenType) && (slope_ == g_.seenSlope);
    g_.seenType = type_, g_.seenSlope = slope_;
    bool swap = false;
    if (stable && ((type_ != g_.type) || (slope_ != g_.slope)) && (!g_.fading || (g_.fadeStart >= 1.0f))) {
        g_.old = g_.cur;  // frozen
        const uint8_t oldKind = g_.cur.kind, newKind = glideKind(type_, slope_);
        for (uint8_t c = 0; c < 2; c++) glideSwapStates(g_.ch[c], g_.oldCh[c], oldKind, newKind);
        g_.event = 2;
        g_.swapOldKind = oldKind;
        g_.type = type_, g_.slope = slope_;
        g_.fading = true;
        g_.fade = g_.fadeStart = 0.0f;
        swap = true;
    }
    if (g_.fading && !swap && (g_.fadeStart >= 1.0f)) g_.fading = false;

    // glides
    float d = g_.cFreq * (logT - g_.logHz);
    if (d > kGlideMaxOctaves) d = kGlideMaxOctaves;
    if (d < -kGlideMaxOctaves) d = -kGlideMaxOctaves;
    const bool freqMoving = fabsf(logT - g_.logHz) > 1.0e-5f;
    g_.logHz = freqMoving ? (g_.logHz + d) : logT;
    const bool qMoving = fabsf(q_ - g_.q) > 1.0e-5f;
    g_.q = qMoving ? (g_.q + g_.cQ * (q_ - g_.q)) : q_;
    g_.drive = (fabsf(drive_ - g_.drive) > 1.0e-4f) ? (g_.drive + g_.cDrive * (drive_ - g_.drive)) : drive_;

    if (swap || freqMoving || qMoving) {
        glideDesign(g_.cur, g_.type, g_.slope, exp2f(g_.logHz), g_.q, g_.rate);
        if (swap) g_.s1Start = g_.cur.s1, g_.s2Start = g_.cur.s2, g_.opStart = g_.cur.op;  // no ramp across structures
    }
}

DSPINLINE void glideLerp(GlideSvf& o_, const GlideSvf& a_, const GlideSvf& b_, float t_) {
    o_.k = a_.k + t_ * (b_.k - a_.k);
    o_.a1 = a_.a1 + t_ * (b_.a1 - a_.a1);
    o_.a2 = a_.a2 + t_ * (b_.a2 - a_.a2);
    o_.a3 = a_.a3 + t_ * (b_.a3 - a_.a3);
}

// The DRIVE before the filter, as in V1.22: a gain of 1 + 4 % per step and, above 0, the soft-knee clip.
DSPINLINE float glideDrive(float x_, float drive_) {
    if (drive_ <= 0.0f) return x_;
    return softKneeClip(x_ * (1.0f + drive_ * 0.04f));
}

// What the last glideBlock() did to the filter's states, done to a copy of them (ch_ and old_: two channels each).
inline void glideFollow(const FilterGlide& g_, GlideChannel* ch_, GlideChannel* old_) {
    if (g_.event == 1) {
        for (uint8_t c = 0; c < 2; c++) glideClear(ch_[c]), glideClear(old_[c]);
    } else if (g_.event == 2) {
        for (uint8_t c = 0; c < 2; c++) glideSwapStates(ch_[c], old_[c], g_.swapOldKind, g_.cur.kind);
    }
}

// One block of one channel through the filter's coefficients of this block with the states st_ (the running
// structure) and os_ (the one fading out): glideRun() with the filter's own states, or a copy of them (the stems).
inline void glideRunWith(const FilterGlide& g_, GlideChannel& st, GlideChannel& os, const float* in_, float* wet_, uint16_t n_) {
    const GlideShape& cur = g_.cur;
    const float invN = 1.0f / static_cast<float>(n_);
    // a ramp between equal coefficients gives those coefficients: skip it when nothing moves (the same samples, less work)
    const bool ramp1 = (cur.kind >= 2) && ((g_.s1Start.k != cur.s1.k) || (g_.s1Start.a1 != cur.s1.a1) || (g_.s1Start.a2 != cur.s1.a2) || (g_.s1Start.a3 != cur.s1.a3));
    const bool ramp2 = (cur.kind == 3) && ((g_.s2Start.k != cur.s2.k) || (g_.s2Start.a1 != cur.s2.a1) || (g_.s2Start.a2 != cur.s2.a2) || (g_.s2Start.a3 != cur.s2.a3));
    for (uint16_t i = 0; i < n_; i++) {
        const float t = static_cast<float>(i + 1) * invN;
        const float x = glideDrive(in_[i], g_.driveStart + t * (g_.drive - g_.driveStart));
        GlideSvf c1 = cur.s1, c2 = cur.s2;
        if (ramp1) glideLerp(c1, g_.s1Start, cur.s1, t);
        if (ramp2) glideLerp(c2, g_.s2Start, cur.s2, t);
        const float op = g_.opStart + t * (cur.op - g_.opStart);
        float y = glideShapeRun(cur.kind, cur.out, c1, c2, op, st, x);
        if (g_.fading) {
            const float a = g_.fadeStart + t * (g_.fade - g_.fadeStart);
            const float w = a * a * (3.0f - 2.0f * a);  // S-curve
            const float yo = glideShapeRun(g_.old.kind, g_.old.out, g_.old.s1, g_.old.s2, g_.old.op, os, x);
            y = yo + w * (y - yo);
        }
        wet_[i] = y;
    }
}

// One block of one channel (0 left, 1 right): in_ through DRIVE and the filter into wet_ (n_ samples, at most
// kGlideMaxBlock). in_ and wet_ may be the same buffer.
inline void glideRun(FilterGlide& g_, uint8_t channel_, const float* in_, float* wet_, uint16_t n_) {
    glideRunWith(g_, g_.ch[channel_ & 1], g_.oldCh[channel_ & 1], in_, wet_, n_);
}

// The states, for a NaN check once per block (historySanitize): ch then oldCh, 10 floats each channel pair.
static_assert(sizeof(GlideChannel) == 5 * sizeof(float), "five states per structure and channel");

#endif
