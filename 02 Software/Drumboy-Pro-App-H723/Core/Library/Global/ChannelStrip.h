// The channel strip (backlog 71): a sound chain for one layer, run on the layer's own buffer before the layer goes to the
// mixer. Hardware-free so it can be tested on a PC (02 Software/tests, test_channelstrip). Filter 1 and 2 are not part of it.
//
// The order is fixed: ENV, DRIVE, FILTER, EQ, COMP, IMAGE. Each block has its own switch (bit in ChSettings::on); a block that is
// off costs nothing and a strip with every block off leaves the buffer untouched, bit for bit.
//   ENV     attack (a ramp up, 1 ms to 2 s) and then decay (an exponential tail from the end of the attack: the time to -60 dB);
//           decay 100 = no decay. Until V1.26 the attack went up to 50 ms only and the decay ran from the note's start, so the
//           attack could not be heard (owner, 2026-12-18) and a long one met a sound already decayed
//   DRIVE   a soft saturation, run at twice the sample rate (halfband filters) so it does not alias; a full-scale input stays
//           within about 1 dB of full scale (the filter overshoots a clipped wave by up to 9 %); the oversampling filters
//           delay the layer by 7 samples (0.16 ms)
//   FILTER  LP, HP, BP or notch with 6, 12 or 24 dB per octave (FilterCurve.h's design, the same as Filter 1 and 2), and an
//           extra 12 dB high-pass
//   EQ      one band: bell, low shelf or high shelf
//   COMP    peak detector, threshold, ratio, attack, release and makeup, from the layer itself or from another layer's buffer
//           (the sidechain); the gain is worked out once per block and ramped across it
//   IMAGE   the stereo image (backlog 71): SPREAD turns a mono layer into a decorrelated pair (all-pass chains, 0 to 100 %),
//           WIDTH scales the side signal (0 = mono, 50 = as it is, 100 = twice the side), BASS MONO high-passes the side signal
//           (24 dB per octave, corner 40 to 400 Hz) so everything below it is mono: the middle is never touched, so a mono
//           signal comes out exactly as it went in and the lows keep their phase and level. The layer's pan stays where it
//           is (Pan.h) and works on the pair this block makes.
// Settings are 0..100 style indices, so the page, the LFO and the file all speak the same small numbers.
//
// Without clicks (V1.24, backlog 78): until V1.23 a new FILTER, EQ or BASS MONO setting (the page, an LFO, the automation)
// designed new biquad coefficients that the next sample used, so a sweep went in steps and a TYPE or SLOPE change clicked.
// Now they move as FILTER 1 and 2 do since V1.23 (FilterGlide.h): TPT state-variable filters with the same response at rest
// (the bilinear transform of the same analog filters, prewarped at the same frequency), the frequency glides on a log axis
// (10 ms), the Q (15 ms) and the EQ gain (10 ms) glide, the coefficients are ramped sample by sample, and a new TYPE or SLOPE
// is crossfaded (20 ms, S-curve). Switching FILTER, its HIGH PASS, the EQ or BASS MONO on or off fades too (the filter
// crossfades with the dry signal, the EQ gain glides from or to 0 dB), and the strip keeps running until the fade is over.
// DRIVE's AMOUNT, WIDTH and SPREAD are ramped through the block. A strip that starts from rest (a new sound after silence)
// takes its settings at once, as before.
#ifndef __CHANNELSTRIP_H
#define __CHANNELSTRIP_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <new>

#include "DspMath.h"
#include "FilterCurve.h"
#include "FixedText.h"
#include "FilterGlide.h"

enum ChBlock : uint8_t { CH_ENV = 0, CH_DRIVE, CH_FILTER, CH_EQ, CH_COMP, CH_IMAGE, CH_BLOCKS };
const uint8_t kChSide = 10;          // compSide: 0 = the layer itself, 1..10 = that layer's buffer
const uint8_t kChMaxIndex = 100;
const uint8_t kChEqGainSteps = 72;   // eqGain 0..72 = -18 .. +18 dB in half dB
const uint8_t kChRatios = 14;

struct ChSettings {
    uint8_t on;  // bit k = block k (ChBlock) is on
    uint8_t envAttack, envDecay;
    uint8_t driveAmount;
    uint8_t filterType, filterSlope, filterCutoff, filterReson, filterHp;  // type 1 LP, 2 HP, 3 BP, 4 notch; slope 0..2; hp 0 = off
    uint8_t eqType, eqFreq, eqGain, eqQ;                                   // type 0 bell, 1 low shelf, 2 high shelf
    uint8_t compThresh, compRatio, compAttack, compRelease, compMakeup, compSide;
    uint8_t imgWidth, imgBass, imgSpread;                                  // width 0..100 (50 = 100 %), bass mono 0 = off, 1..100 = 40..400 Hz, spread 0..100
};

inline ChSettings chDefaults() {
    ChSettings s;
    memset(&s, 0, sizeof s);
    s.envAttack = 0;
    s.envDecay = 60;
    s.driveAmount = 30;
    s.filterType = 1;
    s.filterSlope = 1;
    s.filterCutoff = 75;  // about 3 kHz
    s.filterReson = 20;
    s.filterHp = 0;
    s.eqType = 0;
    s.eqFreq = 50;  // about 630 Hz
    s.eqGain = 36;  // 0 dB
    s.eqQ = 30;
    s.compThresh = 70;
    s.compRatio = 6;
    s.compAttack = 30;
    s.compRelease = 50;
    s.compMakeup = 0;
    s.compSide = 0;
    s.imgWidth = 50;
    s.imgBass = 0;
    s.imgSpread = 0;
    return s;
}

inline bool chOn(const ChSettings& s_, ChBlock b_) { return (s_.on & (1u << b_)) != 0; }

// --- The parameter scales -------------------------------------------------------------------------------------
inline float chHz(uint8_t i_) { return 20.0f * powf(10.0f, 3.0f * static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_) / 100.0f); }  // 20 Hz .. 20 kHz
inline float chQ(uint8_t i_) { return 0.5f * powf(20.0f, static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_) / 100.0f); }           // 0.5 .. 10
// noinline: one copy instead of one per caller saves about 1.5 KB of flash; it runs once per block, not per sample
__attribute__((noinline)) inline float chAttackMs(uint8_t i_) { return (i_ == 0) ? 0.0f : powf(2000.0f, static_cast<float>((i_ > kChMaxIndex ? kChMaxIndex : i_) - 1) / 99.0f); }  // 0 = none, 1 ms .. 2 s
inline float chDecayMs(uint8_t i_) { return (i_ >= kChMaxIndex) ? 0.0f : 10.0f * powf(400.0f, static_cast<float>(i_) / 99.0f); }       // 10 ms .. 4 s; 0 = none
inline float chEqDb(uint8_t i_) { return (static_cast<float>(i_ > kChEqGainSteps ? kChEqGainSteps : i_) - 36.0f) * 0.5f; }              // -18 .. +18 dB
inline float chThreshDb(uint8_t i_) { return -60.0f + 0.6f * static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_); }                 // -60 .. 0 dB
inline float chRatio(uint8_t i_) {
    static const float kRatio[kChRatios] = {1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 16.0f, 20.0f};
    return kRatio[i_ < kChRatios ? i_ : kChRatios - 1];
}
inline float chCompAttackMs(uint8_t i_) { return 0.1f * powf(1000.0f, static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_) / 100.0f); }    // 0.1 .. 100 ms
inline float chCompReleaseMs(uint8_t i_) { return 10.0f * powf(200.0f, static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_) / 100.0f); }  // 10 ms .. 2 s
inline float chBassHz(uint8_t i_) { return 40.0f * powf(10.0f, static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_) / 100.0f); }  // 1..100 = 40 .. 400 Hz
inline float chMakeupDb(uint8_t i_) { return 0.3f * static_cast<float>(i_ > kChMaxIndex ? kChMaxIndex : i_); }                          // 0 .. 30 dB

// --- The blocks ----------------------------------------------------------------------------------------------
// One EQ band, from the RBJ cookbook: the response the EQ has (until V1.23 it ran as this biquad; test_channelstrip compares).
inline void chEqDesign(uint8_t type_, float hz_, float gainDb_, float q_, float rate_, BiquadCoef& c_) {
    if (hz_ > 0.45f * rate_) hz_ = 0.45f * rate_;
    const float a = powf(10.0f, gainDb_ / 40.0f), w = 6.2831853f * hz_ / rate_, cs = cosf(w), sn = sinf(w), alpha = sn / (2.0f * q_);
    float b0, b1, b2, a0, a1, a2;
    if (type_ == 1) {
        const float r = 2.0f * sqrtf(a) * alpha;
        b0 = a * ((a + 1.0f) - (a - 1.0f) * cs + r), b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * cs), b2 = a * ((a + 1.0f) - (a - 1.0f) * cs - r);
        a0 = (a + 1.0f) + (a - 1.0f) * cs + r, a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * cs), a2 = (a + 1.0f) + (a - 1.0f) * cs - r;
    } else if (type_ == 2) {
        const float r = 2.0f * sqrtf(a) * alpha;
        b0 = a * ((a + 1.0f) + (a - 1.0f) * cs + r), b1 = -2.0f * a * ((a - 1.0f) + (a + 1.0f) * cs), b2 = a * ((a + 1.0f) + (a - 1.0f) * cs - r);
        a0 = (a + 1.0f) - (a - 1.0f) * cs + r, a1 = 2.0f * ((a - 1.0f) - (a + 1.0f) * cs), a2 = (a + 1.0f) - (a - 1.0f) * cs - r;
    } else {
        b0 = 1.0f + alpha * a, b1 = -2.0f * cs, b2 = 1.0f - alpha * a;
        a0 = 1.0f + alpha / a, a1 = -2.0f * cs, a2 = 1.0f - alpha / a;
    }
    const float inv = 1.0f / a0;
    c_.b0 = b0 * inv, c_.b1 = b1 * inv, c_.b2 = b2 * inv, c_.a1 = a1 * inv, c_.a2 = a2 * inv;
}

// The EQ band as a TPT state-variable filter (Simper): y = m0 x + m1 band + m2 low. The same analog prototypes as the RBJ
// bell and shelves, prewarped at the same frequency, so the response is the one of chEqDesign(); unlike a biquad it can move
// while it plays. At 0 dB it is y = x exactly.
const float kChEqGainMs = 10.0f;  // the EQ gain's time constant

struct ChEqCoef {
    float a1, a2, a3, m0, m1, m2;
};

inline void chEqSvfDesign(ChEqCoef& c_, uint8_t type_, float hz_, float db_, float q_, float rate_) {
    if (hz_ > 0.45f * rate_) hz_ = 0.45f * rate_;
    if (hz_ < 1.0f) hz_ = 1.0f;
    if (q_ < 0.05f) q_ = 0.05f;
    const float a = exp2f(db_ * 0.083048202f);  // 10^(dB/40)
    float g = tanf(3.14159265f * hz_ / rate_), k;
    if (type_ == 1) {  // low shelf
        g /= sqrtf(a);
        k = 1.0f / q_;
        c_.m0 = 1.0f, c_.m1 = k * (a - 1.0f), c_.m2 = a * a - 1.0f;
    } else if (type_ == 2) {  // high shelf
        g *= sqrtf(a);
        k = 1.0f / q_;
        c_.m0 = a * a, c_.m1 = k * (1.0f - a) * a, c_.m2 = 1.0f - a * a;
    } else {  // bell
        k = 1.0f / (q_ * a);
        c_.m0 = 1.0f, c_.m1 = k * (a * a - 1.0f), c_.m2 = 0.0f;
    }
    c_.a1 = 1.0f / (1.0f + g * (g + k));
    c_.a2 = g * c_.a1;
    c_.a3 = g * c_.a2;
}

DSPINLINE float chEqSvfRun(const ChEqCoef& c_, GlideSvfState& s_, float x_) {
    const float v3 = x_ - s_.ic2;
    const float v1 = c_.a1 * s_.ic1 + c_.a2 * v3;
    const float v2 = s_.ic2 + c_.a2 * s_.ic1 + c_.a3 * v3;
    s_.ic1 = 2.0f * v1 - s_.ic1;
    s_.ic2 = 2.0f * v2 - s_.ic2;
    return c_.m0 * x_ + c_.m1 * v1 + c_.m2 * v2;
}

// The EQ's glide. FRESH: never ran since the strip started from rest (it takes its settings at once). RUNNING: it plays.
// PARKED: switched off and back at 0 dB, nothing runs (switched on again, the gain glides up from 0 dB).
enum ChEqMode : uint8_t { CH_EQ_FRESH = 0, CH_EQ_RUNNING, CH_EQ_PARKED };

struct ChEqGlide {
    float cFreq, cQ, cGain, fadeStep, rate;  // constants (chEqInit)
    uint8_t mode, type, seenType;
    bool fading;                             // a TYPE change: the old type plays on frozen and fades out
    float logHz, db, q, fade, fadeStart;
    ChEqCoef cur, start, old;                // the coefficients at the end and the start of this block, the old type's
    GlideSvfState ch[2], oldCh[2];
};

inline void chEqInit(ChEqGlide& e_, float rate_, uint16_t block_) {
    e_ = ChEqGlide();
    e_.rate = rate_;
    e_.cFreq = glideBlockCoef(kGlideFreqMs, rate_, block_);
    e_.cQ = glideBlockCoef(kGlideQMs, rate_, block_);
    e_.cGain = glideBlockCoef(kChEqGainMs, rate_, block_);
    e_.fadeStep = static_cast<float>(block_) / (kGlideFadeMs * 0.001f * rate_);
}

// Once per block: on_ the EQ's switch, the rest its settings. True when the EQ runs in this block.
inline bool chEqBlock(ChEqGlide& e_, bool on_, uint8_t type_, float hz_, float db_, float q_) {
    const float logT = log2f((hz_ < 1.0f) ? 1.0f : hz_);
    const float dbT = on_ ? db_ : 0.0f;
    if (e_.mode != CH_EQ_RUNNING) {
        if (!on_) return false;  // off and flat: nothing runs
        e_.db = (e_.mode == CH_EQ_FRESH) ? dbT : 0.0f;  // from rest at once; switched on while it plays, from 0 dB
        e_.mode = CH_EQ_RUNNING;
        e_.logHz = logT;
        e_.q = q_;
        e_.type = e_.seenType = type_;
        e_.fading = false;
        e_.fade = e_.fadeStart = 1.0f;
        for (uint8_t c = 0; c < 2; c++) e_.ch[c] = e_.oldCh[c] = GlideSvfState();
        chEqSvfDesign(e_.cur, e_.type, exp2f(e_.logHz), e_.db, e_.q, e_.rate);
        e_.start = e_.cur;
        return true;
    }
    e_.start = e_.cur;
    e_.fadeStart = e_.fade;
    if (e_.fading) {
        e_.fade += e_.fadeStep;
        if (e_.fade >= 1.0f) e_.fade = 1.0f;
    }
    // a new TYPE, once it stood for a block and no crossfade runs: the old one plays on frozen, the new one goes on from
    // the same states (the same state-variable core)
    const bool stable = (type_ == e_.seenType);
    e_.seenType = type_;
    bool swap = false;
    if (stable && (type_ != e_.type) && (!e_.fading || (e_.fadeStart >= 1.0f))) {
        e_.old = e_.cur;
        for (uint8_t c = 0; c < 2; c++) e_.oldCh[c] = e_.ch[c];
        e_.type = type_;
        e_.fading = true;
        e_.fade = e_.fadeStart = 0.0f;
        swap = true;
    }
    if (e_.fading && !swap && (e_.fadeStart >= 1.0f)) e_.fading = false;
    // glides
    float d = e_.cFreq * (logT - e_.logHz);
    if (d > kGlideMaxOctaves) d = kGlideMaxOctaves;
    if (d < -kGlideMaxOctaves) d = -kGlideMaxOctaves;
    const bool freqMoving = fabsf(logT - e_.logHz) > 1.0e-5f;
    e_.logHz = freqMoving ? (e_.logHz + d) : logT;
    const bool qMoving = fabsf(q_ - e_.q) > 1.0e-5f;
    e_.q = qMoving ? (e_.q + e_.cQ * (q_ - e_.q)) : q_;
    const bool dbMoving = fabsf(dbT - e_.db) > 1.0e-3f;
    e_.db = dbMoving ? (e_.db + e_.cGain * (dbT - e_.db)) : dbT;
    if (swap || freqMoving || qMoving || dbMoving || (e_.db != dbT)) chEqSvfDesign(e_.cur, e_.type, exp2f(e_.logHz), e_.db, e_.q, e_.rate);
    if (swap) e_.start = e_.cur;  // no ramp across types
    if (!on_ && (e_.db == 0.0f) && !e_.fading) e_.mode = CH_EQ_PARKED;  // this block ends at 0 dB: the next ones do not run
    return true;
}

// One block of one channel in place, after chEqBlock() said it runs.
inline void chEqRun(ChEqGlide& e_, uint8_t channel_, float* x_, uint16_t n_) {
    GlideSvfState& st = e_.ch[channel_ & 1];
    GlideSvfState& os = e_.oldCh[channel_ & 1];
    const ChEqCoef a = e_.start, b = e_.cur;
    const bool ramp = (memcmp(&a, &b, sizeof a) != 0);
    const float invN = 1.0f / static_cast<float>(n_);
    for (uint16_t i = 0; i < n_; i++) {
        const float t = static_cast<float>(i + 1) * invN;
        ChEqCoef c = b;
        if (ramp) {
            c.a1 = a.a1 + t * (b.a1 - a.a1);
            c.a2 = a.a2 + t * (b.a2 - a.a2);
            c.a3 = a.a3 + t * (b.a3 - a.a3);
            c.m0 = a.m0 + t * (b.m0 - a.m0);
            c.m1 = a.m1 + t * (b.m1 - a.m1);
            c.m2 = a.m2 + t * (b.m2 - a.m2);
        }
        const float x = finiteOrZero(x_[i]);
        float y = chEqSvfRun(c, st, x);
        if (e_.fading) {
            const float f = e_.fadeStart + t * (e_.fade - e_.fadeStart);
            const float w = f * f * (3.0f - 2.0f * f);  // S-curve
            const float yo = chEqSvfRun(e_.old, os, x);
            y = yo + w * (y - yo);
        }
        x_[i] = y;
    }
    if (!isFiniteBits(st.ic1) || !isFiniteBits(st.ic2)) st = GlideSvfState();  // one bad value must not poison the history for good
    if (!isFiniteBits(os.ic1) || !isFiniteBits(os.ic2)) os = GlideSvfState();
}

// A glided filter (FilterGlide.h) plays in this block: it is on, or fading in or out.
inline bool chGlideRuns(const FilterGlide& g_) { return g_.running && ((g_.cur.kind != 0) || g_.fading); }

inline void chGlideSanitize(FilterGlide& g_) {
    for (uint8_t c = 0; c < 2; c++) {
        GlideChannel* k[2] = {&g_.ch[c], &g_.oldCh[c]};
        for (uint8_t j = 0; j < 2; j++) {
            if (!isFiniteBits(k[j]->s1.ic1) || !isFiniteBits(k[j]->s1.ic2) || !isFiniteBits(k[j]->s2.ic1) || !isFiniteBits(k[j]->s2.ic2) || !isFiniteBits(k[j]->op)) glideClear(*k[j]);
        }
    }
}

// The drive curve: the rational tanh, exact in slope at 0 and limited to +-1 (above |3| it is the limit).
DSPINLINE float chShape(float v_) {
    if (v_ > 3.0f) return 1.0f;
    if (v_ < -3.0f) return -1.0f;
    return v_ * (27.0f + v_ * v_) / (27.0f + 9.0f * v_ * v_);
}
inline float chDriveGain(uint8_t amount_) {
    const float g = 0.25f * static_cast<float>(amount_ > kChMaxIndex ? kChMaxIndex : amount_);
    return (g < 0.05f) ? 0.05f : g;  // 0.05 is linear to the eye; 25 is hard
}

struct ChDriveState {
    float w[8];    // the input, newest first
    float yo[8];   // the shaped in-between samples, newest first
    float ye[4];   // the shaped samples, newest first
    ChDriveState() { memset(this, 0, sizeof *this); }
};

// The drive, one sample, at twice the sample rate: the in-between sample is interpolated with a 15-tap halfband, both are
// shaped, and the pair is filtered and decimated with the same halfband. The output is 7 input samples late.
inline float chDriveSample(ChDriveState& s_, float x_, float g_, float norm_) {
    static const float kH1 = 0.298736f, kH3 = -0.058863f, kH5 = 0.010956f, kH7 = -0.000665f;
    for (int k = 7; k > 0; k--) s_.w[k] = s_.w[k - 1];
    s_.w[0] = x_;
    const float mid = 2.0f * (kH1 * (s_.w[4] + s_.w[3]) + kH3 * (s_.w[5] + s_.w[2]) + kH5 * (s_.w[6] + s_.w[1]) + kH7 * (s_.w[7] + s_.w[0]));
    for (int k = 7; k > 0; k--) s_.yo[k] = s_.yo[k - 1];
    for (int k = 3; k > 0; k--) s_.ye[k] = s_.ye[k - 1];
    s_.yo[0] = chShape(mid * g_) * norm_;
    s_.ye[0] = chShape(s_.w[4] * g_) * norm_;
    return 0.5f * s_.ye[3] + kH1 * (s_.yo[3] + s_.yo[4]) + kH3 * (s_.yo[2] + s_.yo[5]) + kH5 * (s_.yo[1] + s_.yo[6]) + kH7 * (s_.yo[0] + s_.yo[7]);
}

struct ChState {
    // ENV
    float envAttackRamp = 1.0f, envGain = 1.0f;
    // DRIVE: the gain at the end of the last block (0: DRIVE did not run, the next block starts at its setting)
    ChDriveState drive[2];
    float driveG = 0.0f;
    // FILTER: the extra high-pass and the filter; EQ: one band (both channels)
    FilterGlide fHp = FilterGlide(), fMain = FilterGlide();
    ChEqGlide eq = ChEqGlide();
    // COMP
    float compEnv = 0.0f, compGain = 1.0f;
    // IMAGE: the all-pass chains of the spread, WIDTH and SPREAD at the end of the last block (-1: the next block starts at the
    // setting), and the bass mono high-pass of the side signal
    float apA[4], apB[4];
    float imgWidthNow = -1.0f, imgSpreadNow = -1.0f;
    FilterGlide bass = FilterGlide();
    // the rate and block length the glides were set up for (0: not yet)
    float designRate = 0.0f;
    uint16_t designBlock = 0;
    // the sound went past the strip dry (every block off): what is switched on next fades in, it does not start at once
    bool dry = false;
    ChState() {
        memset(apA, 0, sizeof apA);
        memset(apB, 0, sizeof apB);
    }
};

// The chain starts again from rest, built in place (a state is about 1.3 KB: no copy on the audio interrupt's stack).
inline void chReset(ChState& st_) {
    st_.~ChState();
    new (&st_) ChState();
}

// A new note: the envelope starts again.
inline void chTrigger(ChState& st_) {
    st_.envAttackRamp = 0.0f;
    st_.envGain = 1.0f;
}

// The strip did not run for this block (every block off): the sound went past it dry.
inline void chPassDry(ChState& st_) { st_.dry = true; }

// Something of the chain still plays although its switch may be off: a filter or the EQ fading out.
inline bool chBusy(const ChState& st_) { return chGlideRuns(st_.fHp) || chGlideRuns(st_.fMain) || (st_.eq.mode == CH_EQ_RUNNING) || chGlideRuns(st_.bass); }

inline void chSetup(ChState& st_, float rate_, uint16_t n_) {
    glideInit(st_.fHp, rate_, n_);
    glideInit(st_.fMain, rate_, n_);
    glideInit(st_.bass, rate_, n_);
    chEqInit(st_.eq, rate_, n_);
    st_.designRate = rate_;
    st_.designBlock = n_;
}

// Runs the strip on n_ samples in place. l_ is the layer's buffer; r_ its right channel when stereo_ is true (a stereo
// sample), else null or a scratch buffer: the IMAGE block fills it from the mono signal. side_ is the sidechain buffer of
// the COMP (null: the layer itself). Returns true when r_ holds the right channel afterwards (the layer was stereo, or the
// IMAGE block made it so). A strip with every block off returns at once and leaves the buffers as they are, once what was
// switched off has faded out (chBusy). n_ is the same every call. A strip that starts from rest (a new state) takes its settings
// at once; after blocks that went past dry (every block off) what is switched on fades in.
inline bool chProcess(const ChSettings& s_, ChState& st_, float* l_, float* r_, bool stereo_, const float* side_, uint16_t n_, float rate_) {
    if (((s_.on & ((1u << CH_BLOCKS) - 1u)) == 0) && !chBusy(st_)) {
        chPassDry(st_);
        return stereo_;
    }
    const uint8_t chans = (stereo_ && (r_ != nullptr)) ? 2 : 1;
    float* buf[2] = {l_, r_};
    if ((st_.designRate != rate_) || (st_.designBlock != n_)) chSetup(st_, rate_, n_);
    if (st_.dry) {  // the sound went past dry until now: the filters start at TYPE 0 (they pass) and the EQ at 0 dB, then fade in
        st_.dry = false;
        FilterGlide* g[3] = {&st_.fHp, &st_.fMain, &st_.bass};
        for (uint8_t k = 0; k < 3; k++) {
            if (!g[k]->running) glideBlock(*g[k], 0, 1, 1000.0f, 0.70710678f, 0.0f);
        }
        if (st_.eq.mode == CH_EQ_FRESH) st_.eq.mode = CH_EQ_PARKED;
    }

    // ENV: the ramp, then the tail, multiply both channels alike
    if (chOn(s_, CH_ENV)) {
        const float atkMs = chAttackMs(s_.envAttack), decMs = chDecayMs(s_.envDecay);
        const float atkStep = (atkMs > 0.0f) ? 1000.0f / (atkMs * rate_) : 1.0f;
        const float decMul = (decMs > 0.0f) ? expf(-6.9077553f * 1000.0f / (decMs * rate_)) : 1.0f;
        // ATTACK 0 means no ramp: the first sample of a note comes through at full level (the ramp used to start at 0 and so
        // muted it, which cuts the front of a hard transient)
        float ramp = (atkMs > 0.0f) ? st_.envAttackRamp : 1.0f, gain = st_.envGain;
        for (uint16_t i = 0; i < n_; i++) {
            const float g = ramp * gain;
            for (uint8_t c = 0; c < chans; c++) buf[c][i] *= g;
            if (ramp < 1.0f) {
                ramp += atkStep;
                if (ramp > 1.0f) ramp = 1.0f;
            } else {
                gain *= decMul;  // the decay starts where the attack ends
            }
        }
        if (gain < 1.0e-9f) gain = 0.0f;
        st_.envAttackRamp = ramp;
        st_.envGain = gain;
    }
    // DRIVE: the gain is ramped from the last block's to this one's, the normalisation follows it sample by sample
    if (chOn(s_, CH_DRIVE)) {
        const float g1 = chDriveGain(s_.driveAmount), n1 = 1.0f / chShape(g1);
        const float g0 = (st_.driveG > 0.0f) ? st_.driveG : g1;
        if (g0 == g1) {
            for (uint8_t c = 0; c < chans; c++) {
                for (uint16_t i = 0; i < n_; i++) buf[c][i] = chDriveSample(st_.drive[c], finiteOrZero(buf[c][i]), g1, n1);
            }
        } else {
            const float dg = (g1 - g0) / static_cast<float>(n_);
            for (uint8_t c = 0; c < chans; c++) {
                float g = g0;
                for (uint16_t i = 0; i < n_; i++) {
                    g += dg;
                    buf[c][i] = chDriveSample(st_.drive[c], finiteOrZero(buf[c][i]), g, 1.0f / chShape(g));
                }
            }
        }
        st_.driveG = g1;
    } else {
        st_.driveG = 0.0f;
    }
    // FILTER (the extra high-pass first): switched off, each part crossfades to the dry signal (TYPE 0 passes)
    {
        const bool on = chOn(s_, CH_FILTER);
        glideBlock(st_.fHp, (on && (s_.filterHp > 0)) ? 2 : 0, 1, chHz(s_.filterHp), 0.70710678f, 0.0f);
        glideBlock(st_.fMain, on ? s_.filterType : 0, s_.filterSlope, chHz(s_.filterCutoff), chQ(s_.filterReson), 0.0f);
        const bool hp = chGlideRuns(st_.fHp), flt = chGlideRuns(st_.fMain);
        if (hp || flt) {
            for (uint8_t c = 0; c < chans; c++) {
                for (uint16_t i = 0; i < n_; i++) buf[c][i] = finiteOrZero(buf[c][i]);
                if (hp) glideRun(st_.fHp, c, buf[c], buf[c], n_);
                if (flt) glideRun(st_.fMain, c, buf[c], buf[c], n_);
            }
            chGlideSanitize(st_.fHp);
            chGlideSanitize(st_.fMain);
        }
    }
    // EQ
    if (chEqBlock(st_.eq, chOn(s_, CH_EQ), s_.eqType, chHz(s_.eqFreq), chEqDb(s_.eqGain), chQ(s_.eqQ))) {
        for (uint8_t c = 0; c < chans; c++) chEqRun(st_.eq, c, buf[c], n_);
    }
    // COMP
    if (chOn(s_, CH_COMP)) {
        const float attack = 1.0f - expf(-1000.0f / (chCompAttackMs(s_.compAttack) * rate_));
        const float release = 1.0f - expf(-1000.0f / (chCompReleaseMs(s_.compRelease) * rate_));
        float env = st_.compEnv;
        for (uint16_t i = 0; i < n_; i++) {
            float x = (side_ != nullptr) ? fabsf(finiteOrZero(side_[i])) : fabsf(finiteOrZero(buf[0][i]));
            if ((side_ == nullptr) && (chans == 2)) {
                const float xr = fabsf(finiteOrZero(buf[1][i]));
                if (xr > x) x = xr;
            }
            env += ((x > env) ? attack : release) * (x - env);
        }
        if (!isFiniteBits(env)) env = 0.0f;
        st_.compEnv = env;
        const float envDb = 20.0f * log10f(env + 1.0e-9f), over = envDb - chThreshDb(s_.compThresh);
        const float reductionDb = (over > 0.0f) ? over * (1.0f - 1.0f / chRatio(s_.compRatio)) : 0.0f;
        const float target = exp2f((chMakeupDb(s_.compMakeup) - reductionDb) * 0.16609640f);  // 10^(dB/20)
        const float from = st_.compGain, step = (target - from) / static_cast<float>(n_ > 0 ? n_ : 1);
        float g = from;
        for (uint16_t i = 0; i < n_; i++) {
            g += step;
            for (uint8_t c = 0; c < chans; c++) buf[c][i] *= g;
        }
        st_.compGain = target;
    }
    // IMAGE: spread (a mono layer becomes a pair), then width, then bass mono; WIDTH and SPREAD are ramped through the block
    bool stereoOut = (chans == 2);
    const bool image = chOn(s_, CH_IMAGE) && (r_ != nullptr);
    const float invN = 1.0f / static_cast<float>(n_);
    if (image) {
        if (chans == 1) {
            const float sp1 = static_cast<float>(s_.imgSpread > kChMaxIndex ? kChMaxIndex : s_.imgSpread) * 0.01f;
            const float sp0 = (st_.imgSpreadNow >= 0.0f) ? st_.imgSpreadNow : sp1, dsp = (sp1 - sp0) * invN;
            const bool all = (sp0 > 0.0f) || (sp1 > 0.0f);
            st_.imgSpreadNow = sp1;
            static const float kA[4] = {0.13f, 0.47f, 0.72f, 0.89f}, kB[4] = {-0.21f, -0.55f, -0.78f, -0.91f};
            float sp = sp0;
            for (uint16_t i = 0; i < n_; i++) {
                sp += dsp;
                const float x = finiteOrZero(l_[i]);
                float a = x, b = x;
                if (all) {
                    for (uint8_t k = 0; k < 4; k++) {  // first-order all-passes: y = c x + z, z = x - c y
                        const float ya = kA[k] * a + st_.apA[k];
                        st_.apA[k] = a - kA[k] * ya;
                        a = ya;
                        const float yb = kB[k] * b + st_.apB[k];
                        st_.apB[k] = b - kB[k] * yb;
                        b = yb;
                    }
                }
                l_[i] = x + sp * (a - x);
                r_[i] = x + sp * (b - x);
            }
            if (!isFiniteBits(st_.apA[0] + st_.apA[1] + st_.apA[2] + st_.apA[3] + st_.apB[0] + st_.apB[1] + st_.apB[2] + st_.apB[3])) {
                memset(st_.apA, 0, sizeof st_.apA);
                memset(st_.apB, 0, sizeof st_.apB);
            }
        }
        const float w1 = static_cast<float>(s_.imgWidth > kChMaxIndex ? kChMaxIndex : s_.imgWidth) * 0.02f;  // 0 .. 2
        const float w0 = (st_.imgWidthNow >= 0.0f) ? st_.imgWidthNow : w1, dw = (w1 - w0) * invN;
        st_.imgWidthNow = w1;
        if ((w0 != 1.0f) || (w1 != 1.0f)) {
            float width = w0;
            for (uint16_t i = 0; i < n_; i++) {
                width += dw;
                const float m = 0.5f * (l_[i] + r_[i]), sd = 0.5f * (l_[i] - r_[i]) * width;
                l_[i] = m + sd;
                r_[i] = m - sd;
            }
        }
        stereoOut = true;
    } else {
        st_.imgWidthNow = st_.imgSpreadNow = -1.0f;
    }
    // BASS MONO: the side signal's 24 dB high-pass, on a pair; set to OFF (or IMAGE off) it crossfades to the dry side
    if (stereoOut) {
        const bool on = image && (s_.imgBass > 0);
        glideBlock(st_.bass, on ? 2 : 0, 2, chBassHz(on ? s_.imgBass : 1), 0.70710678f, 0.0f);
        if (chGlideRuns(st_.bass)) {
            for (uint16_t i = 0; i < n_; i++) {  // the middle in l_, the side in r_ for the filter
                const float m = 0.5f * (l_[i] + r_[i]), sd = 0.5f * (l_[i] - r_[i]);
                l_[i] = m;
                r_[i] = finiteOrZero(sd);
            }
            glideRun(st_.bass, 0, r_, r_, n_);
            for (uint16_t i = 0; i < n_; i++) {
                const float m = l_[i], sd = r_[i];
                l_[i] = m + sd;
                r_[i] = m - sd;
            }
            chGlideSanitize(st_.bass);
        }
    } else {
        st_.bass.running = false;  // no pair: nothing to fade, the next pair starts at its setting
    }
    // A last guard: nothing that is not a number leaves the strip.
    const uint8_t outChans = stereoOut ? 2 : 1;
    for (uint8_t c = 0; c < outChans; c++) {
        for (uint16_t i = 0; i < n_; i++) buf[c][i] = finiteOrZero(buf[c][i]);
    }
    return stereoOut;
}

// The IMAGE block is on exactly when one of its settings is not neutral (width 50 = 100 %, bass mono off, spread 0): the stereo
// stage page edits the three values and keeps the switch in step, so a neutral image costs nothing.
inline bool chImageNeutral(const ChSettings& s_) { return (s_.imgWidth == 50) && (s_.imgBass == 0) && (s_.imgSpread == 0); }
inline void chImageSync(ChSettings& s_) {
    if (chImageNeutral(s_)) s_.on = static_cast<uint8_t>(s_.on & ~(1u << CH_IMAGE));
    else s_.on = static_cast<uint8_t>(s_.on | (1u << CH_IMAGE));
}

// --- The parameters, as the page shows them -------------------------------------------------------------------
// Each block has up to six parameters. A parameter is one byte of ChSettings; its text is 10 characters (right aligned, the
// font has no lowercase) and its sign box says the unit.
enum ChKind : uint8_t { CK_PLAIN, CK_PCT, CK_MS, CK_HZ, CK_Q, CK_DB, CK_FTYPE, CK_SLOPE, CK_EQTYPE, CK_DECAY, CK_RATIO, CK_SIDE, CK_WIDTH, CK_BASS, CK_HPHZ };
struct ChParamInfo {
    const char* name;  // 10 characters, as the headers are
    uint8_t offset;    // byte in ChSettings
    uint8_t min, max;
    uint8_t kind;
};
#define CH_OFS(f) static_cast<uint8_t>(offsetof(ChSettings, f))
inline uint8_t chParamCount(ChBlock b_) {
    static const uint8_t kCount[CH_BLOCKS] = {2, 1, 5, 4, 6, 3};
    return kCount[b_ < CH_BLOCKS ? b_ : 0];
}
inline const ChParamInfo& chParam(ChBlock b_, uint8_t i_) {
    static const ChParamInfo kEnv[2] = {{"ATTACK    ", CH_OFS(envAttack), 0, 100, CK_MS}, {"DECAY     ", CH_OFS(envDecay), 0, 100, CK_DECAY}};
    static const ChParamInfo kDrive[1] = {{"AMOUNT    ", CH_OFS(driveAmount), 0, 100, CK_PCT}};
    static const ChParamInfo kFilter[5] = {{"TYPE      ", CH_OFS(filterType), 1, 4, CK_FTYPE},      {"CUTOFF    ", CH_OFS(filterCutoff), 0, 100, CK_HZ}, {"RESONANCE ", CH_OFS(filterReson), 0, 100, CK_Q},
                                           {"SLOPE     ", CH_OFS(filterSlope), 0, 2, CK_SLOPE},      {"HIGH PASS ", CH_OFS(filterHp), 0, 100, CK_HPHZ}};
    static const ChParamInfo kEq[4] = {{"TYPE      ", CH_OFS(eqType), 0, 2, CK_EQTYPE}, {"FREQUENCY ", CH_OFS(eqFreq), 0, 100, CK_HZ}, {"GAIN      ", CH_OFS(eqGain), 0, kChEqGainSteps, CK_DB}, {"Q         ", CH_OFS(eqQ), 0, 100, CK_Q}};
    static const ChParamInfo kComp[6] = {{"THRESHOLD ", CH_OFS(compThresh), 0, 100, CK_DB},  {"RATIO     ", CH_OFS(compRatio), 0, kChRatios - 1, CK_RATIO}, {"ATTACK    ", CH_OFS(compAttack), 0, 100, CK_MS},
                                         {"RELEASE   ", CH_OFS(compRelease), 0, 100, CK_MS}, {"MAKEUP    ", CH_OFS(compMakeup), 0, 100, CK_DB},  {"SIDECHAIN ", CH_OFS(compSide), 0, kChSide, CK_SIDE}};
    static const ChParamInfo kImage[3] = {{"WIDTH     ", CH_OFS(imgWidth), 0, 100, CK_WIDTH}, {"BASS MONO ", CH_OFS(imgBass), 0, 100, CK_BASS}, {"SPREAD    ", CH_OFS(imgSpread), 0, 100, CK_PCT}};
    const ChParamInfo* t[CH_BLOCKS] = {kEnv, kDrive, kFilter, kEq, kComp, kImage};
    const uint8_t blk = (b_ < CH_BLOCKS) ? b_ : 0;
    return t[blk][i_ < chParamCount(static_cast<ChBlock>(blk)) ? i_ : 0];
}
inline const char* chBlockName(ChBlock b_) {
    static const char* const kName[CH_BLOCKS] = {"ENV", "DRIVE", "FILTER", "EQ", "COMP", "IMAGE"};
    return kName[b_ < CH_BLOCKS ? b_ : 0];
}
inline uint8_t& chField(ChSettings& s_, uint8_t offset_) { return reinterpret_cast<uint8_t*>(&s_)[offset_]; }
inline uint8_t chFieldGet(const ChSettings& s_, uint8_t offset_) { return reinterpret_cast<const uint8_t*>(&s_)[offset_]; }

// One step of a parameter, held inside its range.
inline void chParamStep(ChSettings& s_, ChBlock b_, uint8_t i_, bool up_) {
    const ChParamInfo& p = chParam(b_, i_);
    uint8_t& v = chField(s_, p.offset);
    if (v < p.min) v = p.min;
    if (up_ && (v < p.max)) v++;
    if (!up_ && (v > p.min)) v--;
}

// The text of a parameter value (10 characters, right aligned) and the unit for the sign box (3 characters).
inline void chParamText(ChBlock b_, uint8_t i_, const ChSettings& s_, char* out_, size_t size_) {
    const ChParamInfo& p = chParam(b_, i_);
    const uint8_t v = chFieldGet(s_, p.offset);
    char t[16];
    switch (p.kind) {
        case CK_FTYPE: {
            static const char* const kT[5] = {"-", "LP", "HP", "BP", "NOTCH"};
            snprintf(t, sizeof t, "%s", kT[v <= 4 ? v : 0]);
            break;
        }
        case CK_SLOPE: {
            static const char* const kT[3] = {"6", "12", "24"};
            snprintf(t, sizeof t, "%s", kT[v <= 2 ? v : 1]);
            break;
        }
        case CK_EQTYPE: {
            static const char* const kT[3] = {"BELL", "LO SHELF", "HI SHELF"};
            snprintf(t, sizeof t, "%s", kT[v <= 2 ? v : 0]);
            break;
        }
        case CK_HZ: {
            const float hz = chHz(v);
            if (hz < 1000.0f) fixedText(t, sizeof t, hz, 0);
            else fixedText(t, sizeof t, hz / 1000.0f, 1);
            break;
        }
        case CK_HPHZ: {
            if (v == 0) snprintf(t, sizeof t, "OFF");
            else if (chHz(v) < 1000.0f) fixedText(t, sizeof t, chHz(v), 0);
            else fixedText(t, sizeof t, chHz(v) / 1000.0f, 1);
            break;
        }
        case CK_Q: fixedText(t, sizeof t, chQ(v), 2); break;
        case CK_MS: {
            const float ms = (p.offset == CH_OFS(envAttack)) ? chAttackMs(v) : ((p.offset == CH_OFS(compAttack)) ? chCompAttackMs(v) : chCompReleaseMs(v));
            fixedText(t, sizeof t, ms, (ms < 10.0f) ? 1 : 0);
            break;
        }
        case CK_DECAY:
            if (v >= kChMaxIndex) snprintf(t, sizeof t, "HOLD");
            else fixedText(t, sizeof t, chDecayMs(v), 0);
            break;
        case CK_DB: {
            const float db = (p.offset == CH_OFS(eqGain)) ? chEqDb(v) : ((p.offset == CH_OFS(compThresh)) ? chThreshDb(v) : chMakeupDb(v));
            fixedText(t, sizeof t, db, 1, p.offset == CH_OFS(eqGain));
            break;
        }
        case CK_RATIO: {
            char n[16];
            fixedText(n, sizeof n, chRatio(v), 1);
            snprintf(t, sizeof t, "%.6s:1", n);
            break;
        }
        case CK_SIDE:
            if (v == 0) snprintf(t, sizeof t, "SELF");
            else snprintf(t, sizeof t, "LAYER %u", static_cast<unsigned>(v));
            break;
        case CK_WIDTH: snprintf(t, sizeof t, "%u", static_cast<unsigned>(v * 2u)); break;
        case CK_BASS:
            if (v == 0) snprintf(t, sizeof t, "OFF");
            else fixedText(t, sizeof t, chBassHz(v), 0);
            break;
        default: snprintf(t, sizeof t, "%u", static_cast<unsigned>(v)); break;
    }
    snprintf(out_, size_, "%10s", t);
}
inline void chParamSign(ChBlock b_, uint8_t i_, const ChSettings& s_, char* out_, size_t size_) {
    const ChParamInfo& p = chParam(b_, i_);
    const uint8_t v = chFieldGet(s_, p.offset);
    const char* t = "   ";
    switch (p.kind) {
        case CK_PCT: case CK_WIDTH: t = "  %"; break;
        case CK_MS: case CK_DECAY: t = " MS"; break;
        case CK_HZ: t = (chHz(v) >= 1000.0f) ? "KHZ" : " HZ"; break;
        case CK_HPHZ: t = (v > 0 && chHz(v) >= 1000.0f) ? "KHZ" : " HZ"; break;
        case CK_DB: t = " DB"; break;
        case CK_SLOPE: t = " DB"; break;
        case CK_BASS: t = " HZ"; break;
        default: break;
    }
    snprintf(out_, size_, "%s", t);
}
#undef CH_OFS

// --- The file block: "CHN", version 1, then for each of ten layers its settings --------------------------------
const uint8_t kChSettingBytes = 22;
const uint16_t kChFileSize = 3 + 1 + 10 * kChSettingBytes;  // 224

inline void chWriteBlock(const ChSettings* s_, uint8_t* out_) {
    memcpy(out_, "CHN", 3);
    out_[3] = 1;
    for (uint8_t l = 0; l < 10; l++) {
        const ChSettings& s = s_[l];
        const uint8_t v[kChSettingBytes] = {s.on, s.envAttack, s.envDecay, s.driveAmount, s.filterType, s.filterSlope, s.filterCutoff, s.filterReson, s.filterHp, s.eqType, s.eqFreq,
                                            s.eqGain, s.eqQ, s.compThresh, s.compRatio, s.compAttack, s.compRelease, s.compMakeup, s.compSide, s.imgWidth, s.imgBass, s.imgSpread};
        memcpy(out_ + 4 + l * kChSettingBytes, v, kChSettingBytes);
    }
}

// Reads the block; false (and every layer at its defaults, every block off) when it is missing or has a value out of range.
inline bool chReadBlock(ChSettings* s_, const uint8_t* in_, uint16_t size_) {
    for (uint8_t l = 0; l < 10; l++) s_[l] = chDefaults();
    if ((size_ < kChFileSize) || (memcmp(in_, "CHN", 3) != 0) || (in_[3] != 1)) return false;
    ChSettings tmp[10];
    for (uint8_t l = 0; l < 10; l++) {
        const uint8_t* v = in_ + 4 + l * kChSettingBytes;
        ChSettings s;
        s.on = v[0], s.envAttack = v[1], s.envDecay = v[2], s.driveAmount = v[3], s.filterType = v[4], s.filterSlope = v[5], s.filterCutoff = v[6], s.filterReson = v[7], s.filterHp = v[8];
        s.eqType = v[9], s.eqFreq = v[10], s.eqGain = v[11], s.eqQ = v[12], s.compThresh = v[13], s.compRatio = v[14], s.compAttack = v[15], s.compRelease = v[16], s.compMakeup = v[17], s.compSide = v[18], s.imgWidth = v[19], s.imgBass = v[20], s.imgSpread = v[21];
        if ((s.on >= (1u << CH_BLOCKS)) || (s.envAttack > kChMaxIndex) || (s.envDecay > kChMaxIndex) || (s.driveAmount > kChMaxIndex) || (s.filterType < 1) || (s.filterType > 4) || (s.filterSlope > 2) ||
            (s.filterCutoff > kChMaxIndex) || (s.filterReson > kChMaxIndex) || (s.filterHp > kChMaxIndex) || (s.eqType > 2) || (s.eqFreq > kChMaxIndex) || (s.eqGain > kChEqGainSteps) || (s.eqQ > kChMaxIndex) ||
            (s.compThresh > kChMaxIndex) || (s.compRatio >= kChRatios) || (s.compAttack > kChMaxIndex) || (s.compRelease > kChMaxIndex) || (s.compMakeup > kChMaxIndex) || (s.compSide > kChSide) || (s.imgWidth > kChMaxIndex) || (s.imgBass > kChMaxIndex) || (s.imgSpread > kChMaxIndex))
            return false;
        tmp[l] = s;
    }
    for (uint8_t l = 0; l < 10; l++) s_[l] = tmp[l];
    return true;
}

#endif
