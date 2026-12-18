// The channel strip (backlog 71, reworked in V1.26: backlog 83): a sound chain for one layer, run on the layer's own buffer
// before the layer goes to the mixer. Hardware-free so it can be tested on a PC (02 Software/tests, test_channelstrip).
// Filter 1 and 2 are not part of it.
//
// The order is fixed: ENV, DRIVE, FILTER, EQ, COMP, IMAGE. Each block has its own switch (bit in ChSettings::on); a block that is
// off costs nothing and a strip with every block off leaves the buffer untouched, bit for bit.
//   ENV     attack (a ramp up, 1 ms to 2 s) and then decay (an exponential tail from the end of the attack: the time to -60 dB);
//           decay 100 = no decay. PUNCH and SUSTAIN (V1.26) shape the sound's own transients, whatever its level: PUNCH lifts
//           or softens the start of every hit (up to 15 dB), SUSTAIN lifts or cuts what follows it (+12 / -24 dB); 50 is
//           neutral and costs nothing
//   DRIVE   a soft saturation run at four times the sample rate (V1.26; polyphase IIR halfbands, see the drive section), so
//           even a hard drive hardly aliases. Its level is held: a hit at the strip's nominal level (kChRef) keeps its peak,
//           whatever the AMOUNT (until V1.26 the drive was normalised to full scale and switching it on made a layer about 15 dB
//           louder). CHARACTER makes it asymmetric (even harmonics), TONE tilts its sound darker or brighter, MIX blends it
//           with the dry layer (parallel drive, in step to the sample). Switching it on or off crossfades in 10 ms
//   FILTER  LP, HP, BP or notch with 6, 12 or 24 dB per octave (FilterCurve.h's design, the same as Filter 1 and 2), and an
//           extra 12 dB high-pass
//   EQ      one band (bell, low shelf or high shelf) and, since V1.26, a low shelf at 100 Hz and a high shelf at 8 kHz
//   COMP    since V1.26 worked out sample by sample in the log domain (Giannoulis, Massberg and Reiss, JAES 2012): a gain
//           computer with a soft KNEE and a smooth peak detector on the gain reduction; threshold, ratio, attack, release,
//           makeup, MIX (parallel compression), the detector from the layer itself or from another layer's buffer
//           (the sidechain) and a high-pass on what the detector hears (SC FILTER). Switching it on or off fades in 10 ms
//   IMAGE   the stereo image (backlog 71): SPREAD turns a mono layer into a pair, WIDTH scales the side signal (0 = mono, 50 = as
//           it is, 100 = twice the side), BASS MONO high-passes the side signal (24 dB per octave, corner 40 to 400 Hz) so
//           everything below it is mono: the middle is never touched, so a mono signal comes out exactly as it went in and
//           the lows keep their phase and level. Since V1.26 SPREAD makes a side signal from the mono one (a chain of ten
//           all-passes, high-passed at 150 Hz) and adds it to the left and takes it from the right, so the mono sum is the
//           layer exactly (until V1.26 the two sides were two different all-pass chains, and their sum lost up to 23 dB at
//           some frequencies). The layer's pan stays where it is (Pan.h) and works on the pair this block makes.
// Settings are 0..100 style indices, so the page, the LFO and the file all speak the same small numbers.
//
// The level (V1.26): a layer's LEVEL and the MASTER volume are applied to the note before it reaches the strip, so until V1.26
// the DRIVE and the COMP heard the faders (turning a layer down drove it less and compressed it less). chProcess takes a trim:
// the firmware passes the ratio of the nominal faders (75, 75) to the note's own, the strip works on the layer as it would be
// at the nominal faders and gives the level back at the end (after the COMP). The sound of the chain does not depend on the
// faders any more; the velocity and the sample's own level still drive it.
//
// Without clicks (V1.24, backlog 78): until V1.23 a new FILTER, EQ or BASS MONO setting (the page, an LFO, the automation)
// designed new biquad coefficients that the next sample used, so a sweep went in steps and a TYPE or SLOPE change clicked.
// Now they move as FILTER 1 and 2 do since V1.23 (FilterGlide.h): TPT state-variable filters with the same response at rest
// (the bilinear transform of the same analog filters, prewarped at the same frequency), the frequency glides on a log axis
// (10 ms), the Q (15 ms) and the EQ gain (10 ms) glide, the coefficients are ramped sample by sample, and a new TYPE or SLOPE
// is crossfaded (20 ms, S-curve). Switching FILTER, its HIGH PASS, the EQ or BASS MONO on or off fades too (the filter
// crossfades with the dry signal, the EQ gain glides from or to 0 dB), and the strip keeps running until the fade is over.
// Since V1.26 DRIVE and COMP fade in and out as well, PUNCH and SUSTAIN glide to neutral when ENV is switched off, and every
// setting of DRIVE, COMP, the shelves and IMAGE is ramped through the block. A strip that starts from rest (a new sound after
// silence) takes its settings at once, as before.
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

// The page, the text and the file of the strip are never on the audio path: compiled for size (the flash is nearly full).
#ifndef CHSMALL
#define CHSMALL __attribute__((noinline, optimize("Os")))
#endif

enum ChBlock : uint8_t { CH_ENV = 0, CH_DRIVE, CH_FILTER, CH_EQ, CH_COMP, CH_IMAGE, CH_BLOCKS };
const uint8_t kChSide = 10;          // compSide: 0 = the layer itself, 1..10 = that layer's buffer
const uint8_t kChMaxIndex = 100;
const uint8_t kChEqGainSteps = 72;   // eqGain, eqLow, eqHigh 0..72 = -18 .. +18 dB in half dB
const uint8_t kChRatios = 14;
const uint8_t kChKneeMax = 24;       // compKnee 0..24 dB

struct ChSettings {
    uint8_t on;  // bit k = block k (ChBlock) is on
    uint8_t envAttack, envDecay;
    uint8_t driveAmount;
    uint8_t filterType, filterSlope, filterCutoff, filterReson, filterHp;  // type 1 LP, 2 HP, 3 BP, 4 notch; slope 0..2; hp 0 = off
    uint8_t eqType, eqFreq, eqGain, eqQ;                                   // type 0 bell, 1 low shelf, 2 high shelf
    uint8_t compThresh, compRatio, compAttack, compRelease, compMakeup, compSide;
    uint8_t imgWidth, imgBass, imgSpread;                                  // width 0..100 (50 = 100 %), bass mono 0 = off, 1..100 = 40..400 Hz, spread 0..100
    // V1.26 (the CHX file block; a song or kit without it has them neutral)
    uint8_t envPunch, envSustain;                                          // 0..100, 50 = neutral
    uint8_t driveChar, driveTone, driveMix;                                // character 0..100 (0 = symmetric), tone 0..100 (50 = flat), mix 0..100
    uint8_t eqLow, eqHigh;                                                 // the shelves, 0..72 like eqGain (36 = 0 dB)
    uint8_t compKnee, compMix, compScHp;                                   // knee 0..24 dB, mix 0..100, the detector's high-pass 0 = off, 1..100 = 20..500 Hz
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
    s.envPunch = 50;
    s.envSustain = 50;
    s.driveChar = 0;
    s.driveTone = 50;
    s.driveMix = 100;
    s.eqLow = 36;
    s.eqHigh = 36;
    s.compKnee = 6;
    s.compMix = 100;
    s.compScHp = 0;
    return s;
}

inline bool chOn(const ChSettings& s_, ChBlock b_) { return (s_.on & (1u << b_)) != 0; }

// --- The parameter scales -------------------------------------------------------------------------------------
inline uint8_t chIdx(uint8_t i_) { return (i_ > kChMaxIndex) ? kChMaxIndex : i_; }
inline float chHz(uint8_t i_) { return 20.0f * powf(10.0f, 3.0f * static_cast<float>(chIdx(i_)) / 100.0f); }  // 20 Hz .. 20 kHz
inline float chQ(uint8_t i_) { return 0.5f * powf(20.0f, static_cast<float>(chIdx(i_)) / 100.0f); }           // 0.5 .. 10
// noinline: one copy instead of one per caller saves about 1.5 KB of flash; it runs once per block, not per sample
__attribute__((noinline)) inline float chAttackMs(uint8_t i_) { return (i_ == 0) ? 0.0f : powf(2000.0f, static_cast<float>(chIdx(i_) - 1) / 99.0f); }  // 0 = none, 1 ms .. 2 s
inline float chDecayMs(uint8_t i_) { return (i_ >= kChMaxIndex) ? 0.0f : 10.0f * powf(400.0f, static_cast<float>(i_) / 99.0f); }       // 10 ms .. 4 s; 0 = none
inline float chEqDb(uint8_t i_) { return (static_cast<float>(i_ > kChEqGainSteps ? kChEqGainSteps : i_) - 36.0f) * 0.5f; }              // -18 .. +18 dB
inline float chThreshDb(uint8_t i_) { return -60.0f + 0.6f * static_cast<float>(chIdx(i_)); }                                           // -60 .. 0 dB
inline float chRatio(uint8_t i_) {
    static const float kRatio[kChRatios] = {1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 16.0f, 20.0f};
    return kRatio[i_ < kChRatios ? i_ : kChRatios - 1];
}
inline float chCompAttackMs(uint8_t i_) { return 0.1f * powf(1000.0f, static_cast<float>(chIdx(i_)) / 100.0f); }    // 0.1 .. 100 ms
inline float chCompReleaseMs(uint8_t i_) { return 10.0f * powf(200.0f, static_cast<float>(chIdx(i_)) / 100.0f); }  // 10 ms .. 2 s
inline float chBassHz(uint8_t i_) { return 40.0f * powf(10.0f, static_cast<float>(chIdx(i_)) / 100.0f); }          // 1..100 = 40 .. 400 Hz
inline float chMakeupDb(uint8_t i_) { return 0.3f * static_cast<float>(chIdx(i_)); }                                 // 0 .. 30 dB
inline float chKneeDb(uint8_t i_) { return static_cast<float>(i_ > kChKneeMax ? kChKneeMax : i_); }                  // 0 .. 24 dB
inline float chScHz(uint8_t i_) { return 20.0f * powf(25.0f, static_cast<float>(chIdx(i_) - 1) / 99.0f); }          // 1..100 = 20 .. 500 Hz (0 = off)
inline float chBipolar(uint8_t i_) { return (static_cast<float>(chIdx(i_)) - 50.0f) * 0.02f; }                     // PUNCH, SUSTAIN: -1 .. +1, 50 = 0
inline float chTiltDb(uint8_t i_) { return (static_cast<float>(chIdx(i_)) - 50.0f) * 0.12f; }                      // TONE: -6 .. +6 dB at the top
inline float chPct(uint8_t i_) { return static_cast<float>(chIdx(i_)) * 0.01f; }                                    // 0 .. 1
const float kChLowShelfHz = 100.0f, kChHighShelfHz = 8000.0f;
const float kChLog2PerDb = 0.16609640f;  // 1 / 6.0206: a level in dB to log2 units

// The strip's nominal level: the peak of a full-scale sample at LEVEL 75 and MASTER 75 (0.8 * 0.421875 * 0.421875), where
// the level trim holds every note. The DRIVE keeps a hit of this peak at its peak.
const float kChRef = 0.142f;
// The faders the strip is set up for: LEVEL 75 and MASTER 75 (each a cube law). The firmware's trim is this over the note's.
const float kChRefFader = 0.421875f * 0.421875f;
inline float chTrimFor(float fader_) {
    if (!(fader_ > 1.0e-6f)) return 1.0f;  // a silent note: nothing to trim
    float t = kChRefFader / fader_;
    if (t > 32.0f) t = 32.0f;
    if (t < 0.03125f) t = 0.03125f;
    return t;
}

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
    } else if (type_ == 3) {  // high-pass (the compressor's detector filter)
        k = 1.0f / q_;
        c_.m0 = 1.0f, c_.m1 = -k, c_.m2 = -1.0f;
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
inline void chSvfSanitize(GlideSvfState& s_) {
    if (!isFiniteBits(s_.ic1) || !isFiniteBits(s_.ic2)) s_ = GlideSvfState();  // one bad value must not poison the history for good
}
// The coefficients a fraction t_ of the way from a_ to b_ (a ramp through the block).
DSPINLINE ChEqCoef chEqLerp(const ChEqCoef& a_, const ChEqCoef& b_, float t_) {
    ChEqCoef c;
    c.a1 = a_.a1 + t_ * (b_.a1 - a_.a1);
    c.a2 = a_.a2 + t_ * (b_.a2 - a_.a2);
    c.a3 = a_.a3 + t_ * (b_.a3 - a_.a3);
    c.m0 = a_.m0 + t_ * (b_.m0 - a_.m0);
    c.m1 = a_.m1 + t_ * (b_.m1 - a_.m1);
    c.m2 = a_.m2 + t_ * (b_.m2 - a_.m2);
    return c;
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
        const ChEqCoef c = ramp ? chEqLerp(a, b, t) : b;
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
    chSvfSanitize(st);
    chSvfSanitize(os);
}

// The two shelves of the EQ (V1.26): fixed corners (100 Hz, 8 kHz, Q 0.707), the gain glides like the band's (10 ms) and
// the coefficients are ramped through the block. At 0 dB a shelf does not run; switched on while the layer plays (or the EQ
// switched on) it glides up from 0 dB, from rest it takes its gain at once.
struct ChShelf {
    float db;
    bool run;
    ChEqCoef cur;
    GlideSvfState ch[2];
};

// Once per block: true when the shelf runs in this block; start_ is the coefficients at the start of the block.
inline bool chShelfBlock(ChShelf& s_, uint8_t type_, float hz_, float dbT_, bool fresh_, float cGain_, float rate_, ChEqCoef& start_) {
    if (!s_.run) {
        if (dbT_ == 0.0f) return false;
        s_.run = true;
        s_.db = fresh_ ? dbT_ : 0.0f;
        s_.ch[0] = s_.ch[1] = GlideSvfState();
        chEqSvfDesign(s_.cur, type_, hz_, s_.db, 0.70710678f, rate_);
    }
    start_ = s_.cur;
    if (s_.db != dbT_) {
        s_.db = (fabsf(dbT_ - s_.db) > 1.0e-3f) ? (s_.db + cGain_ * (dbT_ - s_.db)) : dbT_;
        chEqSvfDesign(s_.cur, type_, hz_, s_.db, 0.70710678f, rate_);
    } else if (dbT_ == 0.0f) {
        s_.run = false;  // it reached 0 dB in the last block: y = x, nothing more runs
        return false;
    }
    return true;
}

inline void chShelfRun(ChShelf& s_, const ChEqCoef& start_, uint8_t channel_, float* x_, uint16_t n_) {
    GlideSvfState& st = s_.ch[channel_ & 1];
    const ChEqCoef b = s_.cur;
    const bool ramp = (memcmp(&start_, &b, sizeof b) != 0);
    const float invN = 1.0f / static_cast<float>(n_);
    for (uint16_t i = 0; i < n_; i++) {
        const ChEqCoef c = ramp ? chEqLerp(start_, b, static_cast<float>(i + 1) * invN) : b;
        x_[i] = chEqSvfRun(c, st, x_[i]);
    }
    chSvfSanitize(st);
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

// --- DRIVE ---------------------------------------------------------------------------------------------------------
// The drive curve: the rational tanh, exact in slope at 0 and limited to +-1 (above |3| it is the limit, which it meets with
// slope 0).
DSPINLINE float chShape(float v_) {
    if (v_ > 3.0f) return 1.0f;
    if (v_ < -3.0f) return -1.0f;
    return v_ * (27.0f + v_ * v_) / (27.0f + 9.0f * v_ * v_);
}
inline float chDriveGain(uint8_t amount_) {
    const float g = 0.25f * static_cast<float>(chIdx(amount_));
    return (g < 0.05f) ? 0.05f : g;  // 0.05 is linear to the eye; 25 is hard
}
inline float chDriveBias(uint8_t char_) { return chPct(char_); }  // CHARACTER: the curve's working point moves up to 1 (of 3)
// The output gain that keeps a hit of the nominal peak at its peak (the mean of its two sides, which differ with CHARACTER).
inline float chDriveNorm(float g_, float b_) {
    const float d = chShape(g_ * kChRef + b_) - chShape(b_ - g_ * kChRef);
    return (d > 1.0e-7f) ? 2.0f * kChRef / d : 1.0f;
}
// The drive's transfer curve at a level x_ (the strip's own units): what the plot draws, without TONE.
inline float chDriveCurve(const ChSettings& s_, float x_) {
    const float g = chDriveGain(s_.driveAmount), b = chDriveBias(s_.driveChar), mix = chPct(s_.driveMix);
    const float w = chDriveNorm(g, b) * (chShape(g * x_ + b) - chShape(b));
    return x_ + mix * (w - x_);
}

// The oversampling (V1.26): four times, in two halfband stages of polyphase IIR filters (two chains of all-passes each, the
// structure of Laurent de Soras' hiir, the coefficients from its elliptic design). Stage 1 (1x to 2x and back) passes up to
// 20 kHz flat within 0.0001 dB and stops 104 dB from 24.1 kHz; stage 2 (2x to 4x and back) stops 96 dB. On a 4.9 kHz sine at
// the nominal level the aliases are 110 dB down at any AMOUNT (V1.25's 2x FIR: 38 to 63 dB), a sine 11 dB over it at full
// AMOUNT 46 dB down (V1.25: 25 dB); the 2x FIR also cut 3.7 dB at 20 kHz. The chain delays
// the lows by 5 samples (0.11 ms; V1.25: 7) and the top octave a little more (an all-pass response, flat in level). The dry
// part of MIX goes through the same chain, so the two stay in step.
static const float kChOs1A[4] = {0.0373583761f, 0.2813053654f, 0.5844075476f, 0.8345501082f};
static const float kChOs1B[4] = {0.1393387012f, 0.4362099509f, 0.7170190884f, 0.9442921184f};
static const float kChOs2A[2] = {0.06641146f, 0.67521527f};
static const float kChOs2B[1] = {0.27431311f};

// One all-pass chain of a polyphase halfband: sections y = a (x - y1) + x1, run at the chain's own rate. s_ holds N + 1 values:
// the chain's last input, then each section's last output (a section's last output is the next one's last input).
template <uint8_t N>
DSPINLINE float chApChain(const float* a_, float* s_, float x_) {
    for (uint8_t k = 0; k < N; k++) {
        const float y = a_[k] * (x_ - s_[k + 1]) + s_[k];
        s_[k] = x_;
        x_ = y;
    }
    s_[N] = x_;
    return x_;
}

struct ChDriveChan {
    float u1a[5], u1b[5];  // up, 1x to 2x
    float u2a[3], u2b[2];  // up, 2x to 4x
    float d2a[3], d2b[2];  // down, 4x to 2x
    float d1a[5], d1b[5];  // down, 2x to 1x
    float tone;            // TONE's low-pass (at 4x)
    float dcX, dcY;        // the DC blocker (CHARACTER makes a DC offset)
    float dcAmt;           // how much of the blocker plays: 0 at CHARACTER 0 (no DC to block, the lows stay untouched), else 1
};
// The settings of a block's end (ramped from the last block's): gain in, output gain, bias and its own output, MIX, TONE's
// two gains (below and above 1 kHz), the on/off fade (S-curve)
struct ChDriveSet {
    float g, n, b, sb, mix, gl, gh;
};
inline ChDriveSet chDriveSet(const ChSettings& s_) {
    ChDriveSet p;
    p.g = chDriveGain(s_.driveAmount);
    p.b = chDriveBias(s_.driveChar);
    p.n = chDriveNorm(p.g, p.b);
    p.sb = chShape(p.b);
    p.mix = chPct(s_.driveMix);
    p.gh = exp2f(chTiltDb(s_.driveTone) * kChLog2PerDb);
    p.gl = 1.0f / p.gh;
    return p;
}

// The constants that only depend on the sample rate, worked out once (the audio interrupt is the only caller in the firmware).
const uint8_t kChSpreadSections = 10;
struct ChRateConst {
    float rate;
    float shAtk, shRel, shHold, shSlowAtk, shSlowRel, shSmooth;                        // the transient shaper's followers
    float toneC, dcR, dcStep;                                                          // DRIVE: TONE's low-pass at 4x, the DC blocker and its fade
    float spA1[kChSpreadSections], spA2[kChSpreadSections], sideG;                     // SPREAD: the all-passes, the side's high-pass
};
inline float chPoleStep(float ms_, float rate_) { return 1.0f - expf(-1000.0f / (ms_ * rate_)); }
__attribute__((noinline)) inline const ChRateConst& chRateConst(float rate_) {
    static ChRateConst c = {};
    if (c.rate != rate_) {
        c.shAtk = chPoleStep(0.15f, rate_);
        c.shRel = chPoleStep(50.0f, rate_);
        c.shHold = 0.015f * rate_;
        c.shSlowAtk = chPoleStep(15.0f, rate_);
        c.shSlowRel = chPoleStep(500.0f, rate_);
        c.shSmooth = chPoleStep(8.0f, rate_);
        c.toneC = 1.0f - expf(-6.2831853f * 1000.0f / (4.0f * rate_));
        c.dcR = 1.0f - 6.2831853f * 5.0f / rate_;
        c.dcStep = 1000.0f / (50.0f * rate_);  // the blocker comes and goes in 50 ms (what it takes away moves slowly)
        for (uint8_t k = 0; k < kChSpreadSections; k++) {  // second-order all-passes from 200 Hz to 12.8 kHz (log spaced), Q 1
            const float hz = 200.0f * powf(64.0f, static_cast<float>(k) / static_cast<float>(kChSpreadSections - 1));
            const float w = 6.2831853f * hz / rate_, alpha = sinf(w) * 0.5f, a0 = 1.0f + alpha;
            c.spA1[k] = -2.0f * cosf(w) / a0;
            c.spA2[k] = (1.0f - alpha) / a0;
        }
        const float g = tanf(3.14159265f * 150.0f / rate_);
        c.sideG = g / (1.0f + g);
        c.rate = rate_;
    }
    return c;
}

// The drive on one channel's block in place: up to 4x, the curve, TONE and MIX, down to 1x, the DC blocker, then the on/off
// fade with the dry input (f0_ to f1_ through the block). The settings go from p0_ to p1_ through the block.
inline void chDriveRun(ChDriveChan& c_, float* x_, uint16_t n_, const ChDriveSet& p0_, const ChDriveSet& p1_, float f0_, float f1_, const ChRateConst& k_) {
    const float invN = 1.0f / static_cast<float>(n_);
    const bool ramp = (memcmp(&p0_, &p1_, sizeof p0_) != 0);
    const bool fade = (f0_ < 1.0f) || (f1_ < 1.0f);
    const bool tone = (p0_.gh != 1.0f) || (p1_.gh != 1.0f);
    const float dcTo = ((p0_.b != 0.0f) || (p1_.b != 0.0f)) ? 1.0f : 0.0f;
    ChDriveSet p = p1_;
    for (uint16_t i = 0; i < n_; i++) {
        const float t = static_cast<float>(i + 1) * invN;
        if (ramp) {  // the gain and bias move in a line, the output gain follows them exactly (in a line of its own it would
                     // swell by up to 36 dB halfway through a jump of AMOUNT from 0 to 100)
            p.g = p0_.g + t * (p1_.g - p0_.g);
            p.b = p0_.b + t * (p1_.b - p0_.b);
            p.n = chDriveNorm(p.g, p.b);
            p.sb = chShape(p.b);
            p.mix = p0_.mix + t * (p1_.mix - p0_.mix);
            p.gl = p0_.gl + t * (p1_.gl - p0_.gl);
            p.gh = p0_.gh + t * (p1_.gh - p0_.gh);
        }
        const float x = finiteOrZero(x_[i]);
        // up: 1x to 2x (both chains take the input), 2x to 4x
        const float a0 = chApChain<4>(kChOs1A, c_.u1a, x), a1 = chApChain<4>(kChOs1B, c_.u1b, x);
        float q[4];
        q[0] = chApChain<2>(kChOs2A, c_.u2a, a0);
        q[1] = chApChain<1>(kChOs2B, c_.u2b, a0);
        q[2] = chApChain<2>(kChOs2A, c_.u2a, a1);
        q[3] = chApChain<1>(kChOs2B, c_.u2b, a1);
        // the curve, TONE (a tilt: a one-pole split at 1 kHz, the lows and the highs weighed apart) and MIX, at 4x
        for (uint8_t j = 0; j < 4; j++) {
            float w = p.n * (chShape(p.g * q[j] + p.b) - p.sb);
            c_.tone += k_.toneC * (w - c_.tone);
            if (tone) w = p.gl * c_.tone + p.gh * (w - c_.tone);
            q[j] += p.mix * (w - q[j]);
        }
        // down: 4x to 2x (the later sample to the first chain), 2x to 1x
        const float e0 = 0.5f * (chApChain<2>(kChOs2A, c_.d2a, q[1]) + chApChain<1>(kChOs2B, c_.d2b, q[0]));
        const float e1 = 0.5f * (chApChain<2>(kChOs2A, c_.d2a, q[3]) + chApChain<1>(kChOs2B, c_.d2b, q[2]));
        const float y = 0.5f * (chApChain<4>(kChOs1A, c_.d1a, e1) + chApChain<4>(kChOs1B, c_.d1b, e0));
        // the DC blocker (5 Hz; it runs all the time, so it can come in without a step, and plays only with CHARACTER)
        const float hp = y - c_.dcX + k_.dcR * c_.dcY;
        c_.dcX = y;
        c_.dcY = hp;
        if (c_.dcAmt != dcTo) c_.dcAmt = (c_.dcAmt < dcTo) ? fminf(dcTo, c_.dcAmt + k_.dcStep) : fmaxf(dcTo, c_.dcAmt - k_.dcStep);
        const float d = (c_.dcAmt == 0.0f) ? y : y + c_.dcAmt * (hp - y);
        if (fade) {
            const float f = f0_ + t * (f1_ - f0_), w = f * f * (3.0f - 2.0f * f);
            x_[i] = x + w * (d - x);
        } else {
            x_[i] = d;
        }
    }
    historySanitize(reinterpret_cast<float*>(&c_), static_cast<uint8_t>(sizeof(ChDriveChan) / sizeof(float)));
}

// --- The state of a strip --------------------------------------------------------------------------------------
const float kChFadeMs = 10.0f;  // DRIVE and COMP on and off, PUNCH and SUSTAIN to neutral

struct ChState {
    // ENV: the attack ramp and the decay; the transient shaper's followers (the peak and its hold, the slow rise, the slow
    // fall), its smoothed sustain term, PUNCH and SUSTAIN now (-1 .. 1, glide to the setting)
    float envAttackRamp = 1.0f, envGain = 1.0f;
    float shPeak = 0.0f, shHold = 0.0f, shRise = 0.0f, shFall = 0.0f, shSus = 0.0f, shPunch = 0.0f, shSustain = 0.0f;
    bool shRun = false;
    // DRIVE: both channels, the settings at the end of the last block, the on/off fade (-1: not running, states clean)
    ChDriveChan drive[2];
    ChDriveSet driveNow;
    float driveFade = -1.0f;
    // FILTER: the extra high-pass and the filter; EQ: one band and two shelves (both channels)
    FilterGlide fHp = FilterGlide(), fMain = FilterGlide();
    ChEqGlide eq = ChEqGlide();
    ChShelf shelf[2];
    // COMP: the smoothed gain reduction (log2 units), the detector's high-pass, makeup (log2) and MIX now, the on/off fade (-1:
    // not running)
    float compGr = 0.0f, compMakeupNow = 0.0f, compMixNow = 0.0f, compFade = -1.0f;
    GlideSvfState compHp[2];
    // IMAGE: the spread's all-passes (two states each) and its side high-pass, WIDTH and SPREAD at the end of the last block
    // (-1: the next block starts at the setting), and the bass mono high-pass of the side signal
    float spS1[kChSpreadSections], spS2[kChSpreadSections], spSide = 0.0f;
    float imgWidthNow = -1.0f, imgSpreadNow = -1.0f;
    FilterGlide bass = FilterGlide();
    // the rate and block length the glides were set up for (0: not yet)
    float designRate = 0.0f;
    uint16_t designBlock = 0;
    // the sound went past the strip dry (every block off): what is switched on next fades in, it does not start at once
    bool dry = false;
    // the strip ran since it started from rest
    bool ran = false;
    ChState() {
        memset(drive, 0, sizeof drive);
        memset(&driveNow, 0, sizeof driveNow);
        memset(shelf, 0, sizeof shelf);
        memset(compHp, 0, sizeof compHp);
        memset(spS1, 0, sizeof spS1);
        memset(spS2, 0, sizeof spS2);
    }
};

// The chain starts again from rest, built in place (a state is about 1.7 KB: no copy on the audio interrupt's stack).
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

// Something of the chain still plays although its switch may be off: a filter, the EQ, DRIVE or COMP fading out, PUNCH or
// SUSTAIN gliding to neutral.
inline bool chBusy(const ChState& st_) {
    return chGlideRuns(st_.fHp) || chGlideRuns(st_.fMain) || (st_.eq.mode == CH_EQ_RUNNING) || st_.shelf[0].run || st_.shelf[1].run || chGlideRuns(st_.bass) || (st_.driveFade > 0.0f) ||
           (st_.compFade > 0.0f) || st_.shRun;
}

inline void chSetup(ChState& st_, float rate_, uint16_t n_) {
    glideInit(st_.fHp, rate_, n_);
    glideInit(st_.fMain, rate_, n_);
    glideInit(st_.bass, rate_, n_);
    chEqInit(st_.eq, rate_, n_);
    st_.designRate = rate_;
    st_.designBlock = n_;
}

// A value moved toward its target by at most step_ (a linear glide).
inline float chGlideTo(float now_, float target_, float step_) {
    if (now_ < target_ - step_) return now_ + step_;
    if (now_ > target_ + step_) return now_ - step_;
    return target_;
}

// The transient shaper (V1.26, in ENV): a peak follower of the level (the larger of the two channels' magnitudes; 0.15 ms
// attack, then it holds the peak 15 ms, so a low note's cycles do not make it ripple, then 50 ms release), a follower of that
// peak that rises slowly (15 ms) and falls with it, and one that rises with it and falls slowly (500 ms). PUNCH weighs how far
// the peak runs ahead of the slow riser: that is the start of a hit, whatever its level. SUSTAIN weighs how far the slow faller
// stays above the peak, smoothed over 8 ms: that is the tail. Both in log2 units, so the gain only depends on the shape of the
// sound, and a steady sound is left alone. The gain per sample is 2^(punch * start + sustain * tail), the start held to
// +-15 dB, the tail to -24 / +12 dB.
const float kChShFloor = 1.0e-5f;  // -100 dB: below it the followers see silence
inline void chShaperRun(ChState& st_, float* const* buf_, uint8_t chans_, uint16_t n_, float p0_, float p1_, float s0_, float s1_, bool init_, const ChRateConst& k_) {
    const float invN = 1.0f / static_cast<float>(n_);
    float pk = st_.shPeak, hold = st_.shHold, rise = st_.shRise, fall = st_.shFall, sus = st_.shSus;
    for (uint16_t i = 0; i < n_; i++) {
        float x = fabsf(finiteOrZero(buf_[0][i]));
        if (chans_ == 2) {
            const float r = fabsf(finiteOrZero(buf_[1][i]));
            if (r > x) x = r;
        }
        if (x < kChShFloor) x = kChShFloor;
        if (init_) {  // switched on while the layer plays: the followers start where the sound is, no false hit
            pk = rise = fall = x;
            hold = k_.shHold;
            sus = 0.0f;
            init_ = false;
        }
        if (x >= pk) {
            pk += k_.shAtk * (x - pk);
            hold = k_.shHold;
        } else if (hold > 0.0f) {
            hold -= 1.0f;
        } else {
            pk += k_.shRel * (x - pk);
        }
        rise = (pk > rise) ? rise + k_.shSlowAtk * (pk - rise) : pk;
        fall = (pk < fall) ? fall + k_.shSlowRel * (pk - fall) : pk;
        const float lp = fastLog2(pk);
        sus += k_.shSmooth * ((fastLog2(fall) - lp) - sus);
        const float t = static_cast<float>(i + 1) * invN;
        const float p = p0_ + t * (p1_ - p0_), s = s0_ + t * (s1_ - s0_);
        float ga = p * (lp - fastLog2(rise)), gs = s * sus;
        if (ga > 2.5f) ga = 2.5f;
        if (ga < -2.5f) ga = -2.5f;
        if (gs > 2.0f) gs = 2.0f;
        if (gs < -4.0f) gs = -4.0f;
        const float g = fastExp2(ga + gs);
        for (uint8_t c = 0; c < chans_; c++) buf_[c][i] *= g;
    }
    if (!isFiniteBits(pk + rise + fall + sus + hold)) pk = rise = fall = kChShFloor, sus = hold = 0.0f;
    st_.shPeak = pk, st_.shHold = hold, st_.shRise = rise, st_.shFall = fall, st_.shSus = sus;
}

// Runs the strip on n_ samples in place. l_ is the layer's buffer; r_ its right channel when stereo_ is true (a stereo
// sample), else null or a scratch buffer: the IMAGE block fills it from the mono signal. side_ is the sidechain buffer of
// the COMP (null: the layer itself), already at the strip's level (the firmware trims it like the layer). trim_ is the level
// trim (the nominal faders over the note's, chTrimFor): the strip works on the layer times trim_ and divides it out after the
// COMP. Returns true when r_ holds the right channel afterwards (the layer was stereo, or the IMAGE block made it so). A strip
// with every block off returns at once and leaves the buffers as they are, once what was switched off has faded out (chBusy).
// n_ is the same every call. A strip that starts from rest (a new state) takes its settings at once; after blocks that went
// past dry (every block off) what is switched on fades in.
inline bool chProcess(const ChSettings& s_, ChState& st_, float* l_, float* r_, bool stereo_, const float* side_, uint16_t n_, float rate_, float trim_ = 1.0f) {
    if (((s_.on & ((1u << CH_BLOCKS) - 1u)) == 0) && !chBusy(st_)) {
        chPassDry(st_);
        return stereo_;
    }
    const uint8_t chans = (stereo_ && (r_ != nullptr)) ? 2 : 1;
    float* buf[2] = {l_, r_};
    if ((st_.designRate != rate_) || (st_.designBlock != n_)) chSetup(st_, rate_, n_);
    const ChRateConst& k = chRateConst(rate_);
    const bool fresh = !st_.ran && !st_.dry;  // from rest: the settings at once; else what starts fades in
    if (!fresh) {  // the sound went past dry, or the strip runs already: a filter that starts begins at TYPE 0 (it passes) and the
                   // EQ at 0 dB, then they fade in (until V1.26 only after a dry pass: a FILTER or EQ switched on while another
                   // block ran took its setting at once)
        st_.dry = false;
        FilterGlide* g[3] = {&st_.fHp, &st_.fMain, &st_.bass};
        for (uint8_t j = 0; j < 3; j++) {
            if (!g[j]->running) glideBlock(*g[j], 0, 1, 1000.0f, 0.70710678f, 0.0f);
        }
        if (st_.eq.mode == CH_EQ_FRESH) st_.eq.mode = CH_EQ_PARKED;
    }
    const float invN = 1.0f / static_cast<float>(n_);
    const float fadeStep = static_cast<float>(n_) / (kChFadeMs * 0.001f * rate_);

    // The level trim: in here, out after the COMP. It changes only where a note starts (the firmware's trim belongs to the
    // note, and a note starts at a block), so it is not ramped: the new note gets its own trim from its first sample.
    const bool trimmed = (trim_ != 1.0f);
    if (trimmed) {
        for (uint8_t c = 0; c < chans; c++) {
            for (uint16_t i = 0; i < n_; i++) buf[c][i] *= trim_;
        }
    }

    // ENV: the ramp, then the tail, multiply both channels alike
    const bool envOn = chOn(s_, CH_ENV);
    if (envOn) {
        const float atkMs = chAttackMs(s_.envAttack), decMs = chDecayMs(s_.envDecay);
        const float atkStep = (atkMs > 0.0f) ? 1000.0f / (atkMs * rate_) : 1.0f;
        const float decMul = (decMs > 0.0f) ? expf(-6.9077553f * 1000.0f / (decMs * rate_)) : 1.0f;
        // ATTACK 0 means no ramp: the first sample of a note comes through at full level (the ramp used to start at 0 and so
        // muted it, which cuts the front of a hard transient)
        float ramp = (atkMs > 0.0f) ? st_.envAttackRamp : 1.0f, gain = st_.envGain;
        if ((ramp < 1.0f) || (gain != 1.0f) || (decMul != 1.0f)) {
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
        }
        if (gain < 1.0e-9f) gain = 0.0f;
        st_.envAttackRamp = ramp;
        st_.envGain = gain;
    }
    // PUNCH and SUSTAIN: they glide to their settings (to neutral when ENV is off) and run until both are neutral again
    {
        const float pT = envOn ? chBipolar(s_.envPunch) : 0.0f, sT = envOn ? chBipolar(s_.envSustain) : 0.0f;
        if (st_.shRun || (pT != 0.0f) || (sT != 0.0f)) {
            bool init = false;
            if (!st_.shRun) {
                st_.shRun = true;
                st_.shPunch = fresh ? pT : 0.0f;
                st_.shSustain = fresh ? sT : 0.0f;
                if (fresh) st_.shPeak = st_.shRise = st_.shFall = kChShFloor, st_.shSus = st_.shHold = 0.0f;  // from rest: the first hit is a hit
                else init = true;
            }
            const float p0 = st_.shPunch, s0 = st_.shSustain;
            st_.shPunch = chGlideTo(p0, pT, fadeStep);
            st_.shSustain = chGlideTo(s0, sT, fadeStep);
            chShaperRun(st_, buf, chans, n_, p0, st_.shPunch, s0, st_.shSustain, init, k);
            if ((st_.shPunch == 0.0f) && (st_.shSustain == 0.0f) && (pT == 0.0f) && (sT == 0.0f)) st_.shRun = false;
        }
    }
    // DRIVE: the settings are ramped from the last block's to this one's; switched on or off it crossfades with the dry layer
    {
        const bool on = chOn(s_, CH_DRIVE);
        if (on || (st_.driveFade > 0.0f)) {
            const ChDriveSet p1 = on ? chDriveSet(s_) : st_.driveNow;
            if (st_.driveFade < 0.0f) {  // starts: clean states, from rest at once, else from the dry layer
                memset(st_.drive, 0, sizeof st_.drive);
                st_.drive[0].dcAmt = st_.drive[1].dcAmt = (p1.b != 0.0f) ? 1.0f : 0.0f;  // the blocker from the start
                st_.driveNow = p1;
                st_.driveFade = fresh ? 1.0f : 0.0f;
            }
            const float f0 = st_.driveFade, f1 = on ? ((f0 + fadeStep > 1.0f) ? 1.0f : f0 + fadeStep) : ((f0 - fadeStep < 0.0f) ? 0.0f : f0 - fadeStep);
            for (uint8_t c = 0; c < chans; c++) chDriveRun(st_.drive[c], buf[c], n_, st_.driveNow, p1, f0, f1, k);
            st_.driveNow = p1;
            st_.driveFade = f1;
            if (!on && (f1 <= 0.0f)) st_.driveFade = -1.0f;  // faded out: the layer goes past dry again
        }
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
    // EQ: the band, then the two shelves
    {
        const bool on = chOn(s_, CH_EQ), eqFresh = (st_.eq.mode == CH_EQ_FRESH);
        if (chEqBlock(st_.eq, on, s_.eqType, chHz(s_.eqFreq), chEqDb(s_.eqGain), chQ(s_.eqQ))) {
            for (uint8_t c = 0; c < chans; c++) chEqRun(st_.eq, c, buf[c], n_);
        }
        const uint8_t gains[2] = {s_.eqLow, s_.eqHigh};
        const float hz[2] = {kChLowShelfHz, kChHighShelfHz};
        for (uint8_t j = 0; j < 2; j++) {
            ChEqCoef start;
            if (chShelfBlock(st_.shelf[j], static_cast<uint8_t>(1 + j), hz[j], on ? chEqDb(gains[j]) : 0.0f, eqFresh, st_.eq.cGain, rate_, start)) {
                for (uint8_t c = 0; c < chans; c++) chShelfRun(st_.shelf[j], start, c, buf[c], n_);
            }
        }
    }
    // COMP: per sample in log2 units; makeup and MIX ramped through the block; switched on or off it fades (MIX goes to 0)
    {
        const bool on = chOn(s_, CH_COMP);
        if (on || (st_.compFade > 0.0f)) {
            const float thr = chThreshDb(s_.compThresh) * kChLog2PerDb, knee = chKneeDb(s_.compKnee) * kChLog2PerDb;
            const float slope = 1.0f / chRatio(s_.compRatio) - 1.0f, kneeK = (knee > 0.0f) ? slope / (2.0f * knee) : 0.0f;
            const float atk = chPoleStep(chCompAttackMs(s_.compAttack), rate_), rel = chPoleStep(chCompReleaseMs(s_.compRelease), rate_);
            const float mk1 = chMakeupDb(s_.compMakeup) * kChLog2PerDb, mx1 = chPct(s_.compMix);
            if (st_.compFade < 0.0f) {  // starts: no reduction yet, from rest at once, else from the dry layer
                st_.compGr = 0.0f;
                st_.compHp[0] = st_.compHp[1] = GlideSvfState();
                st_.compMakeupNow = mk1;
                st_.compMixNow = mx1;
                st_.compFade = fresh ? 1.0f : 0.0f;
            }
            const float f0 = st_.compFade, f1 = on ? ((f0 + fadeStep > 1.0f) ? 1.0f : f0 + fadeStep) : ((f0 - fadeStep < 0.0f) ? 0.0f : f0 - fadeStep);
            // the mix that is heard: MIX times the fade (S-curve)
            const float m0 = st_.compMixNow * f0 * f0 * (3.0f - 2.0f * f0), m1 = mx1 * f1 * f1 * (3.0f - 2.0f * f1);
            const float mk0 = st_.compMakeupNow;
            const bool scHp = (s_.compScHp > 0);
            ChEqCoef hpc;
            if (scHp) chEqSvfDesign(hpc, 3, chScHz(s_.compScHp), 0.0f, 0.70710678f, rate_);
            const bool ext = (side_ != nullptr);
            float gr = st_.compGr;
            for (uint16_t i = 0; i < n_; i++) {
                float a = finiteOrZero(ext ? side_[i] : buf[0][i]), b = (!ext && (chans == 2)) ? finiteOrZero(buf[1][i]) : 0.0f;
                if (scHp) {
                    a = chEqSvfRun(hpc, st_.compHp[0], a);
                    if (!ext && (chans == 2)) b = chEqSvfRun(hpc, st_.compHp[1], b);
                }
                a = fabsf(a);
                b = fabsf(b);
                const float x = (a > b) ? a : b;
                const float over = fastLog2((x > 1.0e-6f) ? x : 1.0e-6f) - thr;  // the level over the threshold (log2)
                float red = 0.0f;                                                  // the reduction the curve wants (log2, >= 0)
                if (over >= 0.5f * knee) {
                    red = -slope * over;
                } else if (over > -0.5f * knee) {
                    const float u = over + 0.5f * knee;
                    red = -kneeK * u * u;
                }
                gr += ((red > gr) ? atk : rel) * (red - gr);  // smooth branching: the attack while it grows, the release while it shrinks
                const float t = static_cast<float>(i + 1) * invN;
                const float m = m0 + t * (m1 - m0), mk = mk0 + t * (mk1 - mk0);
                const float g = 1.0f + m * (fastExp2(mk - gr) - 1.0f);
                for (uint8_t c = 0; c < chans; c++) buf[c][i] *= g;
            }
            if (!isFiniteBits(gr)) gr = 0.0f;
            chSvfSanitize(st_.compHp[0]);
            chSvfSanitize(st_.compHp[1]);
            st_.compGr = gr;
            st_.compMakeupNow = mk1;
            st_.compMixNow = mx1;
            st_.compFade = f1;
            if (!on && (f1 <= 0.0f)) st_.compFade = -1.0f;
        }
    }
    // the level trim out
    if (trimmed) {
        const float u = 1.0f / trim_;
        for (uint8_t c = 0; c < chans; c++) {
            for (uint16_t i = 0; i < n_; i++) buf[c][i] *= u;
        }
    }
    // IMAGE: spread (a mono layer becomes a pair), then width, then bass mono; WIDTH and SPREAD are ramped through the block
    bool stereoOut = (chans == 2);
    const bool image = chOn(s_, CH_IMAGE) && (r_ != nullptr);
    if (image) {
        if (chans == 1) {
            // SPREAD: the side is the layer through ten all-passes (a phase that turns many times across the spectrum) and a
            // 150 Hz high-pass, times 0.8 at 100: left = mid + side, right = mid - side, so the mono sum is the layer itself and
            // the two together carry the same power at every frequency
            const float sp1 = 0.8f * chPct(s_.imgSpread);
            const float sp0 = (st_.imgSpreadNow >= 0.0f) ? st_.imgSpreadNow : sp1, dsp = (sp1 - sp0) * invN;
            const bool all = (sp0 > 0.0f) || (sp1 > 0.0f);
            st_.imgSpreadNow = sp1;
            float sp = sp0;
            for (uint16_t i = 0; i < n_; i++) {
                sp += dsp;
                const float x = finiteOrZero(l_[i]);
                float side = 0.0f;
                if (all) {
                    float a = x;
                    for (uint8_t j = 0; j < kChSpreadSections; j++) {  // transposed direct form II: y = a2 x + s1, s1 = a1 (x - y) + s2, s2 = x - a2 y
                        const float y = k.spA2[j] * a + st_.spS1[j];
                        st_.spS1[j] = k.spA1[j] * (a - y) + st_.spS2[j];
                        st_.spS2[j] = a - k.spA2[j] * y;
                        a = y;
                    }
                    const float v = (a - st_.spSide) * k.sideG, lp = v + st_.spSide;  // TPT one-pole: the side's high-pass
                    st_.spSide = lp + v;
                    side = sp * (a - lp);
                }
                l_[i] = x + side;
                r_[i] = x - side;
            }
            if (!all || historySanitize(st_.spS1, kChSpreadSections) || historySanitize(st_.spS2, kChSpreadSections) || !isFiniteBits(st_.spSide)) {
                memset(st_.spS1, 0, sizeof st_.spS1);  // SPREAD at 0: the chain starts clean when it is turned up
                memset(st_.spS2, 0, sizeof st_.spS2);
                st_.spSide = 0.0f;
            }
        }
        const float w1 = chPct(s_.imgWidth) * 2.0f;  // 0 .. 2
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
    st_.ran = true;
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
// Each block has its parameters (COMP nine, the others up to six). A parameter is one byte of ChSettings; its text is 10
// characters (right aligned, the font has no lowercase) and its sign box says the unit. The page shows six at a time: the
// BLOCK field steps through the pages (chPage), COMP has two.
enum ChKind : uint8_t { CK_PLAIN, CK_PCT, CK_MS, CK_HZ, CK_Q, CK_DB, CK_FTYPE, CK_SLOPE, CK_EQTYPE, CK_DECAY, CK_RATIO, CK_SIDE, CK_WIDTH, CK_BASS, CK_HPHZ, CK_BIPOLAR, CK_TILT, CK_KNEE, CK_SCHZ };
struct ChParamInfo {
    const char* name;  // 10 characters, as the headers are
    uint8_t offset;    // byte in ChSettings
    uint8_t min, max;
    uint8_t kind;
};
#define CH_OFS(f) static_cast<uint8_t>(offsetof(ChSettings, f))
inline uint8_t chParamCount(ChBlock b_) {
    static const uint8_t kCount[CH_BLOCKS] = {4, 4, 5, 6, 9, 3};
    return kCount[b_ < CH_BLOCKS ? b_ : 0];
}
inline const ChParamInfo& chParam(ChBlock b_, uint8_t i_) {
    static const ChParamInfo kEnv[4] = {{"ATTACK    ", CH_OFS(envAttack), 0, 100, CK_MS}, {"DECAY     ", CH_OFS(envDecay), 0, 100, CK_DECAY}, {"PUNCH     ", CH_OFS(envPunch), 0, 100, CK_BIPOLAR},
                                        {"SUSTAIN   ", CH_OFS(envSustain), 0, 100, CK_BIPOLAR}};
    static const ChParamInfo kDrive[4] = {{"AMOUNT    ", CH_OFS(driveAmount), 0, 100, CK_PCT}, {"CHARACTER ", CH_OFS(driveChar), 0, 100, CK_PCT}, {"TONE      ", CH_OFS(driveTone), 0, 100, CK_TILT},
                                          {"MIX       ", CH_OFS(driveMix), 0, 100, CK_PCT}};
    static const ChParamInfo kFilter[5] = {{"TYPE      ", CH_OFS(filterType), 1, 4, CK_FTYPE},      {"CUTOFF    ", CH_OFS(filterCutoff), 0, 100, CK_HZ}, {"RESONANCE ", CH_OFS(filterReson), 0, 100, CK_Q},
                                           {"SLOPE     ", CH_OFS(filterSlope), 0, 2, CK_SLOPE},      {"HIGH PASS ", CH_OFS(filterHp), 0, 100, CK_HPHZ}};
    static const ChParamInfo kEq[6] = {{"TYPE      ", CH_OFS(eqType), 0, 2, CK_EQTYPE},           {"FREQUENCY ", CH_OFS(eqFreq), 0, 100, CK_HZ}, {"GAIN      ", CH_OFS(eqGain), 0, kChEqGainSteps, CK_DB},
                                       {"Q         ", CH_OFS(eqQ), 0, 100, CK_Q},                 {"LOW SHELF ", CH_OFS(eqLow), 0, kChEqGainSteps, CK_DB}, {"HIGH SHELF", CH_OFS(eqHigh), 0, kChEqGainSteps, CK_DB}};
    static const ChParamInfo kComp[9] = {{"THRESHOLD ", CH_OFS(compThresh), 0, 100, CK_DB},  {"RATIO     ", CH_OFS(compRatio), 0, kChRatios - 1, CK_RATIO}, {"ATTACK    ", CH_OFS(compAttack), 0, 100, CK_MS},
                                         {"RELEASE   ", CH_OFS(compRelease), 0, 100, CK_MS}, {"MAKEUP    ", CH_OFS(compMakeup), 0, 100, CK_DB},  {"MIX       ", CH_OFS(compMix), 0, 100, CK_PCT},
                                         {"KNEE      ", CH_OFS(compKnee), 0, kChKneeMax, CK_KNEE}, {"SIDECHAIN ", CH_OFS(compSide), 0, kChSide, CK_SIDE}, {"SC FILTER ", CH_OFS(compScHp), 0, 100, CK_SCHZ}};
    static const ChParamInfo kImage[3] = {{"WIDTH     ", CH_OFS(imgWidth), 0, 100, CK_WIDTH}, {"BASS MONO ", CH_OFS(imgBass), 0, 100, CK_BASS}, {"SPREAD    ", CH_OFS(imgSpread), 0, 100, CK_PCT}};
    const ChParamInfo* t[CH_BLOCKS] = {kEnv, kDrive, kFilter, kEq, kComp, kImage};
    const uint8_t blk = (b_ < CH_BLOCKS) ? b_ : 0;
    return t[blk][i_ < chParamCount(static_cast<ChBlock>(blk)) ? i_ : 0];
}
inline const char* chBlockName(ChBlock b_) {
    static const char* const kName[CH_BLOCKS] = {"ENV", "DRIVE", "FILTER", "EQ", "COMP", "IMAGE"};
    return kName[b_ < CH_BLOCKS ? b_ : 0];
}

// The pages of the chain page: a block and up to six of its parameters (the six fields after BLOCK and ACTIVE).
const uint8_t kChPages = 7;
struct ChPage {
    uint8_t block, first, count;
};
inline const ChPage& chPage(uint8_t p_) {
    static const ChPage kPage[kChPages] = {{CH_ENV, 0, 4}, {CH_DRIVE, 0, 4}, {CH_FILTER, 0, 5}, {CH_EQ, 0, 6}, {CH_COMP, 0, 6}, {CH_COMP, 6, 3}, {CH_IMAGE, 0, 3}};
    return kPage[p_ < kChPages ? p_ : 0];
}
inline ChBlock chPageBlock(uint8_t p_) { return static_cast<ChBlock>(chPage(p_).block); }
inline const char* chPageName(uint8_t p_) {
    static const char* const kName[kChPages] = {"ENV", "DRIVE", "FILTER", "EQ", "COMP", "COMP 2", "IMAGE"};
    return kName[p_ < kChPages ? p_ : 0];
}

inline uint8_t& chField(ChSettings& s_, uint8_t offset_) { return reinterpret_cast<uint8_t*>(&s_)[offset_]; }
inline uint8_t chFieldGet(const ChSettings& s_, uint8_t offset_) { return reinterpret_cast<const uint8_t*>(&s_)[offset_]; }

// One step of a parameter, held inside its range.
CHSMALL inline void chParamStep(ChSettings& s_, ChBlock b_, uint8_t i_, bool up_) {
    const ChParamInfo& p = chParam(b_, i_);
    uint8_t& v = chField(s_, p.offset);
    if (v < p.min) v = p.min;
    if (up_ && (v < p.max)) v++;
    if (!up_ && (v > p.min)) v--;
}

// A frequency as the page writes it: below 1 kHz in Hz, from 1 kHz in kHz with one decimal.
CHSMALL inline void chHzText(char* t_, size_t size_, float hz_) {
    if (hz_ < 1000.0f) fixedText(t_, size_, hz_, 0);
    else fixedText(t_, size_, hz_ / 1000.0f, 1);
}

// The text of a parameter value (10 characters, right aligned) and the unit for the sign box (3 characters).
CHSMALL inline void chParamText(ChBlock b_, uint8_t i_, const ChSettings& s_, char* out_, size_t size_) {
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
        case CK_HZ: chHzText(t, sizeof t, chHz(v)); break;
        case CK_HPHZ:
        case CK_SCHZ:
            if (v == 0) snprintf(t, sizeof t, "OFF");
            else chHzText(t, sizeof t, (p.kind == CK_SCHZ) ? chScHz(v) : chHz(v));
            break;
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
            const bool eq = (p.offset == CH_OFS(eqGain)) || (p.offset == CH_OFS(eqLow)) || (p.offset == CH_OFS(eqHigh));
            const float db = eq ? chEqDb(v) : ((p.offset == CH_OFS(compThresh)) ? chThreshDb(v) : chMakeupDb(v));
            fixedText(t, sizeof t, db, 1, eq);
            break;
        }
        case CK_TILT: fixedText(t, sizeof t, chTiltDb(v), 1, v != 50); break;
        case CK_KNEE: fixedText(t, sizeof t, chKneeDb(v), 0); break;
        case CK_BIPOLAR: fixedText(t, sizeof t, chBipolar(v) * 100.0f, 0, v != 50); break;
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
CHSMALL inline void chParamSign(ChBlock b_, uint8_t i_, const ChSettings& s_, char* out_, size_t size_) {
    const ChParamInfo& p = chParam(b_, i_);
    const uint8_t v = chFieldGet(s_, p.offset);
    const char* t = "   ";
    switch (p.kind) {
        case CK_PCT: case CK_WIDTH: case CK_BIPOLAR: t = "  %"; break;
        case CK_MS: case CK_DECAY: t = " MS"; break;
        case CK_HZ: t = (chHz(v) >= 1000.0f) ? "KHZ" : " HZ"; break;
        case CK_HPHZ: t = (v > 0 && chHz(v) >= 1000.0f) ? "KHZ" : " HZ"; break;
        case CK_DB: case CK_TILT: case CK_KNEE: case CK_SLOPE: t = " DB"; break;
        case CK_BASS: case CK_SCHZ: t = " HZ"; break;
        default: break;
    }
    snprintf(out_, size_, "%s", t);
}

// --- The file blocks ------------------------------------------------------------------------------------------
// "CHN", version 1, then for each of ten layers its first 22 settings (V1.21 .. V1.25); "CHX", version 1, then for each of ten
// layers the ten settings of V1.26 (written after the last block older firmware reads, so it stops before it).
const uint8_t kChSettingBytes = 22;
const uint16_t kChFileSize = 3 + 1 + 10 * kChSettingBytes;  // 224
const uint8_t kChExtBytes = 10;
const uint16_t kChExtFileSize = 3 + 1 + 10 * kChExtBytes;  // 104

CHSMALL inline void chWriteBlock(const ChSettings* s_, uint8_t* out_) {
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
// The settings of V1.26 are at their defaults (neutral) either way: the CHX block sets them.
CHSMALL inline bool chReadBlock(ChSettings* s_, const uint8_t* in_, uint16_t size_) {
    for (uint8_t l = 0; l < 10; l++) s_[l] = chDefaults();
    if ((size_ < kChFileSize) || (memcmp(in_, "CHN", 3) != 0) || (in_[3] != 1)) return false;
    ChSettings tmp[10];
    for (uint8_t l = 0; l < 10; l++) {
        const uint8_t* v = in_ + 4 + l * kChSettingBytes;
        ChSettings s = chDefaults();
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

// The CHX block (V1.26): the settings V1.26 added, in this order, each with its top value.
inline const uint8_t* chExtOfs() {
    static const uint8_t k[kChExtBytes] = {CH_OFS(envPunch), CH_OFS(envSustain), CH_OFS(driveChar), CH_OFS(driveTone), CH_OFS(driveMix), CH_OFS(eqLow), CH_OFS(eqHigh), CH_OFS(compKnee), CH_OFS(compMix), CH_OFS(compScHp)};
    return k;
}
inline const uint8_t* chExtMax() {
    static const uint8_t k[kChExtBytes] = {kChMaxIndex, kChMaxIndex, kChMaxIndex, kChMaxIndex, kChMaxIndex, kChEqGainSteps, kChEqGainSteps, kChKneeMax, kChMaxIndex, kChMaxIndex};
    return k;
}
#undef CH_OFS

CHSMALL inline void chWriteExtBlock(const ChSettings* s_, uint8_t* out_) {
    memcpy(out_, "CHX", 3);
    out_[3] = 1;
    for (uint8_t l = 0; l < 10; l++) {
        for (uint8_t k = 0; k < kChExtBytes; k++) out_[4 + l * kChExtBytes + k] = chFieldGet(s_[l], chExtOfs()[k]);
    }
}

// Sets the V1.26 settings of the ten layers from the block; false (and nothing changed) when it is missing or has a value out of
// range.
CHSMALL inline bool chReadExtBlock(ChSettings* s_, const uint8_t* in_, uint16_t size_) {
    if ((size_ < kChExtFileSize) || (memcmp(in_, "CHX", 3) != 0) || (in_[3] != 1)) return false;
    for (uint8_t i = 0; i < 10 * kChExtBytes; i++) {
        if (in_[4 + i] > chExtMax()[i % kChExtBytes]) return false;
    }
    for (uint8_t l = 0; l < 10; l++) {
        for (uint8_t k = 0; k < kChExtBytes; k++) chField(s_[l], chExtOfs()[k]) = in_[4 + l * kChExtBytes + k];
    }
    return true;
}

#endif
