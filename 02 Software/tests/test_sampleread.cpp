// Host-side test of the sample read (SampleRead.h, V1.24): the windowed-sinc table, the frames themselves at x 1, the
// band-limited read up to x 4 (aliasing against the V1.23 straight-line read, the pass band), images when pitched down,
// stereo, the sample's edges (no read outside it, a constant stays constant) and the double read position on a long sample.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "SampleRead.h"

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

static const double kRate = 44100.0, kPi = 3.141592653589793;
static SincTable gTab;

static std::vector<float> sineSource(double f_, size_t n_, double amp_ = 0.9) {
    std::vector<float> v(n_);
    for (size_t i = 0; i < n_; i++) v[i] = static_cast<float>(amp_ * std::sin(2.0 * kPi * f_ * static_cast<double>(i) / kRate));
    return v;
}

// The V1.23 read: a straight line between two frames (the next frame read even past the end: here held).
static float linearRead(const std::vector<float>& d_, double pos_) {
    const size_t i = static_cast<size_t>(pos_);
    const float f = static_cast<float>(pos_ - static_cast<double>(i));
    const float b = (i + 1 < d_.size()) ? d_[i + 1] : d_[i];
    return d_[i] + (b - d_[i]) * f;
}

// Reads n_ output frames at rate_ from position start_; old_ the V1.23 read instead.
static std::vector<float> readAt(const std::vector<float>& d_, double rate_, double start_, size_t n_, bool old_ = false) {
    std::vector<float> y(n_);
    double pos = start_;
    float dummy = 0.0f;
    for (size_t k = 0; k < n_; k++, pos += rate_) {
        y[k] = old_ ? linearRead(d_, pos) : sampleRead(gTab, d_.data(), nullptr, static_cast<int32_t>(d_.size() - 1), pos, static_cast<float>(rate_), 0x00FFFFFFu, dummy);
    }
    return y;
}

// The amplitude of f_ Hz in y_ (whole cycles in the window: f_ a multiple of 10 Hz and 4410 samples).
static double amp(const std::vector<float>& y_, double f_) {
    double c = 0, s = 0;
    for (size_t i = 0; i < y_.size(); i++) {
        const double ph = 2.0 * kPi * f_ * static_cast<double>(i) / kRate;
        c += y_[i] * std::cos(ph), s += y_[i] * std::sin(ph);
    }
    return 2.0 * std::sqrt(c * c + s * s) / static_cast<double>(y_.size());
}

static double db(double x_) { return 20.0 * std::log10(std::fmax(x_, 1e-12)); }

int main() {
    sincTableFill(gTab);

    // 1. The kernel: 1 at the centre, 0 at every zero crossing and from the end on
    {
        bool zeros = true;
        for (int k = 1; k < kSincZeros; k++) zeros = zeros && (std::fabs(gTab.p[k * kSincRes].w) < 1e-6f);
        bool tail = true;  // zeros from the kernel's end to the table's
        for (int i = kSincLen; i < kSincTablePts; i++) tail = tail && (gTab.p[i].w == 0.0f) && (gTab.p[i].dq == 0.0f);
        CHECK(gTab.p[0].w == 1.0f && zeros && tail, "the kernel's shape");
        bool steps = true;  // a whole step (2^20 fractions) leads to the next point
        for (int i = 0; i + 1 < kSincTablePts; i++) steps = steps && (std::fabs(gTab.p[i].w + gTab.p[i].dq * 1048576.0f - gTab.p[i + 1].w) < 1e-7f);
        CHECK(steps, "the steps lead to the next point");
        // the farthest tap at any rate and fraction stays inside the table (no bound check in the read), the distances fit
        uint32_t far = 0;
        bool order = true;
        for (double rate = 0.5; rate <= 4.5; rate += 0.001) {
            for (float frac : {0.0f, 1e-7f, 0.5f, 0.9999999f}) {
                const SincGeom g = sincGeom(static_cast<float>(rate), frac);
                order = order && (g.f <= g.s) && (g.span >= 1) && (g.span <= kSincMaxSpan);
                far = std::max(far, static_cast<uint32_t>(g.span - 1) * g.s + g.f);
                far = std::max(far, static_cast<uint32_t>(g.span) * g.s - g.f);
            }
        }
        CHECK(order && ((far >> kSincFracBits) + 1 < static_cast<uint32_t>(kSincTablePts)), "the farthest tap %.1f of %d table points", far / 1048576.0, kSincTablePts);
    }
    // 2. x 1 on a frame gives the frame; at any other position a slow line comes out on the line
    {
        std::vector<float> line(400);
        for (int i = 0; i < 400; i++) line[i] = 0.01f * static_cast<float>(i) - 1.0f;
        double e = 0;
        for (double rate : {0.5, 0.9, 1.0, 1.5, 3.0}) {
            for (double p = 150.0; p < 250.0; p += 0.137) {
                float d = 0;
                e = std::fmax(e, std::fabs(sampleRead(gTab, line.data(), nullptr, 399, p, static_cast<float>(rate), 0x00FFFFFFu, d) - (0.01 * p - 1.0)));
            }
        }
        CHECK(e < 1e-4, "a line: %g", e);
        float d = 0;
        bool frames = true;
        for (int i = 0; i < 400; i++) frames = frames && (sampleRead(gTab, line.data(), nullptr, 399, i, 1.0f, 0x00FFFFFFu, d) == line[i]);
        CHECK(frames, "x 1 on a frame: the frame, bit for bit");
    }

    // 3. Pitched up: what would fold back is gone. Source sines whose read lands above the new Nyquist; the alias's level
    const struct {
        double f, rate;
    } up[] = {{15000.0, 2.0}, {8000.0, 4.0}, {20000.0, 1.5}, {12000.0, 3.0}, {6000.0, 4.0}};
    double worstNew = -999, worstOld = -999;
    for (const auto& c : up) {
        auto src = sineSource(c.f, static_cast<size_t>(4410 * c.rate) + 200);
        const double alias = std::fabs(kRate - c.f * c.rate);  // where the read lands, folded
        const auto yn = readAt(src, c.rate, 60.0, 4410), yo = readAt(src, c.rate, 60.0, 4410, true);
        const double an = db(amp(yn, alias) / 0.9), ao = db(amp(yo, alias) / 0.9);
        std::printf("   %5.0f Hz read at x %.1f folds to %5.0f Hz: %6.1f dB (V1.23: %6.1f dB)\n", c.f, c.rate, alias, an, ao);
        if (alias < 15000.0) worstNew = std::fmax(worstNew, an), worstOld = std::fmax(worstOld, ao);  // above 15 kHz: printed, not counted
    }
    CHECK(worstNew < -80.0, "every alias that lands below 15 kHz at least 80 dB down: %f", worstNew);

    // 4. The pass band: sines well inside it come out at their level (and at the right frequency)
    {
        double worst = 0;
        const struct {
            double f, rate;
        } pass[] = {{2000.0, 2.0}, {5000.0, 2.0}, {1000.0, 4.0}, {3800.0, 4.0}, {8000.0, 1.5}, {10000.0, 1.5}, {12000.0, 1.25}, {15000.0, 1.0}, {15000.0, 0.5}, {1000.0, 0.77}};
        for (const auto& c : pass) {
            auto src = sineSource(c.f, static_cast<size_t>(4410 * c.rate) + 200);
            const auto y = readAt(src, c.rate, 60.3, 4410);  // a fractional start: x 1 reads between the frames too
            const double g = db(amp(y, c.f * c.rate) / 0.9);
            worst = std::fmax(worst, std::fabs(g));
        }
        std::printf("   pass band (up to 0.7 of the lower Nyquist, 15.4 kHz): largest change %.3f dB\n", worst);
        CHECK(worst < 0.1, "the pass band is flat within 0.1 dB: %f", worst);
        // the top octave, against the V1.23 line
        for (const auto& c : {std::make_pair(12000.0, 1.5), std::make_pair(17600.0, 1.0), std::make_pair(17000.0, 0.5)}) {
            auto src = sineSource(c.first, static_cast<size_t>(4410 * c.second) + 200);
            const double out = c.first * c.second;
            const auto yn = readAt(src, c.second, 60.3, 4410), yo = readAt(src, c.second, 60.3, 4410, true);
            std::printf("   top: %5.0f Hz read at x %.1f: %6.2f dB (V1.23 %6.2f dB)\n", c.first, c.second, db(amp(yn, out) / 0.9), db(amp(yo, out) / 0.9));
            CHECK(db(amp(yn, out) / 0.9) > db(amp(yo, out) / 0.9), "keeps more of the top than V1.23");
        }
    }

    // 5. Pitched down: the images left by the interpolation, and the top kept, against the V1.23 line
    {
        const struct {
            double f, rate;
        } down[] = {{15000.0, 0.5}, {12000.0, 0.8}, {9000.0, 0.5}};  // images on whole-cycle frequencies (folded above 22.05 kHz)
        bool better = true;
        for (const auto& c : down) {
            auto src = sineSource(c.f, static_cast<size_t>(4410 * c.rate) + 200);
            const double out = c.f * c.rate, image = (kRate - c.f) * c.rate;
            const auto yn = readAt(src, c.rate, 60.0, 4410), yo = readAt(src, c.rate, 60.0, 4410, true);
            const double gn = db(amp(yn, out) / 0.9), go = db(amp(yo, out) / 0.9), in = db(amp(yn, image) / 0.9), io = db(amp(yo, image) / 0.9);
            std::printf("   %5.0f Hz read at x %.2f: the tone %5.2f dB (V1.23 %5.2f), its image at %5.0f Hz %6.1f dB (V1.23 %6.1f)\n", c.f, c.rate, gn, go, image, in, io);
            better = better && (gn >= go) && (in < -75.0);
        }
        CHECK(better, "pitched down: more of the top than V1.23, every image at least 75 dB down");
    }

    // 6. Stereo: both channels through the same taps are each channel read alone
    {
        auto l = sineSource(3000.0, 2000), r = sineSource(7000.0, 2000, 0.5);
        bool same = true;
        for (double rate : {0.7, 1.0, 1.3, 2.5, 4.0}) {
            for (double p = 30.0; p < 1900.0; p += 37.3) {
                float outR = 0, d = 0;
                const float a = sampleRead(gTab, l.data(), r.data(), 1999, p, static_cast<float>(rate), 0x00FFFFFFu, outR);
                const float b = sampleRead(gTab, l.data(), nullptr, 1999, p, static_cast<float>(rate), 0x00FFFFFFu, d);
                const float c = sampleRead(gTab, r.data(), nullptr, 1999, p, static_cast<float>(rate), 0x00FFFFFFu, d);
                same = same && (a == b) && (outR == c);
            }
        }
        CHECK(same, "stereo is two mono reads with the same taps");
    }

    // 7. The edges: a short constant sample read anywhere at any speed comes out constant (no read outside it: the
    //    address sanitizer watches the vector)
    {
        std::vector<float> c(5, 0.37f);
        double worst = 0;
        for (double rate : {0.25, 0.5, 1.0, 1.01, 2.0, 3.3, 4.0, 9.0}) {
            for (double p = -3.0; p <= 7.0; p += 0.11) {
                float d = 0;
                worst = std::fmax(worst, std::fabs(sampleRead(gTab, c.data(), nullptr, 4, p, static_cast<float>(rate), 0x00FFFFFFu, d) - 0.37f));
            }
        }
        CHECK(worst < 1e-6, "a constant stays constant up to the edges: %g", worst);
        std::vector<float> one(1, -0.5f);
        float d = 0;
        CHECK(sampleRead(gTab, one.data(), nullptr, 0, 0.0, 4.0f, 0x00FFFFFFu, d) == -0.5f, "a one-frame sample");
        float r = 1.0f;
        CHECK((sampleRead(gTab, one.data(), one.data(), -1, 0.0, 1.5f, 0x00FFFFFFu, r) == 0.0f) && (r == 0.0f), "no frames: silence, nothing read");
    }

    // 8. The read position: 30 s into a sample a double still finds the fraction (a float there resolves 1/8 of a frame)
    {
        const size_t n = 44100 * 34;
        auto src = sineSource(100.0, n, 0.9);
        double worstD = 0, worstF = 0;
        for (double p = 1323000.0; p < 1323000.0 + 4000.0; p += 1.0594630943592953) {
            float d = 0;
            const double want = 0.9 * std::sin(2.0 * kPi * 100.0 * p / kRate);
            worstD = std::fmax(worstD, std::fabs(sampleRead(gTab, src.data(), nullptr, static_cast<int32_t>(n - 1), p, 1.0594631f, 0x00FFFFFFu, d) - want));
            const double pf = static_cast<double>(static_cast<float>(p));  // where a float position would have read
            worstF = std::fmax(worstF, std::fabs(sampleRead(gTab, src.data(), nullptr, static_cast<int32_t>(n - 1), pf, 1.0594631f, 0x00FFFFFFu, d) - want));
        }
        std::printf("   30 s into a sample, a 100 Hz sine: error %.1e with a double position (a float one: %.1e)\n", worstD, worstF);
        CHECK(worstD < 1e-5 && worstF > 10.0 * worstD, "the double position is exact where a float is not: %g %g", worstD, worstF);
    }

    // 9. The one-pass read inside the sample and the general read (edges, RESOLUTION) give the same values
    {
        std::vector<float> l = sineSource(3170.0, 3000, 0.7), r = sineSource(810.0, 3000, -0.6);
        double worst = 0;
        for (double rate : {0.3, 1.0, 1.0594631, 1.7, 2.0, 3.99, 4.0}) {
            for (double p = 1000.01; p < 1040.0; p += 0.37) {  // never on a frame (x 1 there gives the frame itself)
                float a = 0, b = 0;
                const float x = sampleRead(gTab, l.data(), r.data(), 2999, p, static_cast<float>(rate), 0x00FFFFFFu, a);
                const int32_t i0 = static_cast<int32_t>(p);
                const SincGeom g = sincGeom(static_cast<float>(rate), static_cast<float>(p - i0));
                const float y = sampleReadClamped(gTab, l.data(), r.data(), 2999, i0, g, 0x00FFFFFFu, b);
                worst = std::fmax(worst, std::fmax(std::fabs(x - y), std::fabs(a - b)));
            }
        }
        CHECK(worst < 1e-6, "one pass and the general read agree: %g", worst);
    }

    // 10. RESOLUTION (bit crush) works on the frames, before the interpolation, as in V1.23
    {
        std::vector<float> s = sineSource(1000.0, 400, 0.8);
        const uint32_t mask = 0x00FF0000u;  // 8 bits
        float d = 0;
        const float a = sampleRead(gTab, s.data(), nullptr, 399, 100.0, 1.0f, mask, d);
        CHECK(a == quantize24(s[100], mask), "on a frame: the crushed frame");
        const float b = sampleRead(gTab, s.data(), nullptr, 399, 100.5, 2.0f, mask, d);
        CHECK(std::isfinite(b) && std::fabs(b) <= 1.0f, "the band-limited read of crushed frames");
    }

    std::printf("test_sampleread: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
