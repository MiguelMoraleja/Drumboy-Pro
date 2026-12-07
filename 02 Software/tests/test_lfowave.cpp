// Host-side test of the LFO waves (LfoWave.h, V1.24): SINE, TRI, SAW and SQR worked out from their formulas are the entries of
// the tables the firmware held until V1.23, bit for bit (the fingerprint of each old row, taken from Lfo.h of V1.23), and
// RANDOM is its old row; every value is far enough from a rounding boundary that the device's sin() and its fast float
// math give the same floats as this PC.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "LfoView.h"
#include "LfoWave.h"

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

// FNV-1a over the little-endian bytes of each float: the fingerprints of the five rows of kLfoDataLibrary in V1.23.
static const uint32_t kV123Rows[kLfoWaves] = {0x086e1a88u, 0xd337d3e4u, 0x4c2bd583u, 0x100fbbc5u, 0xe1dcb793u};

static uint32_t fingerprint(const float* sine_, uint8_t type_) {
    uint32_t h = 2166136261u;
    for (uint16_t i = 0; i < kLfoWaveSize; i++) {
        const float v = lfoWave(sine_, type_, i);
        uint8_t b[4];
        std::memcpy(b, &v, 4);  // the host is little-endian, as the device
        for (int k = 0; k < 4; k++) h = (h ^ b[k]) * 16777619u;
    }
    return h;
}

// How far a double lies from the midpoints between its float and that float's neighbours, in units of the double's last bit:
// a few bits of error (another libm, a reciprocal instead of a division) cannot change the float when this is large.
static double floatMargin(double v_) {
    const float f = static_cast<float>(v_);
    const double lo = 0.5 * (static_cast<double>(f) + static_cast<double>(std::nextafter(f, -INFINITY)));
    const double hi = 0.5 * (static_cast<double>(f) + static_cast<double>(std::nextafter(f, INFINITY)));
    const double ulp = std::nextafter(v_, INFINITY) - v_;
    return std::fmin(std::fabs(v_ - lo), std::fabs(hi - v_)) / ((ulp > 0.0) ? ulp : 1e-300);
}

int main() {
    static float sine[kLfoWaveSize];
    lfoSineFill(sine);

    // 1. Every wave is the old row, bit for bit
    for (uint8_t t = 0; t < kLfoWaves; t++) {
        const uint32_t h = fingerprint(sine, t);
        CHECK(h == kV123Rows[t], "wave %u: fingerprint %08x, V1.23 %08x", t, h, kV123Rows[t]);
    }

    // 2. A few entries by value: the shapes are where the old tables had them
    CHECK(sine[0] == 0.5f && sine[800] == 1.0f && sine[1600] == 0.5f && sine[2400] == 0.0f && sine[1] == 0.5009817f, "sine");
    CHECK(lfoWave(sine, 1, 0) == 0.5f && lfoWave(sine, 1, 800) == 1.0f && lfoWave(sine, 1, 2400) == 0.0f && lfoWave(sine, 1, 3199) == 0.499375f, "tri");
    CHECK(lfoWave(sine, 2, 0) == 0.5f && lfoWave(sine, 2, 1599) == 0.9996875f && lfoWave(sine, 2, 1600) == 0.0f && lfoWave(sine, 2, 3199) == 0.4996875f, "saw");
    CHECK(lfoWave(sine, 3, 1599) == 1.0f && lfoWave(sine, 3, 1600) == 0.0f, "square");
    CHECK(lfoWave(sine, 4, 0) == 0.8444219f && lfoWave(sine, 4, 3200) == 0.8444219f, "random, and an index past the end wraps");

    // 3. The margins: the seven-decimal rounding of the sine is never near a tie, and no double is near a float boundary
    double tie = 1.0, worst = 1e300;
    for (uint16_t i = 0; i < kLfoWaveSize; i++) {
        const double v = 0.5 + 0.5 * std::sin(6.283185307179586 * i / 3200.0), x = v * 1.0e7;
        tie = std::fmin(tie, std::fabs((x - std::floor(x)) - 0.5));
        worst = std::fmin(worst, floatMargin(std::floor(x + 0.5) / 1.0e7));
        const uint16_t k = (i <= 800) ? static_cast<uint16_t>(800 + i) : ((i <= 2400) ? static_cast<uint16_t>(2400 - i) : static_cast<uint16_t>(i - 2400));
        worst = std::fmin(worst, floatMargin(k / 1600.0));
        worst = std::fmin(worst, floatMargin(((i + 1600) % 3200) / 3200.0));
    }
    std::printf("   the sine's rounding is at least %.1e of a step from a tie; every double at least %.0f bits' worth from a float boundary\n", tie, worst);
    CHECK(tie > 1e-5, "the sine is never near a seven-decimal tie: %e", tie);
    CHECK(worst > 1000.0, "no value near a float boundary: %f", worst);

    // 4. The LFO view reads the same waves
    for (uint8_t t = 0; t < kLfoWaves; t++) {
        const LvLfoWave w{sine, t};
        bool same = true;
        for (int c = 0; c < 100; c++) {
            const float frac = static_cast<float>(c) / 100.0f;
            const uint32_t i = static_cast<uint32_t>(frac * 3200.0f) % 3200u;
            same = same && (lvTableAt(w, kLfoWaveSize, frac) == lfoWave(sine, t, static_cast<uint16_t>(i)));
        }
        CHECK(same, "the view reads wave %u", t);
    }
    CHECK(lvTableAt(LvLfoWave{nullptr, 0}, kLfoWaveSize, 0.3f) == 0.5f, "no table: the middle");

    std::printf("test_lfowave: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
