// Host-side tests for the small DSP functions (DspMath.h): the soft clip, the NaN test, the bit depth
// reduction, the wavefolder and the overdrive curve.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "DspMath.h"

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

int main() {
    // Soft knee: identity up to 2/3, never above 1, continuous, monotonic, odd.
    float prev = -2.0f;
    float worstStep = 0.0f, peak = 0.0f;
    for (float x = -3.0f; x <= 3.0f; x += 0.0005f) {
        const float y = softKneeClip(x);
        peak = std::fmax(peak, std::fabs(y));
        CHECK(y >= prev - 1e-6f, "monotonic at %f", x);
        if (x > -3.0f) worstStep = std::fmax(worstStep, std::fabs(y - prev));
        prev = y;
        CHECK(std::fabs(softKneeClip(-x) + y) < 1e-6f, "odd at %f", x);
        if (std::fabs(x) <= 0.6666f) CHECK(y == x, "identity at %f", x);
    }
    CHECK(peak <= 1.0f + 1e-6f, "never over full scale: %f", peak);
    CHECK(worstStep < 0.001f, "no step: %f", worstStep);
    CHECK(std::fabs(softKneeClip(1.1666f) - 1.0f) < 1e-3f && softKneeClip(1.1668f) == 1.0f && softKneeClip(5.0f) == 1.0f && softKneeClip(-5.0f) == -1.0f, "reaches 1.0 at the end of the knee");
    CHECK(std::fabs(softKneeClip(1.0f) - 0.9506f) < 1e-3f, "value at 1.0: %f", softKneeClip(1.0f));

    // NaN and infinity are caught in the bits.
    CHECK(finiteOrZero(0.5f) == 0.5f && finiteOrZero(-1e30f) == -1e30f && finiteOrZero(0.0f) == 0.0f, "finite values pass");
    uint32_t bits = 0x7FC00000u;
    float nanValue;
    std::memcpy(&nanValue, &bits, 4);
    bits = 0x7F800000u;
    float infValue;
    std::memcpy(&infValue, &bits, 4);
    bits = 0xFF800000u;
    float negInf;
    std::memcpy(&negInf, &bits, 4);
    CHECK(finiteOrZero(nanValue) == 0.0f && finiteOrZero(infValue) == 0.0f && finiteOrZero(negInf) == 0.0f, "NaN and infinities become zero");
    CHECK(!isFiniteBits(nanValue) && !isFiniteBits(infValue) && !isFiniteBits(negInf) && isFiniteBits(0.0f) && isFiniteBits(-3.5f) && isFiniteBits(1e38f) && isFiniteBits(1e-45f), "isFiniteBits");
    // Out-of-range input stays inside [-1, 1] (a generator layer's bit depth reduction relies on it: a hand-made
    // copy of the old truncating code turned 1.3 into -0.75 and cast a negative float to an unsigned integer).
    for (uint32_t keep : {4u, 8u, 16u, 24u}) {
        const uint32_t m = (0x00FFFFFFu << (24 - keep)) & 0x00FFFFFFu;
        const float top = 1.0f - 2.0f / static_cast<float>(1u << keep);  // the highest level this many bits can hold
        CHECK(quantize24(1.3f, m) > top - 0.001f && quantize24(1.3f, m) <= 1.0f && quantize24(-1.7f, m) < -0.999f && quantize24(-1.7f, m) >= -1.0f, "%u bits: out-of-range input is clamped (%f, %f)", keep, quantize24(1.3f, m), quantize24(-1.7f, m));
    }

    // Bit depth reduction.
    CHECK(std::fabs(quantize24(0.0f, 0x00FFFFFFu)) < 1e-6f, "full resolution: silence");
    for (uint32_t bitsKept = 1; bitsKept <= 24; bitsKept++) {
        const uint32_t mask = (0x00FFFFFFu << (24 - bitsKept)) & 0x00FFFFFFu;
        CHECK(std::fabs(quantize24(0.0f, mask)) < 1e-6f, "silence stays silence at %u bits: %f", bitsKept, quantize24(0.0f, mask));
        const float tiny = quantize24(1e-4f, mask);
        CHECK(std::fabs(tiny) < 0.5f || bitsKept < 3, "tiny stays small at %u bits", bitsKept);
    }
    {
        const uint32_t mask = 0x00F00000u;  // 4 bits
        CHECK(std::fabs(quantize24(0.0f, mask)) < 1e-6f && std::fabs(quantize24(0.05f, mask)) < 1e-6f && std::fabs(quantize24(-0.05f, mask)) < 1e-6f, "a small signal of either sign rounds to 0, not to a step below");
        CHECK(std::fabs(quantize24(0.5f, mask) - 0.5f) < 0.07f, "0.5 within half a step: %f", quantize24(0.5f, mask));
        CHECK(quantize24(2.0f, mask) <= 1.0f && quantize24(-2.0f, mask) >= -1.0f, "clamped");
        float worst = 0;
        for (float x = -0.9f; x <= 0.9f; x += 0.001f) worst = std::fmax(worst, std::fabs(quantize24(x, mask) - x));
        CHECK(worst <= 0.0626f, "error within half a 4-bit step (0.0625): %f", worst);
    }
    {
        float worst = 0;
        for (float x = -1.0f; x <= 1.0f; x += 0.0007f) worst = std::fmax(worst, std::fabs(quantize24(x, 0x00FFFFFFu) - x));
        CHECK(worst < 2e-7f * 4, "full resolution is transparent: %g", worst);
    }

    // Wavefolder: equals the reflecting loop inside a few widths, stays inside the limits, takes any input.
    std::srand(3);
    for (int i = 0; i < 20000; i++) {
        const float lo = -0.01f - 0.99f * (std::rand() % 1000) / 1000.0f;
        const float hi = 0.01f + 0.99f * (std::rand() % 1000) / 1000.0f;
        const float x = (std::rand() % 4000 - 2000) / 500.0f;
        float ref = x;
        for (int guard = 0; (ref > hi || ref < lo) && guard < 1000; guard++) {
            if (ref > hi) ref = hi - (ref - hi);
            if (ref < lo) ref = lo - (ref - lo);
        }
        const float y = foldSignal(x, lo, hi);
        CHECK(std::fabs(y - ref) < 1e-4f, "fold %f in [%f, %f]: %f vs %f", x, lo, hi, y, ref);
        CHECK(y >= lo - 1e-5f && y <= hi + 1e-5f, "inside the limits");
    }
    CHECK(foldSignal(0.3f, -0.5f, 0.5f) == 0.3f, "in range is untouched");
    CHECK(std::isfinite(foldSignal(1e30f, -0.5f, 0.5f)) && std::fabs(foldSignal(1e30f, -0.5f, 0.5f)) <= 0.5f, "a huge value is folded in constant time");
    CHECK(foldSignal(infValue, -0.5f, 0.5f) <= 0.5f, "an infinity cannot hang it");
    CHECK(foldSignal(3.0f, 0.5f, 0.5f) == 0.5f, "no width: the limit");

    // Overdrive curve: continuous, odd, and equal to the old curve at threshold 1.
    for (float thr : {0.0631f, 0.1f, 0.25f, 0.5f, 0.7943f, 1.0f}) {
        const float below = overdriveShape(thr * 0.99999f, thr), above = overdriveShape(thr * 1.00001f, thr);
        CHECK(std::fabs(below - above) < 1e-4f * thr + 1e-6f, "continuous at the threshold %f: %f %f", thr, below, above);
        CHECK(std::fabs(overdriveShape(-0.3f * thr, thr) + overdriveShape(0.3f * thr, thr)) < 1e-6f, "odd");
        CHECK(std::fabs(overdriveShape(10.0f, thr) - 0.66666667f * thr) < 1e-6f, "plateau");
    }
    for (float x = -1.0f; x <= 1.0f; x += 0.01f) CHECK(std::fabs(overdriveShape(x, 1.0f) - (x - x * x * x / 3.0f)) < 1e-6f, "the old curve at threshold 1");
    CHECK(std::fabs(overdriveShape(0.01f, 0.5f) - 0.01f) < 1e-4f, "unity slope for small signals");

    // wrapRange: constant time, never outside [0, size), a value already inside is untouched.
    for (float size : {1.0f, 3200.0f, 96000.0f}) {
        for (float x : {0.0f, 0.25f * size, 0.999f * size, size, 1.0001f * size, 2.5f * size, -0.25f * size, -1e-9f, -size, -7.3f * size, 1e30f, -1e30f, 3.4e38f}) {
            const float y = wrapRange(x, size);
            CHECK(y >= 0.0f && y < size, "wrapRange(%g, %g) = %g is inside", x, size, y);
        }
        CHECK(wrapRange(0.3f * size, size) == 0.3f * size && wrapRange(0.0f, size) == 0.0f, "inside: untouched");
        CHECK(std::fabs(wrapRange(1.25f * size, size) - 0.25f * size) < 1e-3f * size && std::fabs(wrapRange(-0.25f * size, size) - 0.75f * size) < 1e-3f * size, "the loops' results");
        CHECK(wrapRange(infValue, size) == 0.0f && wrapRange(-infValue, size) == 0.0f && wrapRange(nanValue, size) == 0.0f, "inf and NaN give 0, they cannot hang");
    }
    {   // the same as the old loops over the ordinary range (a delay line's read position, a phase)
        for (float x = -3.0f; x < 3.0f; x += 0.0137f) {
            float loop = x;
            while (loop >= 1.0f) loop -= 1.0f;
            while (loop < 0.0f) loop += 1.0f;
            if (loop >= 1.0f) continue;  // the edge the loops got wrong
            CHECK(std::fabs(wrapRange(x, 1.0f) - loop) < 1e-5f, "the same as the loops at %f: %f vs %f", x, wrapRange(x, 1.0f), loop);
        }
        // sinFast's table index: phase * 1024 never reaches 1024 for any wrapped phase
        for (float x : {-1e-9f, -1e-12f, -1e-30f, 0.9999999f, 1.0f, 2.0f, -1.0f, 123456.789f}) CHECK(static_cast<int>(wrapRange(x, 1.0f) * 1024.0f) < 1024, "table index for %g", x);
    }
    // historySanitize: bad values are cleared, good ones left alone.
    {
        float h[8] = {0.1f, -0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f};
        CHECK(!historySanitize(h, 8) && h[0] == 0.1f && h[7] == 0.8f, "good history stays");
        h[5] = nanValue;
        CHECK(historySanitize(h, 8), "NaN found");
        bool allZero = true;
        for (float v : h) allZero = allZero && (v == 0.0f);
        CHECK(allZero, "all cleared");
        float g[4] = {1.0f, 2.0f, infValue, 4.0f};
        CHECK(historySanitize(g, 4) && g[0] == 0.0f && g[3] == 0.0f, "infinity found, four values");
        float k[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        k[4] = -infValue;
        CHECK(historySanitize(k, 4) == false && k[4] == -infValue, "only the first n values are looked at");
    }

    // fastLog2 and fastExp2 (V1.26, the compressor and the transient shaper): exact at the powers of two, and within 1.3e-4
    // (log2) and 4e-6 relative (exp2) everywhere: 0.0008 dB and 0.00003 dB, far under what anyone hears in a gain.
    {
        double worstL = 0, worstE = 0;
        for (double x = 1e-7; x < 1e6; x *= 1.0007) worstL = std::fmax(worstL, std::fabs(static_cast<double>(fastLog2(static_cast<float>(x))) - std::log2(static_cast<double>(static_cast<float>(x)))));
        for (double x = -40.0; x < 40.0; x += 0.00037) {
            const double want = std::exp2(static_cast<double>(static_cast<float>(x)));
            worstE = std::fmax(worstE, std::fabs(static_cast<double>(fastExp2(static_cast<float>(x))) - want) / want);
        }
        std::printf("   fastLog2 off by %.2e at worst, fastExp2 by %.2e (relative)\n", worstL, worstE);
        CHECK(worstL < 1.3e-4 && worstE < 4e-6, "fast log2 and exp2 accurate: %.2e %.2e", worstL, worstE);
        bool exact = true;
        for (int k = -20; k <= 20; k++) exact = exact && fastLog2(std::ldexp(1.0f, k)) == static_cast<float>(k) && fastExp2(static_cast<float>(k)) == std::ldexp(1.0f, k);
        CHECK(exact, "exact at the powers of two");
        float prev = fastLog2(1e-6f);
        bool mono = true;
        for (float x = 1e-6f; x < 100.0f; x *= 1.001f) {
            const float y = fastLog2(x);
            mono = mono && (y >= prev);
            prev = y;
        }
        CHECK(mono, "fastLog2 never goes down");
        CHECK(fastExp2(-1000.0f) > 0.0f && fastExp2(-1000.0f) < 1e-37f && std::isfinite(fastExp2(1000.0f)), "fastExp2 stays finite and positive far out");
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
