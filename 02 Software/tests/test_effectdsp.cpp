// Host-side tests for the effects' sound-quality pieces (EffectDsp.h, V1.26): the cubic read of the CHORUS and the FLANGER, the
// CHORUS's sine sweep, and the anti-aliasing of the OVERDRIVE's and the DISTORTION's curves.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "EffectDsp.h"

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

static const double kPi = 3.14159265358979323846;

// The mean of a curve between two inputs, in double: (F(b) - F(a)) / (b - a), or the curve itself when they are the same.
static double odF(double x_, double t_) {
    const double u = x_ / t_, a = std::fabs(u);
    if (a > 1.0) return t_ * t_ * (5.0 / 12.0 + 2.0 / 3.0 * (a - 1.0));
    return t_ * t_ * (u * u / 2.0 - u * u * u * u / 12.0);
}
static double odMean(double a_, double b_, double t_) {
    if (std::fabs(b_ - a_) < 1e-9) return overdriveShape(static_cast<float>(a_), static_cast<float>(t_));
    return (odF(b_, t_) - odF(a_, t_)) / (b_ - a_);
}
static double atanFd(double d_) { return d_ * std::atan(d_) - 0.5 * std::log(1.0 + d_ * d_); }
static double atanMean(double a_, double b_) {
    if (std::fabs(b_ - a_) < 1e-9) return std::atan(a_);
    return (atanFd(b_) - atanFd(a_)) / (b_ - a_);
}
static const float kFs = 44100.0f;

static float readLinear(const float* buf_, int32_t size_, float pos_) {
    const int32_t a = static_cast<int32_t>(pos_);
    const int32_t b = (a + 1 >= size_) ? 0 : a + 1;
    const float f = pos_ - static_cast<float>(a);
    return buf_[a] + f * (buf_[b] - buf_[a]);
}

// The level of the 1..5th harmonics of bin k0 against everything else (what folded back from above the band), in dB, from a
// Hann-windowed DFT of n samples (k0 whole, so each harmonic stays within one bin of its place).
static double aliasRatioDb(const std::vector<float>& y_, int k0_) {
    const int n = static_cast<int>(y_.size());
    double harm = 0.0, rest = 0.0;
    for (int k = 1; k < n / 2; k++) {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; i++) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * i / n);
            re += w * y_[i] * std::cos(2.0 * kPi * k * i / n);
            im -= w * y_[i] * std::sin(2.0 * kPi * k * i / n);
        }
        const double p = re * re + im * im;
        bool isHarm = false;
        for (int h = 1; h * k0_ < n / 2 + 2; h++) {
            if (std::abs(k - h * k0_) <= 1) isHarm = true;
        }
        (isHarm ? harm : rest) += p;
    }
    return 10.0 * std::log10(rest / harm);
}

int main() {
    // --- fxReadCubic ---
    {
        const int32_t n = 400;
        std::vector<float> buf(n);
        for (int32_t i = 0; i < n; i++) buf[i] = static_cast<float>(i % 7) - 3.0f + 0.25f * static_cast<float>(i % 3);
        bool exact = true;
        for (int32_t i = 0; i < n; i++) exact = exact && (fxReadCubic(buf.data(), n, static_cast<float>(i)) == buf[i]);
        CHECK(exact, "a whole position gives that sample");

        // A sine that fills the buffer a whole number of times, so it runs on across the wrap: the read between samples against
        // the sine itself, cubic and linear, at 2 kHz (a chorus's highs) and 10 kHz.
        for (int cycles : {18, 91}) {
            const double hz = cycles * kFs / n;
            for (int32_t i = 0; i < n; i++) buf[i] = static_cast<float>(std::sin(2.0 * kPi * cycles * i / n));
            double worstC = 0.0, worstL = 0.0;
            for (int32_t step = 0; step < n * 16; step++) {
                const float pos = static_cast<float>(step) / 16.0f;
                const double want = std::sin(2.0 * kPi * cycles * pos / n);
                worstC = std::fmax(worstC, std::fabs(fxReadCubic(buf.data(), n, pos) - want));
                worstL = std::fmax(worstL, std::fabs(readLinear(buf.data(), n, pos) - want));
            }
            std::printf("  read at %.0f Hz: worst error cubic %.4f, linear %.4f\n", hz, worstC, worstL);
            CHECK(worstC < 0.5 * worstL, "cubic better than linear at %.0f Hz: %f vs %f", hz, worstC, worstL);
            if (cycles == 18) CHECK(worstC < 0.002, "cubic at %.0f Hz: %f", hz, worstC);
        }
        // The level of a 10 kHz sine read half-way between samples (where the linear read loses most)
        {
            const int cycles = 91;
            for (int32_t i = 0; i < n; i++) buf[i] = static_cast<float>(std::sin(2.0 * kPi * cycles * i / n));
            double pc = 0.0, pl = 0.0;
            for (int32_t i = 0; i < n; i++) {
                const float c = fxReadCubic(buf.data(), n, i + 0.5f), l = readLinear(buf.data(), n, i + 0.5f);
                pc += c * c;
                pl += l * l;
            }
            const double dbC = 10.0 * std::log10(pc / (n * 0.5)), dbL = 10.0 * std::log10(pl / (n * 0.5));
            std::printf("  10 kHz at half a sample: cubic %.2f dB, linear %.2f dB\n", dbC, dbL);
            CHECK(dbC > -1.0 && dbL < -2.0, "cubic keeps the highs: %f, linear %f", dbC, dbL);
        }
        // Just below the end of the buffer: the four samples wrap to the start
        for (int32_t i = 0; i < n; i++) buf[i] = static_cast<float>(i);
        const float r = fxReadCubic(buf.data(), n, n - 2 + 0.5f);  // between n-2 and n-1, with n-3 and 0 (= n) around
        CHECK(std::isfinite(r), "finite at the wrap");
        CHECK(std::fabs(fxReadCubic(buf.data(), n, n - 1.0f) - (n - 1)) < 1e-4f, "the last sample");
    }

    // --- fxSineShift ---
    {
        auto sin01 = [](float p_) { return static_cast<float>(std::sin(2.0 * kPi * p_)); };
        // The chorus at 25 ms, depth 100 %, 1 Hz: the triangle's settings (Global.h Chorus::update)
        const float lag = 0.025f * kFs, shiftMax = lag - 3.0f, shiftMin = -shiftMax;
        for (float rate : {0.1f, 1.0f, 9.0f}) {
            const float inc = ((shiftMax - shiftMin) * rate * 2.0f) / kFs;
            float phase = 0.0f, lo = 1e9f, hi = -1e9f, prev = 0.0f, worstStep = 0.0f;
            int ups = 0;
            const int samples = static_cast<int>(10.0f * kFs / rate);
            float last = fxSineShift(phase, shiftMin, shiftMax, inc, sin01);
            for (int i = 0; i < samples; i++) {
                const float s = fxSineShift(phase, shiftMin, shiftMax, inc, sin01);
                lo = std::fmin(lo, s);
                hi = std::fmax(hi, s);
                if (i > 0) worstStep = std::fmax(worstStep, std::fabs(s - prev));
                if (last < 0.0f && s >= 0.0f) ups++;
                last = s;
                prev = s;
            }
            CHECK(lo >= shiftMin - 1e-3f && hi <= shiftMax + 1e-3f, "within the range at %.1f Hz: %f..%f", rate, lo, hi);
            CHECK(lo < shiftMin + 0.01f * shiftMax && hi > shiftMax * 0.99f, "reaches both ends at %.1f Hz: %f..%f", rate, lo, hi);
            CHECK(ups >= 9 && ups <= 11, "the triangle's period at %.1f Hz: %d cycles in 10", rate, ups);
            // The sine's steepest step (pi/2 of the triangle's), and no turn that jumps
            CHECK(worstStep <= 1.5708f * inc * 1.01f + 1e-3f, "smooth at %.1f Hz: step %f, triangle %f", rate, worstStep, inc);
        }
        float phase = std::nanf("");
        const float s = fxSineShift(phase, -10.0f, 10.0f, 0.01f, sin01);
        CHECK(std::isfinite(s) && phase >= 0.0f && phase < 1.0f, "a NaN phase starts the cycle again: %f", s);
        phase = 0.3f;
        CHECK(fxSineShift(phase, 5.0f, 5.0f, 0.01f, sin01) == 5.0f, "no range: the minimum");
    }

    // --- FxAdaa, the OVERDRIVE ---
    {
        for (float t : {0.1f, 0.5f, 1.0f}) {
            // A constant input gives the curve
            FxAdaa s;
            float y = 0.0f;
            for (int i = 0; i < 4; i++) y = fxOverdriveAdaa(s, 0.7f * t, t);
            CHECK(std::fabs(y - overdriveShape(0.7f * t, t)) < 1e-5f * t, "constant input at t %.1f: %f", t, y);
            // A slow sine through the knee: the curve at the middle of the last two inputs (the half sample the method delays)
            s.reset();
            double worst = 0.0;
            float x1 = 0.0f;
            for (int i = 0; i < 4410; i++) {
                const float x = 2.5f * t * static_cast<float>(std::sin(2.0 * kPi * 50.0 * i / kFs));
                const float out = fxOverdriveAdaa(s, x, t);
                worst = std::fmax(worst, std::fabs(out - overdriveShape(0.5f * (x + x1), t)));
                x1 = x;
            }
            CHECK(worst < 2e-4 * t, "slow sine at t %.1f: off the curve by %f", t, worst);
            // A fast, loud sine: the exact mean between the inputs (in double), through both of the method's branches
            s.reset();
            worst = 0.0;
            x1 = 0.0f;
            for (int i = 0; i < 4410; i++) {
                const float x = 30.0f * t * static_cast<float>(std::sin(2.0 * kPi * 3900.0 * i / kFs + 0.1));
                const float out = fxOverdriveAdaa(s, x, t);
                if (i > 0) worst = std::fmax(worst, std::fabs(out - odMean(x1, x, t)));
                x1 = x;
            }
            CHECK(worst < 1e-3 * t, "fast sine at t %.1f: off the exact mean by %f", t, worst);
            // Odd: the curve and its mean
            FxAdaa a, b;
            float wa = 0.0f, wb = 0.0f;
            for (float x : {0.1f, 0.4f, 1.3f, 0.2f}) {
                wa = fxOverdriveAdaa(a, x * t, t);
                wb = fxOverdriveAdaa(b, -x * t, t);
            }
            CHECK(std::fabs(wa + wb) < 1e-5f * t, "odd at t %.1f", t);
        }
        // What folds back: a 3.9 kHz sine driven far into the curve (gain 30), plain against the mean
        const int n = 4096, k0 = 363;
        std::vector<float> plain(n), adaa(n);
        FxAdaa s;
        for (int i = -64; i < n; i++) {
            const float x = 30.0f * 0.5f * static_cast<float>(std::sin(2.0 * kPi * k0 * i / n));
            const float a = fxOverdriveAdaa(s, x, 0.5f);
            if (i >= 0) {
                plain[i] = overdriveShape(x, 0.5f);
                adaa[i] = a;
            }
        }
        const double rp = aliasRatioDb(plain, k0), ra = aliasRatioDb(adaa, k0);
        std::printf("  OVERDRIVE 3.9 kHz, drive 30: folded back %.1f dB plain, %.1f dB with the mean\n", rp, ra);
        CHECK(ra < rp - 8.0, "the mean folds back less: %f vs %f", ra, rp);
        // Never anything but a number
        FxAdaa z;
        bool fin = true;
        for (float x : {1e30f, -1e30f, INFINITY, 0.0f, std::nanf(""), 0.3f, -INFINITY, 0.25f, 0.2f}) {
            fin = fin && std::isfinite(fxOverdriveAdaa(z, x, 0.5f));
        }
        CHECK(fin, "finite for huge, infinite and NaN inputs");
        CHECK(std::fabs(fxOverdriveAdaa(z, 0.2f, 0.5f) - overdriveShape(0.2f, 0.5f)) < 1e-4f, "and back on the curve after");
        FxAdaa tiny;
        CHECK(std::isfinite(fxOverdriveAdaa(tiny, 0.3f, 0.0f)), "a zero threshold");
    }

    // --- FxAdaa, the DISTORTION ---
    {
        FxAdaa s;
        float y = 0.0f;
        for (int i = 0; i < 4; i++) y = fxAtanAdaa(s, 3.0f);
        CHECK(std::fabs(y - std::atan(3.0f)) < 1e-5f, "constant input: %f", y);
        for (float amp : {0.5f, 5.0f, 200.0f}) {
            s.reset();
            double worst = 0.0;
            float x1 = 0.0f;
            for (int i = 0; i < 4410; i++) {
                const float x = amp * static_cast<float>(std::sin(2.0 * kPi * 50.0 * i / kFs)) + 0.3f;
                const float out = fxAtanAdaa(s, x);
                if (i > 0) worst = std::fmax(worst, std::fabs(out - atanMean(x1, x)));
                x1 = x;
            }
            CHECK(worst < 1e-3, "sine of %.1f: off the exact mean by %f", amp, worst);
        }
        const int n = 4096, k0 = 363;
        std::vector<float> plain(n), adaa(n);
        for (int i = -64; i < n; i++) {
            const float d = 40.0f * static_cast<float>(std::sin(2.0 * kPi * k0 * i / n)) + 6.0f;  // drive and bias (asymmetry)
            const float a = fxAtanAdaa(s, d);
            if (i >= 0) {
                plain[i] = std::atan(d);
                adaa[i] = a;
            }
        }
        const double rp = aliasRatioDb(plain, k0), ra = aliasRatioDb(adaa, k0);
        std::printf("  DISTORTION 3.9 kHz, drive 40: folded back %.1f dB plain, %.1f dB with the mean\n", rp, ra);
        CHECK(ra < rp - 5.0, "the mean folds back less: %f vs %f", ra, rp);
        FxAdaa z;
        bool fin = true;
        for (float x : {1e30f, -1e30f, INFINITY, 0.0f, std::nanf(""), 0.3f, -INFINITY, 0.25f, 0.2f}) fin = fin && std::isfinite(fxAtanAdaa(z, x));
        CHECK(fin, "finite for huge, infinite and NaN inputs");
        CHECK(std::fabs(fxAtanAdaa(z, 0.2f) - std::atan(0.2f)) < 1e-4f, "and back on the curve after");
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
