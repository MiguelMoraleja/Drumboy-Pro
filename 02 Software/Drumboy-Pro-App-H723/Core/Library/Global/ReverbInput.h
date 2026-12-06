#ifndef __REVERB_INPUT_H
#define __REVERB_INPUT_H

// The reverb's input and delay taps without holes or clicks (V1.23, backlog 78, sprint 1), for ROOM, SPRING and SPACE.
//
// Until V1.22 a change of PREDELAY (and of the ROOM's SURROUND) faded the reverb out over half a second, moved the read
// position and faded it back in over another half second: a hole of about a second in the tail for one click of the
// knob. The ROOM's comb coefficients (SIZE, DECAY, DAMPING) changed at once.
// Now:
//   - LOW CUT (new, REVERB page 2): a 12 dB high-pass (Q 0.707) on what goes into the reverb, so the tail does not boom;
//     OFF or 20 Hz to 1 kHz. The cutoff glides on a log axis (20 ms) and its coefficients are ramped through the block;
//     OFF <-> on fades the high-passed signal in or out (10 ms, S-curve). The dry signal is not touched.
//   - PREDELAY and SURROUND: a new delay crossfades from the old read position to the new one (20 ms, S-curve); the tail goes
//     on. A change that comes during a crossfade is taken when it ends.
//   - the ROOM's comb feedback (SIZE, DECAY) and damping (DAMPING) glide (30 ms), ramped sample by sample.
// The numbers are those of the manufacturer's V1.10 (ControllerAudio.cpp, reverbRun).
//
// Hardware-free (02 Software/tests/test_reverbinput.cpp).

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "FilterGlide.h"

const uint8_t kReverbLowCutMax = 99;              // the setting: 0 OFF, 1 to 99 the cutoff table's 20 Hz to 1 kHz
const float kReverbLowCutQ = 0.70710678f;
const float kReverbLowCutGlideMs = 20.0f;
const float kReverbLowCutFadeMs = 10.0f;
const float kReverbTapFadeMs = 20.0f;
const float kReverbRoomGlideMs = 30.0f;

// ---- LOW CUT ---------------------------------------------------------------------------------------------------------------
struct ReverbLowCut {
    float cGlide, fadeStep, rate;  // constants (reverbLowCutInit)
    float logHz;                   // the cutoff, log2 Hz
    float mix;                     // the high-passed signal's share at the end of the last block: 0 (OFF) to 1
    GlideSvf c;                    // the coefficients at the end of the last block
    GlideSvfState s;
};

inline void reverbLowCutDesign(GlideSvf& c_, float logHz_, float rate_) {
    float hz = exp2f(logHz_);
    if (hz > 0.45f * rate_) hz = 0.45f * rate_;
    glideSvfDesign(c_, tanf(3.14159265f * hz / rate_), kReverbLowCutQ);
}

inline void reverbLowCutInit(ReverbLowCut& l_, float rate_, uint16_t block_) {
    l_ = ReverbLowCut();
    l_.rate = rate_;
    l_.cGlide = glideBlockCoef(kReverbLowCutGlideMs, rate_, block_);
    l_.fadeStep = static_cast<float>(block_) / (kReverbLowCutFadeMs * 0.001f * rate_);
    l_.logHz = log2f(20.0f);
    reverbLowCutDesign(l_.c, l_.logHz, rate_);
}

// One block in place (n_ the same every call): hz_ the cutoff, 0 for OFF. OFF and faded out: the samples pass untouched.
inline void reverbLowCutRun(ReverbLowCut& l_, float hz_, float* x_, uint16_t n_) {
    const bool on = (hz_ > 0.0f);
    const float mix0 = l_.mix;
    if (on && !(mix0 > 0.0f)) {  // from OFF: the cutoff starts where it is set, the states from rest
        l_.logHz = log2f(hz_);
        reverbLowCutDesign(l_.c, l_.logHz, l_.rate);
        l_.s = GlideSvfState();
    }
    const float mix1 = on ? fminf(mix0 + l_.fadeStep, 1.0f) : fmaxf(mix0 - l_.fadeStep, 0.0f);
    l_.mix = mix1;
    if (!(mix0 > 0.0f) && !(mix1 > 0.0f)) return;
    const GlideSvf c0 = l_.c;
    if (on) {
        const float target = log2f(hz_);
        if (l_.logHz != target) {
            const float d = target - l_.logHz;
            l_.logHz = (fabsf(d) < 1.0e-4f) ? target : (l_.logHz + l_.cGlide * d);
            reverbLowCutDesign(l_.c, l_.logHz, l_.rate);
        }
    }
    const float invN = 1.0f / static_cast<float>(n_);
    const float da1 = (l_.c.a1 - c0.a1) * invN, da2 = (l_.c.a2 - c0.a2) * invN, da3 = (l_.c.a3 - c0.a3) * invN;
    const float dMix = (mix1 - mix0) * invN;
    GlideSvf c = c0;
    float m = mix0;
    for (uint16_t i = 0; i < n_; i++) {
        c.a1 += da1;
        c.a2 += da2;
        c.a3 += da3;
        m += dMix;
        const float g = m * m * (3.0f - 2.0f * m);  // the fade on an S-curve: no corner where it starts or ends
        const float x = x_[i];
        x_[i] = x + g * (glideSvfRun(c, l_.s, x, 2) - x);
    }
    l_.s.ic1 = finiteOrZero(l_.s.ic1);
    l_.s.ic2 = finiteOrZero(l_.s.ic2);
}

// ---- PREDELAY and SURROUND: a delay line whose read position crossfades --------------------------------------------------
struct ReverbTap {
    uint16_t lag;   // the delay played, in samples
    uint16_t next;  // the delay faded to
    float x;        // next's share while a crossfade runs (0 to 1); 1 when none runs
    float step;     // per sample
};

inline void reverbTapInit(ReverbTap& t_, uint16_t lag_, float rate_) {
    t_.lag = t_.next = lag_;
    t_.x = 1.0f;
    t_.step = 1.0f / (kReverbTapFadeMs * 0.001f * rate_);
}

// Once per block: a new delay (below size_) starts a crossfade when none runs.
inline void reverbTapBlock(ReverbTap& t_, uint16_t target_, uint16_t size_) {
    if (target_ >= size_) target_ = static_cast<uint16_t>(size_ - 1);
    if ((t_.x >= 1.0f) && (target_ != t_.lag)) {
        t_.next = target_;
        t_.x = 0.0f;
    }
}

// The line starts again from silence: the delay jumps to the one set (nothing to fade).
inline void reverbTapSnap(ReverbTap& t_, uint16_t target_, uint16_t size_) {
    if (target_ >= size_) target_ = static_cast<uint16_t>(size_ - 1);
    t_.lag = t_.next = target_;
    t_.x = 1.0f;
}

// One sample: x_ goes in at w_, the delayed sample comes out (delay 0: x_ itself), w_ moves on.
DSPINLINE float reverbTapRun(ReverbTap& t_, float* buf_, uint16_t size_, uint16_t& w_, float x_) {
    buf_[w_] = x_;
    int32_t r = static_cast<int32_t>(w_) - t_.lag;
    if (r < 0) r += size_;
    float y = buf_[r];
    if (t_.x < 1.0f) {
        int32_t r2 = static_cast<int32_t>(w_) - t_.next;
        if (r2 < 0) r2 += size_;
        t_.x += t_.step;
        if (t_.x >= 1.0f) {
            t_.x = 1.0f;
            t_.lag = t_.next;
        }
        y += t_.x * t_.x * (3.0f - 2.0f * t_.x) * (buf_[r2] - y);  // on an S-curve: no corner where it starts or ends
    }
    if (++w_ >= size_) w_ = 0;
    return y;
}

// ---- the ROOM's coefficients -----------------------------------------------------------------------------------------------
// One block's step of a glide (coef_ = glideBlockCoef(kReverbRoomGlideMs, ...)); close enough is there.
inline float reverbGlide(float cur_, float target_, float coef_) {
    const float d = target_ - cur_;
    return (fabsf(d) < 1.0e-6f) ? target_ : (cur_ + coef_ * d);
}

// ---- the file block --------------------------------------------------------------------------------------------------------
// "RVX", a version byte (1), LOW CUT: 5 bytes, after the RVB block in songs and kits (ReverbTypes.h). Without it (a file of
// V1.22 or older) LOW CUT is OFF; older firmware stops reading before it.
const uint16_t kReverbInputFileSize = 5;

inline void reverbInputWriteBlock(uint8_t lowCut_, uint8_t* out_) {
    out_[0] = 'R';
    out_[1] = 'V';
    out_[2] = 'X';
    out_[3] = 1;
    out_[4] = (lowCut_ <= kReverbLowCutMax) ? lowCut_ : 0;
}

// True when the block is whole, recognised and in range; lowCut_ then holds it.
inline bool reverbInputReadBlock(uint8_t& lowCut_, const uint8_t* in_, uint16_t size_) {
    if ((size_ < kReverbInputFileSize) || (in_[0] != 'R') || (in_[1] != 'V') || (in_[2] != 'X') || (in_[3] != 1) || (in_[4] > kReverbLowCutMax)) return false;
    lowCut_ = in_[4];
    return true;
}

#endif
