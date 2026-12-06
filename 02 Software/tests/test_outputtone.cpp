// Host-side tests for OUT TONE and IN TONE (OutputTone.h, V1.23): at their first value both are the filters that ran before
// (the master's 12 dB low-pass at 8.5 kHz, the line-in's one-pole at 8 kHz); every value has the response it names; OFF passes
// the samples untouched; a change of the value or OFF <-> on makes no click.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

#include "OutputTone.h"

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
static const double kPi = 3.141592653589793;

// The bilinear 12 dB low-pass prewarped at fc_ (Q 0.707): the RBJ biquad the master ran until V1.22, exactly.
static double lpExact(double f_, double fc_) {
    const double w = std::tan(kPi * f_ / kRate) / std::tan(kPi * fc_ / kRate);
    const double q = 0.70710678;
    return 1.0 / std::sqrt((1.0 - w * w) * (1.0 - w * w) + (w / q) * (w / q));
}

// The one-pole y += a (x - y) at frequency f_.
static double onePoleExact(double f_, double a_) {
    const double b = 1.0 - a_, w = 2.0 * kPi * f_ / kRate;
    return a_ / std::sqrt(1.0 - 2.0 * b * std::cos(w) + b * b);
}

static double amplitude(const std::vector<float>& y_, double f_) {
    double c = 0, s = 0;
    for (size_t i = 0; i < y_.size(); i++) {
        const double ph = 2.0 * kPi * f_ * static_cast<double>(i) / kRate;
        c += y_[i] * std::cos(ph), s += y_[i] * std::sin(ph);
    }
    return 2.0 * std::sqrt(c * c + s * s) / static_cast<double>(y_.size());
}

// The click in a signal: the peak of what lies above 10 kHz (two 12 dB high-passes in double), from sample from_ on.
static double clickPeak(const std::vector<float>& y_, size_t from_) {
    const double w0 = 2.0 * kPi * 10000.0 / kRate, alpha = std::sin(w0) / (2.0 * 0.70710678), cw = std::cos(w0);
    const double a0 = 1.0 + alpha;
    const double b0 = (1.0 + cw) / 2.0 / a0, b1 = -(1.0 + cw) / a0, b2 = b0, a1 = -2.0 * cw / a0, a2 = (1.0 - alpha) / a0;
    double x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0}, peak = 0.0;
    for (size_t i = 0; i < y_.size(); i++) {
        double v = y_[i];
        for (int s = 0; s < 2; s++) {
            const double o = b0 * v + b1 * x1[s] + b2 * x2[s] - a1 * y1[s] - a2 * y2[s];
            x2[s] = x1[s], x1[s] = v, y2[s] = y1[s], y1[s] = o;
            v = o;
        }
        if (i >= from_) peak = std::fmax(peak, std::fabs(v));
    }
    return peak;
}

static float sine(double f_, int n_, double amp_ = 0.5) { return static_cast<float>(amp_ * std::sin(2.0 * kPi * f_ * n_ / kRate)); }

int main() {
    float l[kN], r[kN];

    // 1. OUT TONE at rest: every value against the exact 12 dB low-pass, both channels the same
    double worst = 0.0;
    for (uint8_t v = 0; v < kToneOff; v++) {
        for (double f : {441.0, 2205.0, 4410.0, 8820.0, 11025.0, 14700.0, 17640.0}) {
            GlidePass t;
            outToneInit(t, kRate, kN);
            std::vector<float> yl, yr;
            for (int b = 0; b < 2000; b++) {
                for (int i = 0; i < kN; i++) l[i] = r[i] = sine(f, b * kN + i);
                outToneRun(t, v, l, r, kN);
                if (b >= 2000 - 1378) yl.insert(yl.end(), l, l + kN), yr.insert(yr.end(), r, r + kN);
            }
            const double got = amplitude(yl, f) / 0.5, want = lpExact(f, kOutToneHz[v]);
            const double errDb = std::fabs(20.0 * std::log10(got / want));
            worst = std::fmax(worst, errDb);
            CHECK(errDb < 0.01, "OUT TONE %.0f Hz at %.0f Hz: %f against %f", kOutToneHz[v], f, got, want);
            CHECK(yl == yr, "both channels alike");
        }
    }
    std::printf("   OUT TONE at rest: largest difference from the exact 12 dB low-pass %.4f dB\n", worst);

    // 2. OUT TONE: the first value is the old filter (the V1.22 biquad at 8.5 kHz, computed in double) on noise
    {
        GlidePass t;
        outToneInit(t, kRate, kN);
        const double w0 = 2.0 * kPi * 8500.0 / kRate, alpha = std::sin(w0) / (2.0 * 0.707), cw = std::cos(w0), a0 = 1.0 + alpha;
        const double b0 = (1.0 - cw) / 2.0 / a0, b1 = (1.0 - cw) / a0, b2 = b0, a1 = -2.0 * cw / a0, a2 = (1.0 - alpha) / a0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, diff = 0.0, peak = 0.0;
        std::mt19937 rng(7);
        std::uniform_real_distribution<float> u(-0.5f, 0.5f);
        for (int b = 0; b < 2000; b++) {
            for (int i = 0; i < kN; i++) l[i] = u(rng);
            float ref[kN];
            for (int i = 0; i < kN; i++) {
                const double o = b0 * l[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1, x1 = l[i], y2 = y1, y1 = o;
                ref[i] = static_cast<float>(o);
            }
            outToneRun(t, kOutToneDefault, l, nullptr, kN);
            for (int i = 0; i < kN; i++) diff = std::fmax(diff, std::fabs(l[i] - ref[i])), peak = std::fmax(peak, std::fabs(ref[i]));
        }
        std::printf("   OUT TONE 8.5 kHz against the V1.22 filter on noise: largest difference %.2e (peak %.2f)\n", diff, peak);
        CHECK(diff < 1e-3 * peak, "the default OUT TONE is the old filter: %e", diff);
    }

    // 3. OUT TONE OFF passes untouched once faded out, and every change is click-free (a 1 kHz sine under 8.5 kHz -> OFF -> 18 kHz -> 10 kHz)
    {
        GlidePass t;
        outToneInit(t, kRate, kN);
        std::vector<float> in, y;
        bool same = true;
        for (int b = 0; b < 2000; b++) {
            const uint8_t v = (b < 400) ? 0 : ((b < 800) ? kToneOff : ((b < 1200) ? 5 : 1));
            for (int i = 0; i < kN; i++) l[i] = sine(1000.0, b * kN + i);
            in.insert(in.end(), l, l + kN);
            float before[kN];
            for (int i = 0; i < kN; i++) before[i] = l[i];
            outToneRun(t, v, l, nullptr, kN);
            if ((b >= 430) && (b < 800)) for (int i = 0; i < kN; i++) same = same && (l[i] == before[i]);
            y.insert(y.end(), l, l + kN);
        }
        CHECK(same, "OFF passes the samples untouched");
        const double c = clickPeak(y, 300 * kN), base = clickPeak(in, 300 * kN);
        std::printf("   OUT TONE 8.5 kHz -> OFF -> 18 -> 10 kHz under a 1 kHz sine: above 10 kHz %.2e (the sine alone %.2e)\n", c, base);
        CHECK(c < 1e-4, "OUT TONE changes make no click (-74 dB under the sine): %e", c);
    }

    // 4. IN TONE: the first value is the old one-pole (0.643923), every value is -3 dB where it says
    {
        const float a8 = onePoleCoef(8000.0f, kRate);
        CHECK(std::fabs(a8 - 0.643923f) < 1e-4f, "8 kHz is the old coefficient: %f", a8);
        for (uint8_t v = 0; v < kToneOff; v++) {
            const float a = onePoleCoef(kInToneHz[v], kRate);
            const double g = onePoleExact(kInToneHz[v], a);
            CHECK(std::fabs(20.0 * std::log10(g) + 3.0103) < 0.01, "IN TONE %.0f Hz: %.3f dB there", kInToneHz[v], 20.0 * std::log10(g));
        }
        // on noise, against the V1.22 code (y += 0.643923 (x - y))
        OnePoleTone t;
        onePoleToneInit(t, kRate, kN);
        std::mt19937 rng(3);
        std::uniform_real_distribution<float> u(-0.5f, 0.5f);
        float old = 0.0f, diff = 0.0f;
        for (int b = 0; b < 2000; b++) {
            float ref[kN];
            for (int i = 0; i < kN; i++) {
                l[i] = u(rng);
                old += 0.643923f * (l[i] - old);
                ref[i] = old;
            }
            onePoleToneRun(t, kInToneDefault, l, kN);
            for (int i = 0; i < kN; i++) diff = std::fmax(diff, std::fabs(l[i] - ref[i]));
        }
        std::printf("   IN TONE 8 kHz against the V1.22 one-pole on noise: largest difference %.2e\n", diff);
        CHECK(diff < 1e-4f, "the default IN TONE is the old filter: %e", diff);
    }

    // 5. IN TONE: OFF passes untouched, changes are click-free
    {
        OnePoleTone t;
        onePoleToneInit(t, kRate, kN);
        std::vector<float> in, y;
        bool same = true;
        for (int b = 0; b < 2000; b++) {
            const uint8_t v = (b < 400) ? 0 : ((b < 800) ? kToneOff : ((b < 1200) ? 5 : 1));
            for (int i = 0; i < kN; i++) l[i] = sine(1000.0, b * kN + i);
            in.insert(in.end(), l, l + kN);
            float before[kN];
            for (int i = 0; i < kN; i++) before[i] = l[i];
            onePoleToneRun(t, v, l, kN);
            if ((b >= 430) && (b < 800)) for (int i = 0; i < kN; i++) same = same && (l[i] == before[i]);
            y.insert(y.end(), l, l + kN);
        }
        CHECK(same, "IN TONE OFF passes the samples untouched");
        const double c = clickPeak(y, 300 * kN);
        std::printf("   IN TONE 8 kHz -> OFF -> 18 -> 10 kHz under a 1 kHz sine: above 10 kHz %.2e\n", c);
        CHECK(c < 1e-4, "IN TONE changes make no click: %e", c);
    }

    // 6. The names: ten characters, a value out of range is the default
    for (uint8_t v = 0; v < kToneSettings; v++) {
        CHECK(std::char_traits<char>::length(kOutToneName[v]) == 10 && std::char_traits<char>::length(kInToneName[v]) == 10, "names of ten characters");
    }
    CHECK(toneSetting(200) == 0, "a value out of range is the default");

    std::printf("test_outputtone: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
