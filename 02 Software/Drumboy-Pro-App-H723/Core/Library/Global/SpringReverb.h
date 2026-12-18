// Spring reverb (V1.22, backlog 77; the dispersion rebuilt in V1.26, backlog 82): the sound of a spring tank, as a waveguide.
// Hardware-free so it can be tested on a PC (02 Software/tests/test_reverbtypes.cpp) and heard there first
// (02 Software/tools/reverb_audition.cpp).
//
// A spring is a long delay with dispersion: a click goes in and comes back as a chirp, again and again with less each time. In a helical
// spring the chirps live below a transition frequency fC (about 4 kHz, set by the spring's coil): the lows arrive first and the higher a
// frequency is the later it comes, piling up toward fC (the "drip"); above fC a tank gives back little. Abel, Berners, Costello and Smith
// ("Spring reverb emulation using dispersive allpass filters in a waveguide structure", AES 2006), Valimaki, Parker and Abel
// ("Parametric spring reverberation effect", JAES 2010) and Parker ("Efficient dispersion generation structures for spring reverb
// emulation", EURASIP 2011) model it as a feedback loop of
//     a delay (the round trip)  +  a cascade of stretched allpass sections (the dispersion)  +  a lowpass at fC  +  the loss
// which is what is built here. A section is A(z) = (a + z^-K) / (1 + a z^-K) with a > 0 and K = 5: its delay is smallest at DC and
// largest at fs / 2K = 4.4 kHz, `stages` of them make the chirp, and the lowpass takes away the copies of the chirp that the stretching
// makes above fC. The loop's delay moves by a sample or so at random (a slow walk), so the echoes are never exactly alike, as in a real
// tank. The input goes through a band (the transducers) and a mild soft clip (the crack of a hard hit), and the two channels are two
// springs of different length, as in a dual-spring tank, so the stereo image is real and not a delayed copy.
//
// Until V1.26 the sections were first-order (K = 1) with a < 0: the chirps fell from the top of the spectrum to the bottom (a laser's
// "pew", not a spring's drip) and reached 10 kHz and more, and the echoes repeated exactly.
//
// A section is computed as y = a x + (1 - a^2) v[n - K], v[n] = x - a v[n - K] (the same filter as the textbook two-multiplier form, one
// multiply fewer in the dependent chain); every section keeps its last K values in the pool and all of them step through those K places
// together, so a section costs what a first-order one did. The two springs run in the same loop over the sections so the processor can
// overlap them.
//
// The loop's delay can change while it runs (the SIZE field): it glides toward the new length a fraction of a sample at a time (a
// cubic read), so a turn of the knob bends the tail like a stretched spring and never clicks.
//
// Memory: springMemoryFloats() = the two loops (about 3,700 floats at the longest) and the sections' states (2 x 128 x 5).
// CPU: `stages` sections per sample and spring, 4 floating point operations each, and two biquads per spring.
#ifndef __SPRINGREVERB_H
#define __SPRINGREVERB_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "DspMath.h"

const uint16_t kSpringMaxStages = 128;
const uint8_t kSpringStretch = 5;                // K: the sections' delay is z^-5, so the chirps pile up toward fC = fs / 10 = 4.4 kHz
constexpr uint16_t kSpringLenMax[2] = {1700, 2000};  // the longest loop delay of each spring, samples
const uint16_t kSpringPad = 8;                   // samples a loop's memory is longer than its longest delay (the cubic read and the walk)
const uint16_t kSpringMinLen = 16;
const float kSpringDelaySlew = 0.02f;            // samples a loop's delay moves in one sample (2 %: about a 25th of a semitone)
const float kSpringDispSlew = 2.0e-5f;           // the sections' coefficient moves at most this much in one sample (0.35 in 0.4 s: the chirp is retuned, it does not click)
const float kSpringWalk = 1.5f;                  // samples the loop's delay wanders at most (a slow random walk, about 3 Hz)

constexpr uint32_t springStateFloats() { return 2u * kSpringMaxStages * kSpringStretch; }
constexpr uint32_t springMemoryFloats() { return static_cast<uint32_t>(kSpringLenMax[0]) + kSpringLenMax[1] + 2u * kSpringPad + springStateFloats(); }

struct SpringSettings {
    uint16_t loopLen[2];  // the delays of the two loops in samples (about 15 to 45 ms); the dispersion adds its own delay to each round trip
    uint8_t stages;       // dispersive sections (the chirp: more is a longer "drip")
    float disp;           // the sections' coefficient a, 0.3 .. 0.85 (more: the chirp is longer and more of it sits close to fC)
    float loopGain;       // what is fed back each round, 0..0.99 (the decay)
    float lossHz;         // the loop's lowpass: each round trip is duller
    float inHpHz;         // the transducer's band: low cut ...
    float inLpHz;         // ... and high cut
    float drive;          // input soft clip: 1 = almost none, 3 = a hard hit cracks
};

// A biquad (transposed direct form II).
struct SpringBiquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    void lowpass(float hz_, float q_, float sampleRate_) {
        const float w = 6.2831853f * hz_ / sampleRate_, cw = cosf(w), al = sinf(w) / (2.0f * q_), n = 1.0f / (1.0f + al);
        b0 = b2 = 0.5f * (1.0f - cw) * n;
        b1 = (1.0f - cw) * n;
        a1 = -2.0f * cw * n;
        a2 = (1.0f - al) * n;
    }
    float run(float x_) {
        const float y = b0 * x_ + z1;
        z1 = b1 * x_ - a1 * y + z2;
        z2 = b2 * x_ - a2 * y;
        return y;
    }
};

// A tank: two springs fed with the same input, two outputs. The memory (springMemoryFloats()) is given at init.
struct SpringPair {
    float* line[2] = {nullptr, nullptr};
    float* st[2] = {nullptr, nullptr};      // the sections' last K values: section k's at st[spring][k * K + phase]
    uint16_t cap[2] = {0, 0};
    uint16_t pos[2] = {0, 0};
    uint8_t phase = 0;                      // the place in the sections' K values (0..K-1)
    float delay[2] = {0.0f, 0.0f}, target[2] = {0.0f, 0.0f};
    uint8_t stages = 0;
    float a = 0.6f, aTarget = 0.6f, c = 0.64f, g = 0.8f;  // c = 1 - a^2
    SpringBiquad fc[2][2];                  // the lowpass at fC, fourth order (Butterworth), per spring
    SpringBiquad inFc[2];                   // the same on the input: the first echo has no copy of the chirp above fC either
    float lossState[2] = {0.0f, 0.0f}, lossCoef = 0.0f;
    float hpState = 0.0f, hpCoef = 0.0f, lpState = 0.0f, lpCoef = 0.0f;
    float dcIn[2] = {0.0f, 0.0f}, dcOut[2] = {0.0f, 0.0f};
    float drive = 1.0f, invDrive = 1.0f;
    uint32_t rng = 22222u;
    float walk[2] = {0.0f, 0.0f}, walkV[2] = {0.0f, 0.0f}, walkCoef = 0.0f;

    DSPNOINLINE void init(float* memory_, const SpringSettings& s_, float sampleRate_) {
        cap[0] = static_cast<uint16_t>(kSpringLenMax[0] + kSpringPad);
        cap[1] = static_cast<uint16_t>(kSpringLenMax[1] + kSpringPad);
        line[0] = memory_;
        line[1] = memory_ + cap[0];
        st[0] = line[1] + cap[1];
        st[1] = st[0] + kSpringMaxStages * kSpringStretch;
        memset(memory_, 0, sizeof(float) * springMemoryFloats());
        phase = 0;
        for (uint8_t i = 0; i < 2; i++) {
            pos[i] = 0;
            lossState[i] = dcIn[i] = dcOut[i] = walk[i] = walkV[i] = 0.0f;
            delay[i] = target[i] = clampLen(s_.loopLen[i], i);
            for (uint8_t j = 0; j < 2; j++) {
                fc[i][j].lowpass(0.1f * sampleRate_, (j == 0) ? 0.5411961f : 1.3065630f, sampleRate_);  // Butterworth: Q of the two pairs of poles
                fc[i][j].z1 = fc[i][j].z2 = 0.0f;
            }
        }
        for (uint8_t j = 0; j < 2; j++) {
            inFc[j].lowpass(0.1f * sampleRate_, (j == 0) ? 0.5411961f : 1.3065630f, sampleRate_);
            inFc[j].z1 = inFc[j].z2 = 0.0f;
        }
        hpState = lpState = 0.0f;
        stages = 0;
        rng = 22222u;
        walkCoef = 1.0f - expf(-6.2831853f * 3.0f / sampleRate_);
        set(s_, sampleRate_, true);
    }

    static float clampLen(uint16_t len_, uint8_t spring_) {
        const uint16_t len = (len_ < kSpringMinLen) ? kSpringMinLen : ((len_ > kSpringLenMax[spring_]) ? kSpringLenMax[spring_] : len_);
        return static_cast<float>(len);
    }

    // The settings that can change while it runs. The delays and the dispersion glide to their new values.
    DSPNOINLINE void set(const SpringSettings& s_, float sampleRate_, bool first_ = false) {
        const uint8_t stagesNew = (s_.stages > kSpringMaxStages) ? static_cast<uint8_t>(kSpringMaxStages) : s_.stages;
        for (uint8_t k = stagesNew; k < stages; k++) {  // a section that is switched off starts from rest when it is back
            for (uint8_t j = 0; j < kSpringStretch; j++) st[0][k * kSpringStretch + j] = st[1][k * kSpringStretch + j] = 0.0f;
        }
        stages = stagesNew;
        aTarget = (isFiniteBits(s_.disp)) ? s_.disp : 0.6f;
        if (aTarget < 0.05f) aTarget = 0.05f;
        if (aTarget > 0.9f) aTarget = 0.9f;
        if (first_) {
            a = aTarget;
            c = 1.0f - a * a;
        }
        g = (s_.loopGain < 0.0f) ? 0.0f : ((s_.loopGain > 0.99f) ? 0.99f : s_.loopGain);
        lossCoef = onePole(s_.lossHz, sampleRate_);
        hpCoef = onePole(s_.inHpHz, sampleRate_);
        lpCoef = onePole(s_.inLpHz, sampleRate_);
        drive = (s_.drive < 0.5f) ? 0.5f : s_.drive;
        invDrive = 1.0f / drive;
        target[0] = clampLen(s_.loopLen[0], 0);
        target[1] = clampLen(s_.loopLen[1], 1);
    }

    static float onePole(float hz_, float sampleRate_) {
        float hz = hz_;
        if (!(hz > 1.0f)) hz = 1.0f;
        if (hz > 0.45f * sampleRate_) hz = 0.45f * sampleRate_;
        return 1.0f - expf(-6.2831853f * hz / sampleRate_);
    }

    // What the loop gives back `d_` samples after it was written (Catmull-Rom between four samples).
    float readLoop(uint8_t ch_, float d_) {
        const float rd0 = static_cast<float>(pos[ch_]) - d_;
        const float rd = (rd0 < 0.0f) ? rd0 + static_cast<float>(cap[ch_]) : rd0;
        int32_t i1 = static_cast<int32_t>(rd);
        const float f = rd - static_cast<float>(i1);
        const int32_t size = cap[ch_];
        if (i1 >= size) i1 = 0;  // (a tiny negative position plus the size rounds up to the size itself)
        const float* b = line[ch_];
        const int32_t i0 = (i1 == 0) ? size - 1 : i1 - 1;
        const int32_t i2 = (i1 + 1 >= size) ? i1 + 1 - size : i1 + 1;
        const int32_t i3 = (i2 + 1 >= size) ? i2 + 1 - size : i2 + 1;
        const float y0 = b[i0], y1 = b[i1], y2 = b[i2], y3 = b[i3];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // One sample in (mono), two out.
    void process(float in_, float& outL_, float& outR_) {
        // the transducer's band, and the crack of a hard hit
        lpState += lpCoef * (in_ - lpState);
        hpState += hpCoef * (lpState - hpState);
        float x = inFc[1].run(inFc[0].run(lpState - hpState));
        x = tanhSoft(x * drive) * invDrive;
        // the dispersion on its way to a new coefficient
        if (a != aTarget) {
            const float diff = aTarget - a;
            a = (fabsf(diff) <= kSpringDispSlew) ? aTarget : ((diff > 0.0f) ? a + kSpringDispSlew : a - kSpringDispSlew);
            c = 1.0f - a * a;
        }
        // a delay on its way to a new length, and the slow random walk around it
        for (uint8_t ch = 0; ch < 2; ch++) {
            if (delay[ch] != target[ch]) {
                const float diff = target[ch] - delay[ch];
                delay[ch] = (fabsf(diff) <= kSpringDelaySlew) ? target[ch] : ((diff > 0.0f) ? delay[ch] + kSpringDelaySlew : delay[ch] - kSpringDelaySlew);
            }
            rng = rng * 1664525u + 1013904223u;
            const float n = static_cast<float>(static_cast<int32_t>(rng)) * (1.0f / 2147483648.0f);  // -1 .. 1
            walkV[ch] += walkCoef * (n - walkV[ch]);
            walk[ch] += walkCoef * (walkV[ch] * 80.0f - walk[ch]);  // (a standard deviation of about 0.45)
            if (walk[ch] > 1.0f) walk[ch] = 1.0f;
            if (walk[ch] < -1.0f) walk[ch] = -1.0f;
        }
        // the loops: what comes round each spring ...
        float s0 = readLoop(0, delay[0] + kSpringWalk * walk[0] + 2.0f), s1 = readLoop(1, delay[1] + kSpringWalk * walk[1] + 2.0f);
        float* w0 = st[0] + phase;
        float* w1 = st[1] + phase;
        const float aa = a, cc = c;
        for (uint16_t k = 0; k < stages; k++) {  // ... is spread by the dispersion ...
            const uint16_t j = static_cast<uint16_t>(k * kSpringStretch);
            const float p0 = w0[j], p1 = w1[j];
            const float y0 = aa * s0 + cc * p0;
            const float y1 = aa * s1 + cc * p1;
            w0[j] = s0 - aa * p0;
            w1[j] = s1 - aa * p1;
            s0 = y0;
            s1 = y1;
        }
        if (++phase >= kSpringStretch) phase = 0;
        s0 = fc[0][1].run(fc[0][0].run(s0));  // ... loses what lies above fC ...
        s1 = fc[1][1].run(fc[1][0].run(s1));
        lossState[0] += lossCoef * (s0 - lossState[0]);  // ... and its highs ...
        lossState[1] += lossCoef * (s1 - lossState[1]);
        s0 = lossState[0];
        s1 = lossState[1];
        const float d0 = s0 - dcIn[0] + 0.995f * dcOut[0];  // (a DC blocker keeps the loop clean at its low end)
        const float d1 = s1 - dcIn[1] + 0.995f * dcOut[1];
        dcIn[0] = s0;
        dcIn[1] = s1;
        dcOut[0] = d0;
        dcOut[1] = d1;
        line[0][pos[0]] = finiteOrZero(x + g * d0);  // ... and goes round again with the input added.
        line[1][pos[1]] = finiteOrZero(x + g * d1);
        if (++pos[0] >= cap[0]) pos[0] = 0;
        if (++pos[1] >= cap[1]) pos[1] = 0;
        outL_ = d0;
        outR_ = d1;
    }

    static float tanhSoft(float x_) {  // x (1 - x^2/3) up to 1, then flat: cheap and smooth enough for a soft clip
        if (x_ > 1.0f) return 0.66666667f;
        if (x_ < -1.0f) return -0.66666667f;
        return x_ - x_ * x_ * x_ * 0.33333333f;
    }
};

#endif
