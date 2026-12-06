#ifndef __MASTER_OUT_H
#define __MASTER_OUT_H

// The last stage before the codec (V1.23, backlog 78, sprint 1): the LIMITER and MUTE.
//
// Until V1.22 every sample went through softKneeClip(): flat up to 0.667 (-3.5 dBFS), then bent toward 1.0, so every peak
// above -3.5 dBFS lost level and gained harmonics, whether the mix was too loud or not; LIMITER only scaled that
// curve; MUTE cut the output at once (a click).
// Now:
//   - a limiter with one block of look-ahead (32 samples, 0.7 ms more latency): the block played now is the one that
//     came in last time. Its gain ramps down across the played block to what the incoming block needs, so a peak never
//     meets a step of gain, and comes back with an 80 ms release, never above what the played or the incoming block
//     allows. A signal under the ceiling passes unchanged (only delayed); nothing ever leaves above the ceiling.
//   - the ceiling is LIMITER (-10 to 0 dB); after the limiter only a hard clamp just under full scale (the 32-bit
//     conversion must never reach 2^31; the limiter already keeps the samples below the ceiling).
//   - MUTE fades over 7 blocks (5 ms) both ways; once silent the stored block is cleared, so unmuting starts from silence.
// The idea and the numbers are those of the manufacturer's V1.10 (ControllerAudio.cpp, audio_output).
//
// Hardware-free (02 Software/tests/test_masterout.cpp).

#include <math.h>
#include <stdint.h>
#include <string.h>

const uint16_t kMasterMaxBlock = 64;
const float kMasterReleaseS = 0.080f;
const uint8_t kMasterMuteBlocks = 7;
const float kMasterOutMax = 0.99999994f;  // the largest float below 1

struct MasterOut {
    float heldL[kMasterMaxBlock], heldR[kMasterMaxBlock];  // the block played next
    float heldPeak;                                        // its peak
    float gain;                                            // the limiter's gain at the end of the last block
    float mute;                                            // MUTE's gain at the end of the last block (1 open, 0 shut)
    bool flushed;                                          // shut and the held block played out: the output is silence
    float release;                                         // release coefficient per sample
};

inline void masterOutInit(MasterOut& m_, float rate_) {
    memset(&m_, 0, sizeof(m_));
    m_.gain = 1.0f;
    m_.mute = 1.0f;
    m_.release = 1.0f - expf(-1.0f / (kMasterReleaseS * rate_));
}

// One block, in place: l_ and r_ hold the master pair of this block and get what is played now. ceiling_: the LIMITER
// (0.316 to 1.0); muted_: MUTE. n_ at most kMasterMaxBlock and the same every call. Returns false when the block is
// silence (muted and played out), so the caller may skip work.
inline bool masterOutBlock(MasterOut& m_, float* l_, float* r_, uint16_t n_, float ceiling_, bool muted_) {
    const float invN = 1.0f / static_cast<float>(n_);
    // MUTE: the incoming block fades; once shut, the held block is played one more time, then silence
    const float mute0 = m_.mute;
    const float step = 1.0f / static_cast<float>(kMasterMuteBlocks);
    m_.mute = muted_ ? fmaxf(mute0 - step, 0.0f) : fminf(mute0 + step, 1.0f);
    if (muted_ && (mute0 <= 0.0f) && m_.flushed) {
        memset(l_, 0, n_ * sizeof(float));
        memset(r_, 0, n_ * sizeof(float));
        memset(m_.heldL, 0, sizeof(m_.heldL));
        memset(m_.heldR, 0, sizeof(m_.heldR));
        m_.heldPeak = 0.0f;
        return false;
    }
    m_.flushed = muted_ && (mute0 <= 0.0f);
    float peakIn = 0.0f;
    const float dMute = (m_.mute - mute0) * invN;
    for (uint16_t i = 0; i < n_; i++) {
        const float g = mute0 + dMute * static_cast<float>(i + 1);
        l_[i] *= g;
        r_[i] *= g;
        peakIn = fmaxf(peakIn, fmaxf(fabsf(l_[i]), fabsf(r_[i])));
    }
    // LIMITER: the gain the incoming block needs, the one the played block needs, a ramp down or the release
    const float need = (peakIn > ceiling_) ? (ceiling_ / peakIn) : 1.0f;
    const float capPlay = (m_.heldPeak > ceiling_) ? (ceiling_ / m_.heldPeak) : 1.0f;
    float gain = fminf(m_.gain, capPlay);
    const float cap = fminf(need, capPlay);
    const float down = (need < gain) ? ((need - gain) * invN) : 0.0f;
    for (uint16_t i = 0; i < n_; i++) {
        if (down < 0.0f) {
            gain += down;
        } else {
            gain += m_.release * (cap - gain);
            if (gain > cap) gain = cap;
        }
        const float inL = l_[i], inR = r_[i];
        float oL = m_.heldL[i] * gain, oR = m_.heldR[i] * gain;
        oL = (oL > kMasterOutMax) ? kMasterOutMax : ((oL < -kMasterOutMax) ? -kMasterOutMax : oL);
        oR = (oR > kMasterOutMax) ? kMasterOutMax : ((oR < -kMasterOutMax) ? -kMasterOutMax : oR);
        l_[i] = oL;
        r_[i] = oR;
        m_.heldL[i] = inL;
        m_.heldR[i] = inR;
    }
    m_.gain = gain;
    m_.heldPeak = peakIn;
    return true;
}

#endif
