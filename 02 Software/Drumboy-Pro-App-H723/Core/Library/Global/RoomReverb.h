// Room reverb (V1.26, backlog 82): the ROOM type rebuilt. Hardware-free so it can be tested on a PC (test_reverbtypes) and heard there
// first (02 Software/tools/reverb_audition.cpp).
//
// Until V1.26 the ROOM was the original Freeverb layout: 8 parallel comb filters and 4 allpass filters, a mono input, and its right channel
// the whole signal, dry and wet, delayed by SURROUND (0 to 20 ms). Measured on its click response: the echoes never became dense (an
// echo density of 0.6 to 0.8 where a diffuse tail is 1: a grainy, fluttering tail), its spectrum rippled by 12 to 15 dB from one
// frequency to the next (8 combs ringing at their own pitches: the metallic "boing" on a snare), and the right channel was the left one
// late, which also delayed the dry sound on one side.
//
// Now it is what a room is made of:
//   - early reflections: six for each side from a tapped delay, 2 to 45 ms, alternating signs, falling in level, a little duller than the
//     sound (walls take the highs), their spacing following SIZE;
//   - the tail: the feedback delay network of SpaceReverb.h with short lines (kRoomLayout, 9.5 to 32 ms, half that at SIZE 0) and a
//     drift of 3.5 samples, so it is dense within about 50 ms and nothing rings at one pitch;
//   - two decorrelated outputs; SURROUND is the width of the pair, as for SPRING and SPACE.
// SIZE and DECAY keep the meaning they had: together they set the reverb time as the old feedback did (0.6 s at 0/0, about 1 s at the
// defaults, 2.7 s at 80/80), and DAMPING sets how much sooner the highs die as the old comb lowpass did.
//
// Memory: roomMemoryFloats() = the network's lines and diffusers plus the early reflections' 2,112 floats.
#ifndef __ROOMREVERB_H
#define __ROOMREVERB_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "DspMath.h"
#include "SpaceReverb.h"

const uint16_t kRoomErSize = 2112;  // the early reflections' delay: 47.9 ms, the longest tap at SIZE 100 is 45 ms
const uint8_t kRoomErTaps = 6;

constexpr uint32_t roomMemoryFloats() { return kRoomLayout.floats() + kRoomErSize; }

struct RoomSettings {
    SpaceSettings tail;  // sizeScale also sets the reflections' spacing
    float erCoef;        // the reflections' lowpass (one pole)
};

struct RoomReverb {
    SpaceReverb tail;
    float* er = nullptr;
    uint16_t erPos = 0;
    float erCoef = 0.5f, erState = 0.0f;

    DSPNOINLINE void init(float* memory_, const RoomSettings& s_, float sampleRate_) {
        tail.init(memory_, s_.tail, sampleRate_, kRoomLayout);
        er = memory_ + kRoomLayout.floats();
        memset(er, 0, sizeof(float) * kRoomErSize);
        erPos = 0;
        erState = 0.0f;
        set(s_);
    }

    DSPNOINLINE void set(const RoomSettings& s_) {
        tail.set(s_.tail);
        erCoef = !(s_.erCoef > 0.01f) ? 0.01f : ((s_.erCoef > 1.0f) ? 1.0f : s_.erCoef);
    }

    void renorm() { tail.renorm(); }

    // A reflection `d_` samples old (1 .. kRoomErSize - 2), read between two samples.
    float tap(float d_) const {
        const float fp0 = static_cast<float>(erPos) - d_;
        const float fp = (fp0 < 0.0f) ? fp0 + static_cast<float>(kRoomErSize) : fp0;
        int32_t i = static_cast<int32_t>(fp);
        const float f = fp - static_cast<float>(i);
        if (i >= kRoomErSize) i = 0;
        const int32_t j = (i + 1 >= kRoomErSize) ? 0 : i + 1;
        return er[i] + f * (er[j] - er[i]);
    }

    // One sample in (mono), two out.
    void process(float in_, float& outL_, float& outR_) {
        // the reflections (samples at SIZE 100; the network's size scale, gliding with it, stretches them)
        static const float kTapL[kRoomErTaps] = {97.0f, 331.0f, 617.0f, 941.0f, 1379.0f, 1873.0f};
        static const float kTapR[kRoomErTaps] = {181.0f, 449.0f, 773.0f, 1153.0f, 1621.0f, 1987.0f};
        static const float kGainL[kRoomErTaps] = {0.80f, -0.68f, 0.58f, -0.49f, 0.41f, -0.33f};
        static const float kGainR[kRoomErTaps] = {-0.78f, 0.66f, -0.56f, 0.47f, -0.39f, 0.31f};
        erState += erCoef * (in_ - erState);
        er[erPos] = erState;
        const float sc = tail.scale;
        float el = 0.0f, eR = 0.0f;
        for (uint8_t k = 0; k < kRoomErTaps; k++) {
            el += kGainL[k] * tap(kTapL[k] * sc);
            eR += kGainR[k] * tap(kTapR[k] * sc);
        }
        if (++erPos >= kRoomErSize) erPos = 0;
        float l, r;
        tail.process(in_, l, r);
        outL_ = l + 0.35f * el;
        outR_ = r + 0.35f * eR;
    }
};

#endif
