// The ROOM as the firmware has it (Global.h: struct Reverb, processReverbComb, processReverbAllpass; Controller::processAudioReverb), for the
// host tests that run it (test_reverbtypes, test_fxview).
#ifndef __ROOMREF_H
#define __ROOMREF_H

#include <vector>

#include "ReverbTypes.h"

struct RoomRef {
    static const int kComb[8];
    static const int kAp[4];
    std::vector<float> comb[8], ap[4];
    int ci[8] = {0}, ai[4] = {0};
    float cf[8] = {0};
    float fb = 0.8f, d1 = 0.2f, d2 = 0.8f, apFb = 0.35f;
    void init(const ReverbSet& s) {
        for (int i = 0; i < 8; i++) comb[i].assign(kComb[i], 0.0f);
        for (int i = 0; i < 4; i++) ap[i].assign(kAp[i], 0.0f);
        fb = 0.70f + (s.size / 100.0f) * 0.15f + (s.decay / 100.0f) * 0.13f;
        d1 = 0.05f + (s.damping / 100.0f) * 0.45f;
        d2 = 1.0f - d1;
    }
    float process(float in) {
        const float inC = in * 0.015f;
        float sum = 0.0f;
        for (int i = 0; i < 8; i++) {
            const float out = comb[i][ci[i]];
            cf[i] = out * d2 + cf[i] * d1;
            comb[i][ci[i]] = inC + cf[i] * fb;
            if (++ci[i] >= kComb[i]) ci[i] = 0;
            sum += out;
        }
        float x = sum;
        for (int i = 0; i < 4; i++) {
            const float b = ap[i][ai[i]];
            const float out = b - x;
            ap[i][ai[i]] = x + b * apFb;
            if (++ai[i] >= kAp[i]) ai[i] = 0;
            x = out;
        }
        return x;
    }
};
const int RoomRef::kComb[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
const int RoomRef::kAp[4] = {225, 556, 441, 341};

#endif
