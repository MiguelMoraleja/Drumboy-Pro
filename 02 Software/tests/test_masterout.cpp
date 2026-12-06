// Host-side tests for the master output stage (MasterOut.h, V1.23): a signal under the ceiling passes unchanged, one
// block late; nothing leaves above the ceiling; the gain comes back with the release; a loud sine is limited with far
// less distortion than the V1.22 soft clip; MUTE fades both ways without a step and ends in silence.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "DspMath.h"
#include "MasterOut.h"

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                                \
    do {                                                                \
        ++checks;                                                       \
        if (!(cond)) {                                                  \
            ++failures;                                                 \
            std::printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond); \
            std::printf(__VA_ARGS__);                                   \
            std::printf("\n");                                          \
        }                                                               \
    } while (0)

static const float kRate = 44100.0f;
static const uint16_t kN = 32;

// Harmonic distortion of a sine of frequency f_ (an exact number of cycles in y_): the energy outside the fundamental.
static float thd(const std::vector<float>& y_, float f_) {
    const size_t n = y_.size();
    double c = 0, s = 0, total = 0;
    for (size_t i = 0; i < n; i++) {
        const double ph = 6.283185307179586 * f_ * static_cast<double>(i) / kRate;
        c += y_[i] * std::cos(ph), s += y_[i] * std::sin(ph);
        total += static_cast<double>(y_[i]) * y_[i];
    }
    const double fund = 2.0 * (c * c + s * s) / static_cast<double>(n);
    return static_cast<float>(std::sqrt(std::fmax(total - fund, 0.0) / fund));
}

int main() {
    MasterOut m;
    masterOutInit(m, kRate);
    float l[kN], r[kN];

    // 1. Under the ceiling: the same samples, one block later
    std::vector<float> inL, outL;
    bool same = true;
    for (int b = 0; b < 100; b++) {
        for (int i = 0; i < kN; i++) {
            const float x = 0.95f * std::sin(0.01f * static_cast<float>(b * kN + i));
            l[i] = x, r[i] = -x;
            inL.push_back(x);
        }
        masterOutBlock(m, l, r, kN, 1.0f, false);
        for (int i = 0; i < kN; i++) {
            outL.push_back(l[i]);
            if (b > 0) same = same && (l[i] == inL[(b - 1) * kN + i]) && (r[i] == -inL[(b - 1) * kN + i]);
        }
    }
    CHECK(same, "under the ceiling the signal passes unchanged, one block late");

    // 2. Loud: a 110 Hz sine at +6 dB for 0.5 s, then at -12 dB; ceilings 0, -3 and -10 dB
    for (float ceilingDb : {0.0f, -3.0f, -10.0f}) {
        const float ceiling = std::pow(10.0f, ceilingDb / 20.0f);
        masterOutInit(m, kRate);
        float peak = 0.0f;
        int blocksBack = -1;
        for (int b = 0; b < 2000; b++) {
            const float amp = (b < 690) ? 2.0f : 0.25f;
            for (int i = 0; i < kN; i++) l[i] = r[i] = amp * std::sin(6.2831853f * 110.0f * static_cast<float>(b * kN + i) / kRate);
            masterOutBlock(m, l, r, kN, ceiling, false);
            for (int i = 0; i < kN; i++) peak = std::fmax(peak, std::fabs(l[i]));
            if ((b > 690) && (blocksBack < 0) && (m.gain > 0.999f)) blocksBack = b - 690;
        }
        CHECK(peak <= ceiling * 1.00001f, "ceiling %.0f dB: peak %f over %f", ceilingDb, peak, ceiling);
        const float ms = static_cast<float>(blocksBack * kN) * 1000.0f / kRate;
        CHECK((blocksBack > 0) && (ms > 300.0f) && (ms < 800.0f), "ceiling %.0f dB: gain back to unity after %.0f ms", ceilingDb, ms);
        if (ceilingDb == 0.0f) std::printf("   +6 dB into a 0 dB ceiling: peak %.5f, unity again %.0f ms after the end\n", peak, ms);
    }

    // 3. Distortion of a sine at 0.9 (-0.9 dBFS, under the ceiling) and at 1.4 (+2.9 dB, limited), against the V1.22 clip
    for (float amp : {0.9f, 1.4f}) {
        masterOutInit(m, kRate);
        std::vector<float> yNew, yOld;
        const float f = 441.0f;  // 100 samples a cycle
        for (int b = 0; b < 1000; b++) {
            for (int i = 0; i < kN; i++) {
                const float x = amp * static_cast<float>(std::sin(6.283185307179586 * f * static_cast<double>(b * kN + i) / kRate));
                l[i] = r[i] = x;
                if (b >= 500) yOld.push_back(softKneeClip(x));
            }
            masterOutBlock(m, l, r, kN, 1.0f, false);
            if (b >= 500) for (int i = 0; i < kN; i++) yNew.push_back(l[i]);
        }
        yNew.resize(16000), yOld.resize(16000);  // 160 cycles
        const float tNew = thd(yNew, f), tOld = thd(yOld, f);
        std::printf("   sine at %.1f: distortion %.4f %% (V1.22 soft clip: %.2f %%)\n", amp, 100.0f * tNew, 100.0f * tOld);
        if (amp < 1.0f) CHECK(tNew < 1e-5f, "under the ceiling: no distortion (%e)", tNew);
        CHECK(tNew < 0.1f * tOld, "at least ten times less distortion than the soft clip: %e against %e", tNew, tOld);
    }

    // 4. MUTE: the output fades in about 5 ms without a step, is then silent (and says so), and fades in again
    masterOutInit(m, kRate);
    float prev = 0.0f, biggest = 0.0f;
    int firstSilent = -1, silentBlocks = 0;
    bool unmutedRises = false;
    for (int b = 0; b < 200; b++) {
        const bool muted = (b >= 50) && (b < 120);
        for (int i = 0; i < kN; i++) l[i] = r[i] = 0.5f;  // a steady level: the fade is the only movement
        const bool sound = masterOutBlock(m, l, r, kN, 1.0f, muted);
        if (!sound) {
            silentBlocks++;
            if (firstSilent < 0) firstSilent = b;
        }
        for (int i = 0; i < kN; i++) {
            if (b > 1) biggest = std::fmax(biggest, std::fabs(l[i] - prev));
            prev = l[i];
        }
        if ((b == 125) && (l[kN - 1] > 0.0f) && (l[kN - 1] < 0.5f)) unmutedRises = true;
    }
    const float fadeMs = static_cast<float>((firstSilent - 50) * kN) * 1000.0f / kRate;
    CHECK(biggest < 0.5f / (kMasterMuteBlocks * kN) * 1.01f, "the fade has no step: %f", biggest);
    CHECK((fadeMs > 4.0f) && (fadeMs < 8.0f), "silent %.1f ms after MUTE", fadeMs);
    CHECK(silentBlocks > 50, "then silent: %d blocks", silentBlocks);
    CHECK(unmutedRises, "unmuting fades in");
    std::printf("   MUTE: silent %.1f ms after the key, largest step %.5f\n", fadeMs, biggest);

    std::printf("test_masterout: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
