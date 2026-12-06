#ifndef __GLIDE_PASS_H
#define __GLIDE_PASS_H

// A 12 dB low-pass or high-pass that moves without clicks (V1.23): the reverb's LOW CUT (ReverbInput.h) and OUT TONE, the
// master low-pass (OutputTone.h).
//
// A TPT state-variable section (FilterGlide.h): the bilinear transform, prewarped at the cutoff, of the analog 12 dB filter, so
// at rest it has exactly the response of the RBJ biquad with the same cutoff and Q. A new cutoff glides on a log axis and the
// coefficients are ramped through the block; OFF <-> on fades the filtered signal in or out (S-curve), and a filter that is
// OFF and faded out passes the samples untouched. One or two channels share the coefficients.
//
// Hardware-free (02 Software/tests/test_reverbinput.cpp, test_outputtone.cpp).

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "FilterGlide.h"

struct GlidePass {
    float cGlide, fadeStep, rate, q;  // constants (glidePassInit)
    uint8_t out;                      // 1 low-pass, 2 high-pass (glideSvfRun)
    float logHz;                      // the cutoff, log2 Hz
    float mix;                        // the filtered signal's share at the end of the last block: 0 (OFF) to 1
    GlideSvf c;                       // the coefficients at the end of the last block
    GlideSvfState s[2];               // one per channel
};

inline void glidePassDesign(GlideSvf& c_, float logHz_, float rate_, float q_) {
    float hz = exp2f(logHz_);
    if (hz > 0.45f * rate_) hz = 0.45f * rate_;
    glideSvfDesign(c_, tanf(3.14159265f * hz / rate_), q_);
}

// out_ 1 low-pass or 2 high-pass; glideMs_ the cutoff's time constant, fadeMs_ the OFF <-> on fade; it starts OFF at startHz_.
inline void glidePassInit(GlidePass& p_, float rate_, uint16_t block_, uint8_t out_, float q_, float glideMs_, float fadeMs_, float startHz_) {
    p_ = GlidePass();
    p_.rate = rate_;
    p_.q = q_;
    p_.out = out_;
    p_.cGlide = glideBlockCoef(glideMs_, rate_, block_);
    p_.fadeStep = static_cast<float>(block_) / (fadeMs_ * 0.001f * rate_);
    p_.logHz = log2f(startHz_);
    glidePassDesign(p_.c, p_.logHz, rate_, q_);
}

// One block in place (n_ the same every call): hz_ the cutoff, 0 for OFF; a_ the first channel, b_ the second or nullptr.
inline void glidePassRun(GlidePass& p_, float hz_, float* a_, float* b_, uint16_t n_) {
    const bool on = (hz_ > 0.0f);
    const float mix0 = p_.mix;
    if (on && !(mix0 > 0.0f)) {  // from OFF: the cutoff starts where it is set, the states from rest
        p_.logHz = log2f(hz_);
        glidePassDesign(p_.c, p_.logHz, p_.rate, p_.q);
        p_.s[0] = p_.s[1] = GlideSvfState();
    }
    const float mix1 = on ? fminf(mix0 + p_.fadeStep, 1.0f) : fmaxf(mix0 - p_.fadeStep, 0.0f);
    p_.mix = mix1;
    if (!(mix0 > 0.0f) && !(mix1 > 0.0f)) return;
    const GlideSvf c0 = p_.c;
    if (on) {
        const float target = log2f(hz_);
        if (p_.logHz != target) {
            const float d = target - p_.logHz;
            p_.logHz = (fabsf(d) < 1.0e-4f) ? target : (p_.logHz + p_.cGlide * d);
            glidePassDesign(p_.c, p_.logHz, p_.rate, p_.q);
        }
    }
    const float invN = 1.0f / static_cast<float>(n_);
    const float da1 = (p_.c.a1 - c0.a1) * invN, da2 = (p_.c.a2 - c0.a2) * invN, da3 = (p_.c.a3 - c0.a3) * invN;
    const float dMix = (mix1 - mix0) * invN;
    const uint8_t out = p_.out;
    for (uint8_t ch = 0; ch < 2; ch++) {
        float* x = (ch == 0) ? a_ : b_;
        if (x == nullptr) break;
        GlideSvf c = c0;
        float m = mix0;
        GlideSvfState& s = p_.s[ch];
        for (uint16_t i = 0; i < n_; i++) {
            c.a1 += da1;
            c.a2 += da2;
            c.a3 += da3;
            m += dMix;
            const float g = m * m * (3.0f - 2.0f * m);  // the fade on an S-curve: no corner where it starts or ends
            const float v = x[i];
            x[i] = v + g * (glideSvfRun(c, s, v, out) - v);
        }
        s.ic1 = finiteOrZero(s.ic1);
        s.ic2 = finiteOrZero(s.ic2);
    }
}

#endif
