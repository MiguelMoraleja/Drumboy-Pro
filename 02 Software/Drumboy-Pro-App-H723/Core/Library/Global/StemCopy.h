#ifndef __STEM_COPY_H
#define __STEM_COPY_H

// STEMS (V1.26, backlog 79 and 84): the kernels of the sources' own copies of the EQ and of FILTER 1 and 2 (StemSplit.h).
//
// A take runs up to twelve copies of each linear module (the line-in, the metronome, ten layers), each on both channels,
// so the copies decide the processor time of a take. The first kernels ran each channel on its own, sample by sample
// through the module's own code: on the Cortex-M7 a chain of dependent multiply-adds (six cycles each) per band and
// sample, about 170 cycles a sample for the EQ's six bands; with the EQ and both filters on, eleven sounding sources
// took more than half the processor and a take that started at 40 % ended in a stall (CRASH 7 LOV, backlog 84).
//
// The same filters, the same coefficients, the same sound, computed in an order the processor runs faster:
//   - the EQ band by band over the whole block (its four states and five coefficients held in registers) and both
//     channels in one loop: two recursions side by side, the feedback term last so only one multiply-add a sample
//     waits for the one before;
//   - the filters from a table of the block's ramped coefficients, made once per block (GlideTable) and read by
//     every copy, both channels in one loop.
// What differs from the module's own code is the rounding of the last bit (the order of the additions), and the EQ's
// anti-denormal offset, left out: the processor flushes denormals (main.cpp), and the offset kept a copy's states from
// ever coming to rest, so every copy of every source that had once sounded ran in every block, silent or not.
//
// Hardware-free (02 Software/tests/test_stemcopy.cpp: against the modules' own code, and the cycles on the M7 model).

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "FilterGlide.h"

// Keeps the compiler from moving terms across this point (-ffast-math reassociates sums): the value is formed here, in a
// register, before what follows uses it. Nothing on the PC.
#if defined(__arm__)
#define STEM_PIN(a_, b_) __asm__("" : "+t"(a_), "+t"(b_))
#else
#define STEM_PIN(a_, b_) (void)0
#endif

// ---- the EQ ---------------------------------------------------------------------------------------------------------------

// One band y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2 on both channels of a block, in place. sL_ / sR_: the band's history
// x1, x2, y1, y2 (an EqState).
DSPINLINE void stemEqBandPair(float b0_, float b1_, float b2_, float a1_, float a2_, float* sL_, float* sR_, float* l_, float* r_, uint16_t n_) {
    float lx1 = sL_[0], lx2 = sL_[1], ly1 = sL_[2], ly2 = sL_[3];
    float rx1 = sR_[0], rx2 = sR_[1], ry1 = sR_[2], ry2 = sR_[3];
    for (uint16_t i = 0; i < n_; i++) {
        const float xl = l_[i], xr = r_[i];
        float fl = (b0_ * xl) + (b1_ * lx1) + (b2_ * lx2) - (a2_ * ly2);  // all but the last output's term: ready early
        float fr = (b0_ * xr) + (b1_ * rx1) + (b2_ * rx2) - (a2_ * ry2);
        STEM_PIN(fl, fr);
        const float yl = fl - (a1_ * ly1);
        const float yr = fr - (a1_ * ry1);
        lx2 = lx1, lx1 = xl, ly2 = ly1, ly1 = yl;
        rx2 = rx1, rx1 = xr, ry2 = ry1, ry1 = yr;
        l_[i] = yl;
        r_[i] = yr;
    }
    sL_[0] = lx1, sL_[1] = lx2, sL_[2] = ly1, sL_[3] = ly2;
    sR_[0] = rx1, sR_[1] = rx2, sR_[2] = ry1, sR_[3] = ry2;
}

// ---- the filters ----------------------------------------------------------------------------------------------------------

// One section's coefficients at one sample: the TPT gains, and m, the term of v1 in the output (y = mx x + m v1 + m2 v2;
// the one-pole: a1 is its gain, y = mx x + m2 lp).
struct GlideRow {
    float a1, a2, a3, m;
};

// A structure's output mix (GlideShape::out): the share of the input and of v2 (m2), and the sign of k in m.
struct GlideMix {
    float mx, m2, mk;
};

inline GlideMix glideMixOf(uint8_t kind_, uint8_t out_) {
    if (kind_ == 1) return (out_ == 2) ? GlideMix{1.0f, -1.0f, 0.0f} : GlideMix{0.0f, 1.0f, 0.0f};
    switch (out_) {
        case 1: return {0.0f, 1.0f, 0.0f};    // low-pass: v2
        case 2: return {1.0f, -1.0f, -1.0f};  // high-pass: x - k v1 - v2
        case 3: return {0.0f, 0.0f, 1.0f};    // band-pass: k v1
        default: return {1.0f, 0.0f, -1.0f};  // notch: x - k v1
    }
}

inline GlideRow glideRowOf(const GlideSvf& c_, float mk_) { return {c_.a1, c_.a2, c_.a3, mk_ * c_.k}; }

// The longest block the copies take: the audio block (I2S_BLOCK_SIZE; the tables and the buffers on the stack are this long).
const uint8_t kStemCopyBlock = 32;

// What every copy of one filter runs in one block (glideRunWith's values, worked out once): the structure, its
// coefficients sample by sample, the DRIVE and the crossfade from the old structure.
struct GlideTable {
    uint8_t kind = 0, oldKind = 0;
    bool drive = false, fading = false;
    GlideMix mix{0.0f, 1.0f, 0.0f}, oldMix{0.0f, 1.0f, 0.0f};
    GlideRow row[kStemCopyBlock][2];  // the running structure, [sample][section]
    GlideRow oldRow[2];               // the old one (frozen coefficients)
    float drv[kStemCopyBlock];        // DRIVE, when it is above 0
    float w[kStemCopyBlock];          // the running structure's share while fading (the S-curve)
};

// After glideBlock(): the table of this block (n_ samples, at most kStemCopyBlock).
inline void glideTableMake(const FilterGlide& g_, GlideTable& t_, uint16_t n_) {
    const GlideShape& cur = g_.cur;
    const float invN = 1.0f / static_cast<float>(n_);
    t_.kind = cur.kind;
    t_.mix = glideMixOf(cur.kind, cur.out);
    t_.drive = (g_.driveStart > 0.0f) || (g_.drive > 0.0f);
    t_.fading = g_.fading;
    const bool ramp1 = (cur.kind >= 2) && ((g_.s1Start.k != cur.s1.k) || (g_.s1Start.a1 != cur.s1.a1) || (g_.s1Start.a2 != cur.s1.a2) || (g_.s1Start.a3 != cur.s1.a3));
    const bool ramp2 = (cur.kind == 3) && ((g_.s2Start.k != cur.s2.k) || (g_.s2Start.a1 != cur.s2.a1) || (g_.s2Start.a2 != cur.s2.a2) || (g_.s2Start.a3 != cur.s2.a3));
    for (uint16_t i = 0; i < n_; i++) {
        const float t = static_cast<float>(i + 1) * invN;
        GlideSvf c1 = cur.s1, c2 = cur.s2;
        if (ramp1) glideLerp(c1, g_.s1Start, cur.s1, t);
        if (ramp2) glideLerp(c2, g_.s2Start, cur.s2, t);
        if (cur.kind == 1) {
            t_.row[i][0] = {g_.opStart + t * (cur.op - g_.opStart), 0.0f, 0.0f, 0.0f};
        } else {
            t_.row[i][0] = glideRowOf(c1, t_.mix.mk);
            t_.row[i][1] = glideRowOf(c2, t_.mix.mk);
        }
        t_.drv[i] = g_.driveStart + t * (g_.drive - g_.driveStart);
        const float a = g_.fadeStart + t * (g_.fade - g_.fadeStart);
        t_.w[i] = a * a * (3.0f - 2.0f * a);
    }
    if (t_.fading) {
        const GlideShape& o = g_.old;
        t_.oldKind = o.kind;
        t_.oldMix = glideMixOf(o.kind, o.out);
        t_.oldRow[0] = (o.kind == 1) ? GlideRow{o.op, 0.0f, 0.0f, 0.0f} : glideRowOf(o.s1, t_.oldMix.mk);
        t_.oldRow[1] = glideRowOf(o.s2, t_.oldMix.mk);
    }
}

// One TPT section on one channel (glideSvfRun with the output as a mix).
DSPINLINE float glideRowRun(const GlideRow& c_, float mx_, float m2_, GlideSvfState& s_, float x_) {
    const float v3 = x_ - s_.ic2;
    const float v1 = c_.a1 * s_.ic1 + c_.a2 * v3;
    const float v2 = s_.ic2 + c_.a2 * s_.ic1 + c_.a3 * v3;
    s_.ic1 = 2.0f * v1 - s_.ic1;
    s_.ic2 = 2.0f * v2 - s_.ic2;
    return (mx_ * x_ + c_.m * v1) + m2_ * v2;
}

// One structure on both channels of a block: rows_ advances by step_ rows a sample (2: the table; 0: frozen coefficients).
// The states are held in locals through the block. One copy of the code (the flash is nearly full).
DSPONECOPY inline void glideStructPair(uint8_t kind_, const GlideMix& mix_, const GlideRow* rows_, uint8_t step_, GlideChannel& l_, GlideChannel& r_, const float* inL_,
                                        const float* inR_, float* outL_, float* outR_, uint16_t n_) {
    const float mx = mix_.mx, m2 = mix_.m2;
    if (kind_ == 1) {
        float sl = l_.op, sr = r_.op;
        for (uint16_t i = 0; i < n_; i++, rows_ += step_) {
            const float g = rows_[0].a1, xl = inL_[i], xr = inR_[i];
            const float vl = (xl - sl) * g, vr = (xr - sr) * g;
            const float lpl = vl + sl, lpr = vr + sr;
            sl = lpl + vl, sr = lpr + vr;
            outL_[i] = mx * xl + m2 * lpl;
            outR_[i] = mx * xr + m2 * lpr;
        }
        l_.op = sl, r_.op = sr;
    } else if (kind_ == 2) {
        GlideSvfState al = l_.s1, ar = r_.s1;
        for (uint16_t i = 0; i < n_; i++, rows_ += step_) {
            const GlideRow c = rows_[0];
            const float yl = glideRowRun(c, mx, m2, al, inL_[i]);
            const float yr = glideRowRun(c, mx, m2, ar, inR_[i]);
            outL_[i] = yl, outR_[i] = yr;
        }
        l_.s1 = al, r_.s1 = ar;
    } else if (kind_ == 3) {
        GlideSvfState al = l_.s1, ar = r_.s1, bl = l_.s2, br = r_.s2;
        for (uint16_t i = 0; i < n_; i++, rows_ += step_) {
            const GlideRow c1 = rows_[0], c2 = rows_[1];
            const float yl = glideRowRun(c1, mx, m2, al, inL_[i]);
            const float yr = glideRowRun(c1, mx, m2, ar, inR_[i]);
            outL_[i] = glideRowRun(c2, mx, m2, bl, yl);
            outR_[i] = glideRowRun(c2, mx, m2, br, yr);
        }
        l_.s1 = al, r_.s1 = ar, l_.s2 = bl, r_.s2 = br;
    } else {
        for (uint16_t i = 0; i < n_; i++) outL_[i] = inL_[i], outR_[i] = inR_[i];
    }
}

// One copy of a filter on both channels: in_ through DRIVE and the filter into wet_ (glideRunWith on each channel).
// st_ / os_: the copy's states of the running and the old structure, [channel]. n_ at most kStemCopyBlock.
inline void glideCopyPair(const GlideTable& t_, GlideChannel* st_, GlideChannel* os_, const float* inL_, const float* inR_, float* wetL_, float* wetR_, uint16_t n_) {
    float dl[kStemCopyBlock], dr[kStemCopyBlock];
    if (t_.drive) {
        for (uint16_t i = 0; i < n_; i++) {
            dl[i] = glideDrive(inL_[i], t_.drv[i]);
            dr[i] = glideDrive(inR_[i], t_.drv[i]);
        }
        inL_ = dl, inR_ = dr;
    }
    glideStructPair(t_.kind, t_.mix, &t_.row[0][0], 2, st_[0], st_[1], inL_, inR_, wetL_, wetR_, n_);
    if (t_.fading) {
        float ol[kStemCopyBlock], orr[kStemCopyBlock];
        glideStructPair(t_.oldKind, t_.oldMix, t_.oldRow, 0, os_[0], os_[1], inL_, inR_, ol, orr, n_);
        for (uint16_t i = 0; i < n_; i++) {
            wetL_[i] = ol[i] + t_.w[i] * (wetL_[i] - ol[i]);
            wetR_[i] = orr[i] + t_.w[i] * (wetR_[i] - orr[i]);
        }
    }
}

#endif
