// Host-side test of the channel strip (ChannelStrip.h): known responses and levels of every block, the fixed order,
// bypass, NaN safety and the file block; since V1.24 also that the FILTER, EQ and BASS MONO have at rest exactly the
// response of the biquads they ran as until V1.23, and that moving them clicks far less than those did.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <vector>

#include "ChannelStrip.h"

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
static const uint16_t kBlock = 32;

// Runs a signal through the strip in blocks of 32.
static bool run(const ChSettings& s, ChState& st, std::vector<float>& l, std::vector<float>* r = nullptr, const std::vector<float>* side = nullptr, bool stereo = true) {
    bool out = false;
    size_t done = 0;
    for (size_t i = 0; i + kBlock <= l.size(); i += kBlock, done = i) out = chProcess(s, st, &l[i], r ? &(*r)[i] : nullptr, stereo && (r != nullptr), side ? &(*side)[i] : nullptr, kBlock, kRate);
    l.resize(done);  // only whole blocks are processed: the tail that was not is dropped (it would sit in the measurements as a raw signal)
    if (r) r->resize(done);
    return out;
}

static std::vector<float> sine(float hz, float amp, size_t n) {
    std::vector<float> v(n);
    for (size_t i = 0; i < n; i++) v[i] = static_cast<float>(amp * std::sin(6.283185307179586 * static_cast<double>(hz) * static_cast<double>(i) / 44100.0));  // double: a float phase is noisy at -50 dB
    return v;
}

static double rms(const std::vector<float>& v, size_t from) {
    double s = 0;
    for (size_t i = from; i < v.size(); i++) s += static_cast<double>(v[i]) * v[i];
    return std::sqrt(s / static_cast<double>(v.size() - from));
}

// Gain in dB of the strip for a sine (after it settles): output rms over input rms.
static double gainDb(const ChSettings& s, float hz, float amp = 0.3f) {
    ChState st;
    auto x = sine(hz, amp, 44100);
    const double in = rms(x, 20000);
    run(s, st, x);
    return 20.0 * std::log10(rms(x, 20000) / in);
}

// The magnitude of one frequency in a signal, through a Hann window (the leakage of a strong tone falls fast, so a weak one
// beside it can be read), for the harmonics test.
static double binHann(const std::vector<float>& v, float hz, size_t from) {
    double re = 0, im = 0, ws = 0;
    const double n = static_cast<double>(v.size() - from);
    for (size_t i = from; i < v.size(); i++) {
        const double w = 6.283185307 * hz * static_cast<double>(i) / kRate, h = 0.5 - 0.5 * std::cos(6.283185307 * static_cast<double>(i - from) / n);
        re += h * v[i] * std::cos(w);
        im += h * v[i] * std::sin(w);
        ws += h;
    }
    return std::sqrt(re * re + im * im) / ws;
}

static uint8_t idxOfHz(float hz) { return static_cast<uint8_t>(std::lround(100.0 * std::log10(hz / 20.0) / 3.0)); }

// ---- V1.24: the glided FILTER, EQ and BASS MONO against the V1.23 biquads --------------------------------------------
static const double kPi = 3.141592653589793;

static double biquadMag(const BiquadCoef& c, double f) {
    const double w = 2.0 * kPi * f / kRate;
    const std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2.0 * w);
    return std::abs((static_cast<double>(c.b0) + static_cast<double>(c.b1) * z1 + static_cast<double>(c.b2) * z2) / (1.0 + static_cast<double>(c.a1) * z1 + static_cast<double>(c.a2) * z2));
}

// The analog filters FilterCurve.h designs, through the bilinear transform prewarped at fc, in double: the response they are meant to have.
static std::complex<double> exactSection(uint8_t type, double w, double q) {
    const std::complex<double> s(0.0, w), d = s * s + s / q + 1.0;
    switch (type) {
        case 1: return 1.0 / d;
        case 2: return s * s / d;
        case 3: return (s / q) / d;
        default: return (s * s + 1.0) / d;
    }
}
static double exactFilterMag(uint8_t type, uint8_t slope, double fc, double q, double f) {
    if (fc > 0.45 * kRate) fc = 0.45 * kRate;
    const double w = std::tan(kPi * f / kRate) / std::tan(kPi * fc / kRate);
    const std::complex<double> s(0.0, w);
    if (slope == 0) {
        if (type >= 3) return std::abs(exactSection(type, w, q * 0.5));
        return std::abs((type == 1) ? 1.0 / (s + 1.0) : s / (s + 1.0));
    }
    if (slope == 1) return std::abs(exactSection(type, w, q));
    if (type >= 3) return std::abs(exactSection(type, w, q) * exactSection(type, w, q));
    return std::abs(exactSection(type, w, kFilterStage1Q) * exactSection(type, w, q * kFilterStage2QScale));
}
// The RBJ bell and shelves (their analog prototypes, bilinear, prewarped at f0), in double.
static double exactEqMag(uint8_t type, double f0, double db, double q, double f) {
    if (f0 > 0.45 * kRate) f0 = 0.45 * kRate;
    const double a = std::pow(10.0, db / 40.0), ra = std::sqrt(a), w = std::tan(kPi * f / kRate) / std::tan(kPi * f0 / kRate);
    const std::complex<double> s(0.0, w);
    if (type == 1) return std::abs(a * (s * s + (ra / q) * s + a) / (a * s * s + (ra / q) * s + 1.0));
    if (type == 2) return std::abs(a * (a * s * s + (ra / q) * s + 1.0) / (s * s + (ra / q) * s + a));
    return std::abs((s * s + s * (a / q) + 1.0) / (s * s + s / (a * q) + 1.0));
}

// The amplitude of a tone of f Hz in n samples from `from` (f a multiple of 5 Hz and n = 8820: whole cycles, no leakage).
static double toneAmp(const std::vector<float>& y, size_t from, size_t n, double f) {
    double c = 0, sn = 0;
    for (size_t i = from; i < from + n; i++) {
        const double ph = 2.0 * kPi * f * static_cast<double>(i) / kRate;
        c += y[i] * std::cos(ph), sn += y[i] * std::sin(ph);
    }
    return 2.0 * std::sqrt(c * c + sn * sn) / static_cast<double>(n);
}

// Five tones around fc (multiples of 5 Hz), 0.05 each.
static std::vector<double> tonesAround(double fc) {
    std::vector<double> f;
    for (double m : {0.25, 0.707, 1.0, 1.414, 4.0}) {
        double v = 5.0 * std::round(fc * m / 5.0);
        if (v < 25.0) v = 25.0;
        if (v > 19000.0) v = 19000.0;
        bool dup = false;
        for (double u : f) dup = dup || (u == v);
        if (!dup) f.push_back(v);
    }
    return f;
}

static std::vector<float> toneSum(const std::vector<double>& f, size_t n, double amp = 0.05) {
    std::vector<float> v(n, 0.0f);
    for (size_t i = 0; i < n; i++) {
        double x = 0;
        for (double h : f) x += amp * std::sin(2.0 * kPi * h * static_cast<double>(i) / kRate);
        v[i] = static_cast<float>(x);
    }
    return v;
}

// Compares measured tone amplitudes (out of 0.05) with the expected gains: the worst difference in dB where the gain is
// above -60 dB, and the worst absolute difference below.
struct Diff {
    double db = 0, abs = 0;
};
static void compare(Diff& d, const std::vector<float>& y, const std::vector<double>& f, const std::vector<double>& want) {
    const size_t n = 8820, from = y.size() - n;
    for (size_t k = 0; k < f.size(); k++) {
        const double got = toneAmp(y, from, n, f[k]) / 0.05;
        if (want[k] > 1e-3) d.db = std::fmax(d.db, std::fabs(20.0 * std::log10(got / want[k])));
        else d.abs = std::fmax(d.abs, std::fabs(got - want[k]));
    }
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

// The V1.23 FILTER, EQ and BASS MONO: direct-form biquads whose coefficients are designed again, at once, on any change.
struct OldStrip {
    struct Z {
        float z1 = 0, z2 = 0;
    };
    Z f[2][3], e[2], b[2];
    static float bq(const BiquadCoef& c, Z& z, float x) {
        const float y = c.b0 * x + z.z1;
        z.z1 = c.b1 * x - c.a1 * y + z.z2;
        z.z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void run(const ChSettings& s, float* l, float* r, uint16_t n) {
        BiquadCoef fc[3], ec, bc[2];
        uint8_t nf = 0;
        if (s.filterHp > 0) filterDesignSection(2, chHz(s.filterHp), 0.70710678f, kRate, fc[nf++]);
        BiquadCoef a, bb;
        const uint8_t k = filterDesign(s.filterType, s.filterSlope, chHz(s.filterCutoff), chQ(s.filterReson), kRate, a, bb);
        fc[nf++] = a;
        if (k == 2) fc[nf++] = bb;
        chEqDesign(s.eqType, chHz(s.eqFreq), chEqDb(s.eqGain), chQ(s.eqQ), kRate, ec);
        if (s.imgBass > 0) filterDesign(2, 2, chBassHz(s.imgBass), 0.70710678f, kRate, bc[0], bc[1]);
        float* buf[2] = {l, r};
        for (int c = 0; c < 2; c++) {
            if (!buf[c]) continue;
            for (uint16_t i = 0; i < n; i++) {
                float y = buf[c][i];
                if (chOn(s, CH_FILTER)) for (uint8_t j = 0; j < nf; j++) y = bq(fc[j], f[c][j], y);
                if (chOn(s, CH_EQ)) y = bq(ec, e[c], y);
                buf[c][i] = y;
            }
        }
        if (r && chOn(s, CH_IMAGE) && (s.imgBass > 0)) {
            for (uint16_t i = 0; i < n; i++) {
                const float m = 0.5f * (l[i] + r[i]), sd = bq(bc[1], b[1], bq(bc[0], b[0], 0.5f * (l[i] - r[i])));
                l[i] = m + sd, r[i] = m - sd;
            }
        }
    }
};

// Runs a signal block by block with the settings of each block from set(b); the new strip into y, the V1.23 one into yo.
template <typename F>
static void runMoving(const std::vector<float>& x, const std::vector<float>* xr, F set, std::vector<float>& y, std::vector<float>& yo, std::vector<float>* yr = nullptr) {
    ChState st;
    OldStrip old;
    y = x, yo = x;
    std::vector<float> r1, r2;
    if (xr) r1 = *xr, r2 = *xr;
    for (size_t i = 0; i + kBlock <= x.size(); i += kBlock) {
        const ChSettings s = set(i / kBlock);
        chProcess(s, st, &y[i], xr ? &r1[i] : nullptr, xr != nullptr, nullptr, kBlock, kRate);
        old.run(s, &yo[i], xr ? &r2[i] : nullptr, kBlock);
    }
    const size_t whole = x.size() / kBlock * kBlock;  // a tail that was not processed would be a jump in both
    y.resize(whole), yo.resize(whole), r1.resize(xr ? whole : 0);
    if (yr) *yr = r1;
}

static void reportClick(const char* what, const std::vector<float>& y, const std::vector<float>& yo, double atLeastDb) {
    const double pNew = clickPeak(y, 2000), pOld = clickPeak(yo, 2000);
    const double less = 20.0 * std::log10(pOld / std::fmax(pNew, 1e-12));
    std::printf("   %s: click peak above 10 kHz %.2e (V1.23: %.2e, %.1f dB less)\n", what, pNew, pOld, less);
    CHECK(less >= atLeastDb, "%s: at least %.0f dB less click energy than V1.23: %.1f dB", what, atLeastDb, less);
}

static void testGlides() {
    // 1. At rest the FILTER (with and without its HIGH PASS) has the response of its design (the bilinear transform of the
    //    analog filter, prewarped at the cutoff, worked out in double), as the V1.23 biquads had: every TYPE, SLOPE, three
    //    cutoffs, three resonances. (The V1.23 biquads are measured too: their float coefficients stray at low cutoffs.)
    {
        Diff d, dOld;
        for (uint8_t type = 1; type <= 4; type++)
            for (uint8_t slope = 0; slope <= 2; slope++)
                for (uint8_t cut : {30, 60, 85})
                    for (uint8_t res : {0, 40, 80})
                        for (uint8_t hp : {0, 25}) {
                            ChSettings s = chDefaults();
                            s.on = 1u << CH_FILTER;
                            s.filterType = type, s.filterSlope = slope, s.filterCutoff = cut, s.filterReson = res, s.filterHp = hp;
                            const auto f = tonesAround(chHz(cut));
                            std::vector<double> want, old;
                            BiquadCoef a, b, h;
                            const uint8_t k = filterDesign(type, slope, chHz(cut), chQ(res), kRate, a, b);
                            if (hp) filterDesignSection(2, chHz(hp), 0.70710678f, kRate, h);
                            for (double v : f) {
                                want.push_back(exactFilterMag(type, slope, chHz(cut), chQ(res), v) * (hp ? exactFilterMag(2, 1, chHz(hp), 0.70710678, v) : 1.0));
                                old.push_back(biquadMag(a, v) * ((k == 2) ? biquadMag(b, v) : 1.0) * (hp ? biquadMag(h, v) : 1.0));
                            }
                            auto x = toneSum(f, 26464);
                            ChState st;
                            run(s, st, x);
                            compare(d, x, f, want);
                            for (size_t j = 0; j < f.size(); j++) {
                                if (want[j] > 1e-3) dOld.db = std::fmax(dOld.db, std::fabs(20.0 * std::log10(old[j] / want[j])));
                            }
                        }
        std::printf("   FILTER at rest against its exact design: %.4f dB (above -60 dB), %.1e below; the V1.23 biquads: %.4f dB\n", d.db, d.abs, dOld.db);
        CHECK(d.db < 0.02 && d.abs < 2e-4, "the FILTER has its response: %f dB, %e", d.db, d.abs);
        CHECK(d.db <= dOld.db, "and is not further from it than V1.23");
    }
    // 2. The EQ: every type, gains from -18 to +18 dB, three frequencies, three Qs (the RBJ bell and shelves, exact)
    {
        Diff d, dOld;
        for (uint8_t type = 0; type <= 2; type++)
            for (uint8_t gain : {0, 12, 30, 36, 48, 72})
                for (uint8_t fq : {20, 50, 85})
                    for (uint8_t q : {0, 30, 80}) {
                        ChSettings s = chDefaults();
                        s.on = 1u << CH_EQ;
                        s.eqType = type, s.eqGain = gain, s.eqFreq = fq, s.eqQ = q;
                        const auto f = tonesAround(chHz(fq));
                        BiquadCoef c;
                        chEqDesign(type, chHz(fq), chEqDb(gain), chQ(q), kRate, c);
                        std::vector<double> want;
                        for (double v : f) {
                            want.push_back(exactEqMag(type, chHz(fq), chEqDb(gain), chQ(q), v));
                            dOld.db = std::fmax(dOld.db, std::fabs(20.0 * std::log10(biquadMag(c, v) / want.back())));
                        }
                        auto x = toneSum(f, 26464);
                        ChState st;
                        run(s, st, x);
                        compare(d, x, f, want);
                    }
        std::printf("   EQ at rest against the exact RBJ band: %.4f dB; the V1.23 biquad: %.4f dB\n", d.db, dOld.db);
        CHECK(d.db < 0.01 && d.abs < 2e-4, "the EQ has its response: %f dB, %e", d.db, d.abs);
        CHECK(d.db <= dOld.db, "and is not further from it than V1.23");
    }
    // 3. BASS MONO: the side signal's 24 dB high-pass at three corners
    {
        Diff d, dOld;
        for (uint8_t bass : {1, 50, 100}) {
            ChSettings s = chDefaults();
            s.on = 1u << CH_IMAGE;
            s.imgBass = bass;
            const auto f = tonesAround(chBassHz(bass));
            BiquadCoef a, b;
            filterDesign(2, 2, chBassHz(bass), 0.70710678f, kRate, a, b);
            std::vector<double> want;
            for (double v : f) {
                want.push_back(exactFilterMag(2, 2, chBassHz(bass), 0.70710678, v));
                if (want.back() > 1e-3) dOld.db = std::fmax(dOld.db, std::fabs(20.0 * std::log10(biquadMag(a, v) * biquadMag(b, v) / want.back())));
            }
            auto l = toneSum(f, 26464), r = l;
            for (auto& v : r) v = -v;  // all side
            ChState st;
            run(s, st, l, &r);
            compare(d, l, f, want);
        }
        std::printf("   BASS MONO at rest against its exact design: %.4f dB; the V1.23 biquads: %.4f dB\n", d.db, dOld.db);
        CHECK(d.db < 0.01 && d.abs < 2e-4, "BASS MONO has its response: %f dB, %e", d.db, d.abs);
    }

    // 4. Moving them: far less click energy than V1.23. A 300 Hz sine (nothing of its own above 10 kHz).
    const auto x = sine(300, 0.5f, 44100);
    std::vector<float> y, yo;
    {  // CUTOFF stepped by 1 to 8 table steps every two blocks (a knob turned fast, an LFO), resonance up
        runMoving(x, nullptr, [](size_t b) {
            ChSettings s = chDefaults();
            s.on = 1u << CH_FILTER;
            s.filterReson = 60;
            const int k = static_cast<int>(b / 2) % 40;
            s.filterCutoff = static_cast<uint8_t>(45 + ((k < 20) ? k : 40 - k) * ((b / 80) % 8 + 1) / 2);
            return s;
        }, y, yo);
        reportClick("CUTOFF steps", y, yo, 20.0);
    }
    {  // TYPE and SLOPE every 100 ms
        runMoving(x, nullptr, [](size_t b) {
            ChSettings s = chDefaults();
            s.on = 1u << CH_FILTER;
            s.filterCutoff = 50;
            s.filterType = static_cast<uint8_t>(1 + (b / 138) % 4);
            s.filterSlope = static_cast<uint8_t>((b / 97) % 3);
            return s;
        }, y, yo);
        reportClick("TYPE / SLOPE changes", y, yo, 20.0);
    }
    {  // FILTER switched on and off, and its HIGH PASS on, moved and off
        runMoving(x, nullptr, [](size_t b) {
            ChSettings s = chDefaults();
            s.filterCutoff = 45;
            s.on = ((b / 100) % 2) ? (1u << CH_FILTER) : 0u;
            if ((b / 100) % 2) s.on |= 1u << CH_EQ;  // so V1.23 keeps the strip running too
            s.eqGain = 36;
            s.filterHp = ((b / 60) % 3 == 0) ? 0 : static_cast<uint8_t>(30 + 5 * ((b / 60) % 3));
            return s;
        }, y, yo);
        reportClick("FILTER and HIGH PASS on / off", y, yo, 20.0);
    }
    {  // EQ: the gain from -18 to +18 dB in steps, the frequency, the type, the switch
        runMoving(x, nullptr, [](size_t b) {
            ChSettings s = chDefaults();
            s.on = ((b / 300) % 3 == 2) ? 0u : (1u << CH_EQ);
            s.eqFreq = static_cast<uint8_t>(35 + (b / 7) % 20);
            s.eqGain = static_cast<uint8_t>((b * 3) % 73);
            s.eqType = static_cast<uint8_t>((b / 211) % 3);
            s.eqQ = 50;
            return s;
        }, y, yo);
        reportClick("EQ gain / frequency / type / switch", y, yo, 20.0);
    }
    {  // BASS MONO on a stereo pair: the corner moved, then OFF and on
        auto l = sine(300, 0.4f, 44100), r = sine(300, 0.4f, 44100);
        for (size_t i = 0; i < r.size(); i++) r[i] = static_cast<float>(0.4 * std::sin(2.0 * kPi * 300.0 * static_cast<double>(i) / kRate + 2.0));
        std::vector<float> yr;
        runMoving(l, &r, [](size_t b) {
            ChSettings s = chDefaults();
            s.on = 1u << CH_IMAGE;
            s.imgWidth = 52;  // keeps the image running in V1.23 when BASS MONO is off
            s.imgBass = ((b / 200) % 3 == 2) ? 0 : static_cast<uint8_t>(40 + (b / 3) % 40);
            return s;
        }, y, yo, &yr);
        reportClick("BASS MONO corner / on / off", y, yo, 20.0);
    }

    // 5. Switched off, the FILTER fades out, the strip then stops and leaves the buffers alone, bit for bit
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_FILTER;
        s.filterCutoff = 40;
        ChState st;
        auto a = sine(1000, 0.5f, 3200);
        run(s, st, a);
        CHECK(chBusy(st), "the filter plays");
        s.on = 0;
        auto b = sine(1000, 0.5f, 32 * 40), b0 = b;
        run(s, st, b);
        CHECK(!chBusy(st), "40 blocks after the switch the fade is over");
        CHECK(std::fabs(b[31]) < std::fabs(b0[31]) * 0.9f || std::fabs(b0[31]) < 0.05f, "it does not stop at once");
        auto c = sine(1000, 0.5f, 3200), c0 = c;
        run(s, st, c);
        CHECK(memcmp(c.data(), c0.data(), c.size() * sizeof(float)) == 0, "then the strip is bit exact again");
    }
    // 6. The EQ switched off glides to 0 dB and parks; switched on while it plays, it glides up from 0 dB
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_EQ) | (1u << CH_COMP);
        s.compRatio = 0;  // 1:1: the COMP keeps the strip running and does nothing
        s.eqGain = 72;
        s.eqFreq = idxOfHz(1000);
        ChState st;
        auto a = sine(1000, 0.1f, 8820);
        run(s, st, a);
        CHECK(std::fabs(rms(a, 4000) / (0.1 * 0.70710678) - 7.94) < 0.3, "+18 dB: %f", rms(a, 4000) / (0.1 * 0.70710678));
        s.on = 1u << CH_COMP;
        auto b = sine(1000, 0.1f, 8820);
        run(s, st, b);
        CHECK(st.eq.mode == CH_EQ_PARKED && std::fabs(rms(b, 6000) / (0.1 * 0.70710678) - 1.0) < 0.01, "switched off: back to 0 dB and parked");
        CHECK(std::fabs(b[0]) > 0.3f || std::fabs(b[1]) > 0.3f || std::fabs(b[2]) > 0.3f || std::fabs(b[3]) > 0.3f, "but not at once");
        s.on = (1u << CH_EQ) | (1u << CH_COMP);
        auto c = sine(1000, 0.1f, 8820);
        run(s, st, c);
        float first = 0;
        for (int i = 0; i < 32; i++) first = std::fmax(first, std::fabs(c[i]));
        CHECK(first < 0.15f, "switched on while it plays: it starts near 0 dB: %f", first);
        CHECK(std::fabs(rms(c, 6000) / (0.1 * 0.70710678) - 7.94) < 0.3, "and gets to +18 dB");
    }
    // 7. From rest (a fresh state, a new sound) the settings are there at once: the first block is the V1.23 output
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_FILTER) | (1u << CH_EQ);
        s.filterHp = 30;
        s.eqGain = 60;
        s.eqType = 1;
        auto x1 = sine(440, 0.4f, 320);
        std::vector<float> y1, yo1;
        runMoving(x1, nullptr, [&s](size_t) { return s; }, y1, yo1);
        double dmax = 0;
        for (size_t i = 0; i < y1.size(); i++) dmax = std::fmax(dmax, std::fabs(y1[i] - yo1[i]));
        CHECK(dmax < 1e-3, "from rest the strip sounds as V1.23 from the first sample (float rounding apart): %e", dmax);
    }
    // 8. Ramps: WIDTH, SPREAD and DRIVE's AMOUNT move through the block, not in a step
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_IMAGE;
        ChState st;
        auto l = sine(500, 0.4f, 64), r = sine(700, 0.4f, 64);
        run(s, st, l, &r);
        s.imgWidth = 100;
        std::vector<float> l2(32, 0.3f), r2(32, -0.3f);  // all side: the side's gain shows the ramp
        chProcess(s, st, l2.data(), r2.data(), true, nullptr, 32, kRate);
        CHECK(l2[0] > 0.3f && l2[0] < 0.32f && std::fabs(l2[31] - 0.6f) < 1e-4f, "WIDTH ramps from 100 to 200 percent: %f .. %f", l2[0], l2[31]);
        // DRIVE: a quiet tone (the curve's straight part) gains 11 dB from AMOUNT 0 to 100 (the slope at 0 of a curve that
        // keeps the nominal peak): the gain rises through the block, never above where it ends (V1.26 work: the output gain
        // in a line of its own swelled by 36 dB halfway)
        // (the envelope from a sine and a cosine run through two strips: the drive is linear at this level)
        ChSettings d = chDefaults();
        d.on = 1u << CH_DRIVE;
        d.driveAmount = 0;
        ChState ss, sc;
        std::vector<float> ys(640), yc(640);
        for (size_t i = 0; i < 640; i++) {
            const double ph = 6.283185307179586 * 1000.0 * static_cast<double>(i) / 44100.0;
            ys[i] = static_cast<float>(0.005 * std::sin(ph));
            yc[i] = static_cast<float>(0.005 * std::cos(ph));
        }
        for (size_t i = 0; i < 640; i += kBlock) {
            if (i == 320) d.driveAmount = 100;
            chProcess(d, ss, &ys[i], nullptr, false, nullptr, kBlock, kRate);
            chProcess(d, sc, &yc[i], nullptr, false, nullptr, kBlock, kRate);
        }
        std::vector<float> env(640);
        for (size_t i = 0; i < 640; i++) env[i] = std::sqrt(ys[i] * ys[i] + yc[i] * yc[i]) / 0.005f;
        const float slope = chDriveNorm(chDriveGain(100), 0.0f) * chDriveGain(100);
        bool rises = true;
        float top = 0;
        for (size_t i = 320; i < 350; i++) rises = rises && (env[i + 1] >= env[i] - 1e-3f);  // (then the halfbands settle, within 1 %)
        for (size_t i = 320; i < 640; i++) top = std::fmax(top, env[i]);
        std::printf("   DRIVE 0 -> 100 under a quiet tone, the gain: %.2f | %.2f %.2f %.2f %.2f %.2f | %.2f (its slope %.2f)\n", env[316], env[320], env[328], env[336], env[344], env[352], env[600], slope);
        CHECK(std::fabs(env[316] - 1.0f) < 0.01f && rises && env[328] > 1.1f && env[336] < 0.6f * slope, "DRIVE's gain rises through the block, not in a step");
        CHECK(std::fabs(env[600] - slope) < 0.02f * slope && top <= env[600] * 1.01f, "and ends at its slope without swelling past it: %f, top %f", env[600], top);
    }
}

// ---- V1.26 (backlog 83): PUNCH and SUSTAIN, the drive's CHARACTER, TONE and MIX, the shelves, the compressor's KNEE, MIX and
// sidechain filter, the level trim, switching without clicks, and the CHX file block ---------------------------------------
static double rmsOf(const std::vector<float>& v, size_t from, size_t n) {
    double s = 0;
    for (size_t i = from; i < from + n; i++) s += static_cast<double>(v[i]) * v[i];
    return std::sqrt(s / static_cast<double>(n));
}
static double maxD2(const std::vector<float>& v, size_t from, size_t to) {
    double m = 0;
    for (size_t i = from + 1; i + 1 < to; i++) m = std::fmax(m, std::fabs(static_cast<double>(v[i + 1]) - 2.0 * v[i] + v[i - 1]));
    return m;
}
// Runs in blocks, with the settings of each block from a function of the sample index, and a trim.
template <typename F>
static void runWith(std::vector<float>& x, F set, float trim = 1.0f) {
    ChState st;
    for (size_t i = 0; i + kBlock <= x.size(); i += kBlock) chProcess(set(i), st, &x[i], nullptr, false, nullptr, kBlock, kRate, trim);
}
// A hit: a 1 kHz tone from 100 ms, decaying with a time constant of 150 ms, silence before.
static std::vector<float> hit(size_t n, float amp = 0.1f) {
    std::vector<float> v(n, 0.0f);
    for (size_t i = 4410; i < n; i++) {
        const double t = static_cast<double>(i - 4410) / 44100.0;
        v[i] = static_cast<float>(amp * std::exp(-t / 0.15) * std::sin(6.283185307179586 * 1000.0 * t));
    }
    return v;
}

static void testV126() {
    const double db = 20.0 / std::log(10.0);
    // PUNCH and SUSTAIN: neutral is a bypass to the bit; PUNCH lifts the start of a hit and not what follows, SUSTAIN lifts
    // what follows and not the start; a steady tone keeps its level.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_ENV;
        s.envAttack = 0;
        s.envDecay = 100;  // HOLD
        auto x = hit(44100), x0 = x;
        runWith(x, [&s](size_t) { return s; });
        CHECK(memcmp(x.data(), x0.data(), x.size() * sizeof(float)) == 0, "ENV at attack 0, HOLD, PUNCH and SUSTAIN neutral: the layer to the bit");
        auto shaped = [&s](uint8_t punch, uint8_t sustain, std::vector<float> v) {
            ChSettings t = s;
            t.envPunch = punch;
            t.envSustain = sustain;
            runWith(v, [&t](size_t) { return t; });
            return v;
        };
        const auto p = shaped(100, 50, x0), q = shaped(0, 50, x0), su = shaped(50, 100, x0), sd = shaped(50, 0, x0);
        auto ratio = [&](const std::vector<float>& y, double ms, double lenMs) {
            const size_t from = 4410 + static_cast<size_t>(ms * 44.1), n = static_cast<size_t>(lenMs * 44.1);
            return db * std::log(rmsOf(y, from, n) / rmsOf(x0, from, n));
        };
        std::printf("   PUNCH +100 on a hit: %+.1f dB at 0-2 ms, %+.1f at 15 ms, %+.1f at 60 ms; -100: %+.1f at 0-2 ms\n", ratio(p, 0, 2), ratio(p, 15, 2), ratio(p, 60, 5), ratio(q, 0, 2));
        std::printf("   SUSTAIN +100: %+.1f dB at 0-2 ms, %+.1f at 100 ms, %+.1f at 300 ms; -100: %+.1f at 300 ms\n", ratio(su, 0, 2), ratio(su, 100, 5), ratio(su, 300, 5), ratio(sd, 300, 5));
        CHECK(ratio(p, 0, 2) > 10.0 && std::fabs(ratio(p, 60, 5)) < 1.0, "PUNCH lifts the start (by %.1f dB) and leaves the body (%.1f dB)", ratio(p, 0, 2), ratio(p, 60, 5));
        CHECK(ratio(q, 0, 2) < -6.0 && std::fabs(ratio(q, 60, 5)) < 1.0, "PUNCH at its bottom softens the start: %.1f dB", ratio(q, 0, 2));
        CHECK(ratio(su, 300, 5) > 6.0 && std::fabs(ratio(su, 0, 2)) < 2.0, "SUSTAIN lifts the tail (by %.1f dB) and leaves the start", ratio(su, 300, 5));
        CHECK(ratio(sd, 300, 5) < -6.0, "SUSTAIN at its bottom cuts the tail: %.1f dB", ratio(sd, 300, 5));
        // a steady tone, all the way up
        ChSettings t = s;
        t.envPunch = 100;
        t.envSustain = 100;
        auto steady = sine(60, 0.1f, 44100), st0 = steady;
        runWith(steady, [&t](size_t) { return t; });
        const double change = db * std::log(rmsOf(steady, 22050, 22050) / rmsOf(st0, 22050, 22050));
        CHECK(std::fabs(change) < 0.1, "a steady 60 Hz tone keeps its level under PUNCH and SUSTAIN: %.3f dB", change);
    }
    // DRIVE: TONE tilts around 1 kHz, MIX 0 is the dry layer, CHARACTER makes even harmonics and no DC.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_DRIVE;
        s.driveAmount = 0;
        s.driveTone = 0;
        const double lo = gainDb(s, 100, 0.01f), hi = gainDb(s, 10000, 0.01f);
        CHECK(lo > 5.0 && lo < 6.1 && hi < -4.0 && hi > -6.1, "TONE 0: the lows up and the highs down by about 6 dB: %+.2f %+.2f", lo, hi);
        s.driveTone = 100;
        CHECK(gainDb(s, 100, 0.01f) < -5.0 && gainDb(s, 10000, 0.01f) > 4.0, "TONE 100: the other way: %+.2f %+.2f", gainDb(s, 100, 0.01f), gainDb(s, 10000, 0.01f));
        s.driveTone = 50;
        s.driveAmount = 100;
        s.driveMix = 0;
        for (float hz : {40.0f, 1000.0f, 16000.0f}) CHECK(std::fabs(gainDb(s, hz, kChRef)) < 0.05, "MIX 0: the dry layer at %.0f Hz: %f", hz, gainDb(s, hz, kChRef));
        s.driveMix = 100;
        s.driveAmount = 60;
        for (uint8_t ch : {0, 100}) {
            s.driveChar = ch;
            ChState st;
            auto x = sine(100, kChRef, 44100);
            run(s, st, x);
            double mean = 0;  // over whole periods (441 samples)
            for (size_t i = 20000; i < 20000 + 441 * 50; i++) mean += x[i];
            mean /= 441.0 * 50.0;
            const double h2 = binHann(x, 200, 20000) / binHann(x, 100, 20000);
            std::printf("   DRIVE 60, CHARACTER %u: H2 %.1f dB, DC %.2e\n", ch, db * std::log(h2 + 1e-30), mean);
            if (ch == 0) CHECK(h2 < 1e-5, "CHARACTER 0: no even harmonics: %g", h2);
            else CHECK(h2 > 0.03 && std::fabs(mean) < 1e-3 * kChRef, "CHARACTER 100: even harmonics (%g) and no DC (%g)", h2, mean);
        }
    }
    // EQ: the shelves at 100 Hz and 8 kHz are the RBJ shelves (Q 0.71); the band at 0 dB stays out of the way.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_EQ;
        s.eqLow = 72;
        double worst = 0;
        for (float hz : {30.0f, 100.0f, 300.0f, 3000.0f}) worst = std::fmax(worst, std::fabs(gainDb(s, hz, 0.01f) - db * std::log(exactEqMag(1, 100.0, 18.0, 0.70710678, hz))));
        s.eqLow = 36;
        s.eqHigh = 0;
        for (float hz : {1000.0f, 4000.0f, 8000.0f, 16000.0f}) worst = std::fmax(worst, std::fabs(gainDb(s, hz, 0.01f) - db * std::log(exactEqMag(2, 8000.0, -18.0, 0.70710678, hz))));
        CHECK(worst < 0.1, "the shelves have the RBJ response: %.3f dB off at worst", worst);
    }
    // COMP: the KNEE starts the reduction under the threshold, MIX 0 is the dry layer, the SC FILTER keeps the lows out of the detector.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_COMP;
        s.compThresh = 67;  // -19.8 dB
        s.compRatio = 6;    // 4:1
        s.compAttack = 20;
        s.compRelease = 30;
        s.compMakeup = 0;
        const float atThr = std::pow(10.0f, -19.8f / 20.0f);
        s.compKnee = 0;
        const double k0 = gainDb(s, 1000, atThr), k0far = gainDb(s, 1000, atThr * 10.0f);
        s.compKnee = 24;
        const double k24 = gainDb(s, 1000, atThr), k24far = gainDb(s, 1000, atThr * 10.0f);
        std::printf("   COMP 4:1, a tone peaking at the threshold: KNEE 0 %+.2f dB, KNEE 24 %+.2f dB; 20 dB over: %+.2f, %+.2f\n", k0, k24, k0far, k24far);
        CHECK(k0 > -0.05 && k24 < -0.8, "KNEE 24 compresses at the threshold, KNEE 0 does not: %+.2f %+.2f", k24, k0);
        CHECK(std::fabs(k0far - k24far) < 0.3, "far over the threshold the knee does not matter: %+.2f %+.2f", k0far, k24far);
        s.compKnee = 6;
        s.compMix = 0;
        s.compMakeup = 50;
        auto x = sine(1000, 0.5f, 8820), x0 = x;
        runWith(x, [&s](size_t) { return s; });
        CHECK(memcmp(x.data(), x0.data(), x.size() * sizeof(float)) == 0, "MIX 0: the dry layer to the bit (makeup and all)");
        s.compMix = 100;
        s.compMakeup = 0;
        s.compThresh = 60;  // -24 dB
        s.compRatio = 13;   // 20:1
        const double full = gainDb(s, 60, 0.5f);
        s.compScHp = 100;  // 500 Hz
        const double filtered = gainDb(s, 60, 0.5f);
        CHECK(full < -10.0 && filtered > -1.5, "SC FILTER at 500 Hz: a 60 Hz tone no longer pulls the compressor: %+.1f dB without, %+.1f with", full, filtered);
        s.compScHp = 0;
        s.compMix = 50;
        const double half = gainDb(s, 60, 0.5f);
        CHECK(half > full + 4.0 && half < -2.0, "MIX 50 lies between: %+.1f", half);
    }
    // The level trim: the strip works on the layer at the nominal faders, so the faders no longer change its sound, only its
    // level. Every block that hears the level, with a trim, sounds as the layer scaled by it, then scaled back.
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_ENV) | (1u << CH_DRIVE) | (1u << CH_FILTER) | (1u << CH_EQ) | (1u << CH_COMP);
        s.envAttack = 10, s.envDecay = 60, s.envPunch = 80, s.envSustain = 30;
        s.driveAmount = 60, s.driveChar = 40, s.driveTone = 70, s.driveMix = 80;
        s.filterType = 1, s.filterCutoff = idxOfHz(5000), s.filterReson = 30;
        s.eqGain = 48, s.eqLow = 44, s.eqHigh = 30;
        s.compThresh = 60, s.compRatio = 6, s.compKnee = 6, s.compMix = 80, s.compScHp = 20;
        const auto x0 = hit(22050, 0.3f);
        const float faders[2] = {0.05f, 0.4f};
        std::vector<float> y[2];
        for (int k = 0; k < 2; k++) {
            y[k] = x0;
            for (auto& v : y[k]) v *= faders[k];
            ChState st;
            chTrigger(st);
            for (size_t i = 0; i + kBlock <= y[k].size(); i += kBlock) chProcess(s, st, &y[k][i], nullptr, false, nullptr, kBlock, kRate, chTrimFor(faders[k]));
            for (auto& v : y[k]) v /= faders[k];
        }
        double worst = 0, peak = 0;
        for (size_t i = 0; i < x0.size(); i++) worst = std::fmax(worst, std::fabs(y[0][i] - y[1][i])), peak = std::fmax(peak, std::fabs(y[1][i]));
        CHECK(worst < 1e-5 * peak, "two faders 18 dB apart: the same sound, scaled (%.2e of the peak apart)", worst / peak);
        CHECK(chTrimFor(kChRefFader) == 1.0f && chTrimFor(0.0f) == 1.0f && chTrimFor(1e-9f) == 1.0f && chTrimFor(kChRefFader / 100.0f) == 32.0f, "the trim: 1 at the nominal faders and for a silent note, 32 at most");
    }
    // DRIVE and COMP switched on and off in the middle of a tone: no click. The second difference of a step of 1 % of the tone
    // would be 12 times the tone's own; the 10 ms fades stay under twice it (the COMP's 18 dB of reduction come and go in them,
    // with the ripple a fast attack has on a loud tone).
    {
        for (int blk = 0; blk < 2; blk++) {
            ChSettings off = chDefaults(), on = chDefaults();
            on.on = 1u << (blk ? CH_COMP : CH_DRIVE);
            on.driveAmount = 60;
            on.compThresh = 40, on.compRatio = 13, on.compAttack = 0;
            auto x = sine(200, kChRef, 13230);
            runWith(x, [&](size_t i) { return (i >= 4416 && i < 8832) ? on : off; });
            const double before = maxD2(x, 1000, 4400), during = maxD2(x, 6000, 8800), after = maxD2(x, 10500, 13200);
            const double sw = std::fmax(maxD2(x, 4400, 6000), maxD2(x, 8800, 10500)), ref = std::fmax(before, std::fmax(during, after));
            CHECK(sw < 2.0 * ref, "%s on and off: no click (%.2e at the switches, %.2e steady)", blk ? "COMP" : "DRIVE", sw, ref);
        }
    }
    // The file: CHN of V1.25 leaves the new settings at their defaults; CHX carries them; a bad CHX changes nothing.
    {
        ChSettings a[10], b[10];
        for (int l = 0; l < 10; l++) {
            a[l] = chDefaults();
            a[l].driveAmount = static_cast<uint8_t>(l * 9);
            a[l].envPunch = static_cast<uint8_t>(l * 11), a[l].envSustain = static_cast<uint8_t>(100 - l * 7), a[l].driveChar = static_cast<uint8_t>(l * 3);
            a[l].driveTone = static_cast<uint8_t>(l * 10), a[l].driveMix = static_cast<uint8_t>(100 - l), a[l].eqLow = static_cast<uint8_t>(l * 8), a[l].eqHigh = static_cast<uint8_t>(72 - l * 8);
            a[l].compKnee = static_cast<uint8_t>(l * 2), a[l].compMix = static_cast<uint8_t>(l * 5), a[l].compScHp = static_cast<uint8_t>(l * 10);
        }
        uint8_t chn[kChFileSize], chx[kChExtFileSize];
        chWriteBlock(a, chn);
        chWriteExtBlock(a, chx);
        CHECK(chReadBlock(b, chn, kChFileSize), "CHN reads");
        const ChSettings d = chDefaults();
        bool defaults = true;
        for (int l = 0; l < 10; l++)
            defaults = defaults && b[l].driveAmount == a[l].driveAmount && b[l].envPunch == d.envPunch && b[l].envSustain == d.envSustain && b[l].driveChar == d.driveChar && b[l].driveTone == d.driveTone && b[l].driveMix == d.driveMix &&
                       b[l].eqLow == d.eqLow && b[l].eqHigh == d.eqHigh && b[l].compKnee == d.compKnee && b[l].compMix == d.compMix && b[l].compScHp == d.compScHp;
        CHECK(defaults, "a song of V1.25 (no CHX): the new settings at their defaults");
        CHECK(d.envPunch == 50 && d.envSustain == 50 && d.driveChar == 0 && d.driveTone == 50 && d.driveMix == 100 && d.eqLow == 36 && d.eqHigh == 36 && d.compMix == 100 && d.compScHp == 0, "the defaults are neutral");
        CHECK(chReadExtBlock(b, chx, kChExtFileSize) && memcmp(a, b, sizeof a) == 0, "CHX round trip");
        ChSettings c[10];
        for (int l = 0; l < 10; l++) c[l] = d;
        uint8_t bad[kChExtFileSize];
        memcpy(bad, chx, sizeof bad);
        bad[4 + 9 * kChExtBytes + 7] = kChKneeMax + 1;
        CHECK(!chReadExtBlock(c, bad, kChExtFileSize) && c[9].compKnee == d.compKnee && c[0].envPunch == d.envPunch, "a value out of range in the last layer: nothing changes");
        memcpy(bad, chx, sizeof bad);
        bad[3] = 2;
        CHECK(!chReadExtBlock(c, bad, kChExtFileSize) && !chReadExtBlock(c, chx, kChExtFileSize - 1) && !chReadExtBlock(c, chn, kChFileSize), "another version, a short block or another tag: refused");
    }
}

int main() {
    // The scales.
    CHECK(std::fabs(chHz(0) - 20.0f) < 0.01f && std::fabs(chHz(100) - 20000.0f) < 1.0f && std::fabs(chHz(50) - 632.5f) < 1.0f, "Hz scale");
    CHECK(std::fabs(chQ(0) - 0.5f) < 1e-4f && std::fabs(chQ(100) - 10.0f) < 1e-3f, "Q scale");
    CHECK(chAttackMs(0) == 0.0f && std::fabs(chAttackMs(1) - 1.0f) < 1e-4f && std::fabs(chAttackMs(40) - 20.0f) < 0.1f && std::fabs(chAttackMs(100) - 2000.0f) < 0.5f && chDecayMs(100) == 0.0f && std::fabs(chDecayMs(0) - 10.0f) < 1e-3f && std::fabs(chDecayMs(99) - 4000.0f) < 1.0f, "ENV scales");
    CHECK(chEqDb(36) == 0.0f && chEqDb(0) == -18.0f && chEqDb(72) == 18.0f && chThreshDb(0) == -60.0f && std::fabs(chThreshDb(100)) < 1e-4f && chRatio(0) == 1.0f && chRatio(13) == 20.0f && chRatio(200) == 20.0f, "EQ and COMP scales");

    // Everything off: the buffers are untouched, bit for bit, even with odd values.
    {
        ChSettings s = chDefaults();
        ChState st;
        std::vector<float> l = sine(1000, 0.5f, 3200), copy = l;
        run(s, st, l);
        CHECK(memcmp(l.data(), copy.data(), l.size() * sizeof(float)) == 0, "bypass is bit exact");
    }

    // FILTER: a 12 dB low-pass at about 1 kHz with Q near 0.7: flat below, -3 dB at the cutoff, -24 dB two octaves up.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_FILTER;
        s.filterType = 1;
        s.filterSlope = 1;
        s.filterCutoff = idxOfHz(1000);
        s.filterReson = 12;
        const float fc = chHz(s.filterCutoff);
        CHECK(std::fabs(gainDb(s, 100)) < 0.3, "LP 12: flat at 100 Hz: %f", gainDb(s, 100));
        CHECK(std::fabs(gainDb(s, fc) + 3.0) < 1.2, "LP 12: -3 dB at the cutoff: %f", gainDb(s, fc));
        CHECK(std::fabs(gainDb(s, fc * 4) + 24.0) < 2.5, "LP 12: -24 dB at four times the cutoff: %f", gainDb(s, fc * 4));
        s.filterSlope = 2;
        CHECK(std::fabs(gainDb(s, fc * 4) + 48.0) < 5.0, "LP 24: -48 dB at four times the cutoff: %f", gainDb(s, fc * 4));
        s.filterSlope = 0;
        CHECK(std::fabs(gainDb(s, fc * 4) + 12.0) < 1.5, "LP 6: -12 dB at four times the cutoff: %f", gainDb(s, fc * 4));
        s.filterSlope = 1;
        s.filterType = 2;
        CHECK(std::fabs(gainDb(s, 8000)) < 0.4 && std::fabs(gainDb(s, fc / 4) + 24.0) < 2.5, "HP 12: flat above, -24 dB two octaves down: %f %f", gainDb(s, 8000), gainDb(s, fc / 4));
        s.filterType = 4;
        s.filterReson = 40;
        CHECK(gainDb(s, fc) < -25.0 && std::fabs(gainDb(s, 100)) < 1.0, "notch: deep at the centre: %f", gainDb(s, fc));
        s.filterType = 3;
        CHECK(gainDb(s, fc) > gainDb(s, 100) + 10.0 && gainDb(s, fc) > gainDb(s, 10000) + 10.0, "band-pass peaks at the centre");
        // Resonance raises the peak at the cutoff of a low-pass.
        s.filterType = 1;
        s.filterReson = 12;
        const double low = gainDb(s, fc);
        s.filterReson = 70;
        CHECK(gainDb(s, fc) > low + 6.0, "resonance: the peak rises: %f vs %f", gainDb(s, fc), low);
    }
    // The extra high-pass: 12 dB below its frequency.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_FILTER;
        s.filterType = 1;
        s.filterSlope = 1;
        s.filterCutoff = 100;  // 20 kHz (held under Nyquist): transparent
        s.filterReson = 12;
        s.filterHp = idxOfHz(1000);
        const float hp = chHz(s.filterHp);
        CHECK(std::fabs(gainDb(s, hp * 8)) < 0.5 && std::fabs(gainDb(s, hp / 10) + 40.0) < 3.0, "extra HP: %f %f", gainDb(s, hp * 8), gainDb(s, hp / 10));
        s.filterHp = 0;
        CHECK(std::fabs(gainDb(s, 50)) < 0.5, "no extra HP: 50 Hz passes");
    }
    // EQ: a bell of +6 dB at 1 kHz, and the shelves.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_EQ;
        s.eqType = 0;
        s.eqFreq = idxOfHz(1000);
        s.eqGain = 48;  // +6 dB
        s.eqQ = 30;
        const float fc = chHz(s.eqFreq);
        CHECK(std::fabs(gainDb(s, fc) - 6.0) < 0.3 && std::fabs(gainDb(s, 80)) < 0.7 && std::fabs(gainDb(s, 12000)) < 0.7, "bell +6: %f %f %f", gainDb(s, fc), gainDb(s, 80), gainDb(s, 12000));
        s.eqGain = 24;  // -6 dB
        CHECK(std::fabs(gainDb(s, fc) + 6.0) < 0.3, "bell -6");
        s.eqType = 1;
        s.eqGain = 48;
        CHECK(std::fabs(gainDb(s, 40) - 6.0) < 0.6 && std::fabs(gainDb(s, 12000)) < 0.6, "low shelf +6: %f %f", gainDb(s, 40), gainDb(s, 12000));
        s.eqType = 2;
        CHECK(std::fabs(gainDb(s, 12000) - 6.0) < 0.6 && std::fabs(gainDb(s, 40)) < 0.6, "high shelf +6");
        s.eqGain = 36;
        CHECK(std::fabs(gainDb(s, 1000)) < 0.05, "EQ at 0 dB is transparent");
    }
    // ENV: the ramp, then the tail (-60 dB at the decay time after the attack), and no decay.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_ENV;
        s.envAttack = 40;  // 20 ms
        s.envDecay = 38;   // 100 ms
        CHECK(std::fabs(chDecayMs(38) - 100.0f) < 1.0f, "decay index 38 is 100 ms");
        ChState st;
        chTrigger(st);
        std::vector<float> x(44100, 1.0f);
        run(s, st, x);
        const double atk = chAttackMs(40) / 1000.0;
        const size_t at10 = static_cast<size_t>(0.010 * kRate), atkEnd = static_cast<size_t>(atk * kRate), at50 = static_cast<size_t>((atk + 0.050) * kRate),
                     at100 = static_cast<size_t>((atk + 0.100) * kRate);
        CHECK(x[0] < 0.01f, "the ramp starts at 0: %f", x[0]);
        CHECK(std::fabs(x[at10] - 0.010 / atk) < 0.02, "half way up the ramp at 10 ms, no decay yet: %f vs %f", x[at10], 0.010 / atk);
        CHECK(x[atkEnd + 2] > 0.995f, "the ramp reaches full level at the attack's end (the decay waits for it): %f", x[atkEnd + 2]);
        CHECK(std::fabs(x[at50] - std::exp(-6.9077553 * 0.5)) < 0.01, "the tail follows its curve from the attack's end: %f", x[at50]);
        CHECK(std::fabs(x[at100] / std::exp(-6.9077553) - 1.0) < 0.12, "-60 dB at the decay time after the attack: %f", x[at100]);
        CHECK(x[40000] < 1e-6f, "the tail ends");
        // A long attack (owner, 2026-12-18: the attack did nothing, it went up to 50 ms only): 2 s, heard as a slow fade-in.
        {
            ChSettings l = s;
            l.envAttack = 100;  // 2 s
            l.envDecay = 100;   // hold
            ChState sl;
            chTrigger(sl);
            std::vector<float> y(static_cast<size_t>(2.1 * kRate), 1.0f);
            run(l, sl, y);
            CHECK(std::fabs(y[static_cast<size_t>(0.5 * kRate)] - 0.25f) < 0.01f && std::fabs(y[static_cast<size_t>(1.0 * kRate)] - 0.5f) < 0.01f, "2 s attack: a quarter at 0.5 s, half at 1 s: %f %f",
                  y[static_cast<size_t>(0.5 * kRate)], y[static_cast<size_t>(1.0 * kRate)]);
            CHECK(std::fabs(y[static_cast<size_t>(2.05 * kRate)] - 1.0f) < 1e-3f, "2 s attack: full level after it: %f", y[static_cast<size_t>(2.05 * kRate)]);
            // with the shortest decay the note still reaches full level before it falls
            l.envDecay = 0;  // 10 ms
            ChState sd;
            chTrigger(sd);
            std::vector<float> z(static_cast<size_t>(2.1 * kRate), 1.0f);
            run(l, sd, z);
            float peak = 0.0f;
            for (float v : z) peak = std::max(peak, v);
            CHECK(peak > 0.999f && z.back() < 1e-6f, "2 s attack, 10 ms decay: the peak is whole, then the tail: %f", peak);
        }
        s.envDecay = 100;
        ChState st2;
        chTrigger(st2);
        std::vector<float> y(4410, 1.0f);
        run(s, st2, y);
        CHECK(std::fabs(y[4000] - 1.0f) < 1e-5f, "no decay: the level holds");
        // ATTACK 0 is no ramp: the first sample of a note comes through whole (it used to be muted).
        {
            ChSettings a = chDefaults();
            a.on = 1u << CH_ENV;
            a.envAttack = 0;
            a.envDecay = 38;
            ChState sa;
            chTrigger(sa);
            std::vector<float> z(1024, 1.0f);
            run(a, sa, z);
            CHECK(std::fabs(z[0] - 1.0f) < 1e-6f, "attack 0: the first sample is at full level: %f", z[0]);
            CHECK(z[1] <= z[0] && z[1] > 0.99f, "attack 0: the tail starts at once: %f", z[1]);
            // The same note a second time, and attack 0 after a ramp that had not finished.
            chTrigger(sa);
            std::vector<float> z2(1024, 1.0f);
            run(a, sa, z2);
            CHECK(std::fabs(z2[0] - 1.0f) < 1e-6f, "attack 0 again: %f", z2[0]);
            ChSettings b = a;
            b.envAttack = 100;  // 2 s ramp, only started
            ChState sb;
            chTrigger(sb);
            std::vector<float> w(64, 1.0f);
            run(b, sb, w);
            CHECK(w[0] < 0.01f, "attack 2 s: ramps from 0: %f", w[0]);
            std::vector<float> w2(64, 1.0f);
            run(a, sb, w2);
            CHECK(w2[0] > 0.5f, "turned to attack 0 in the middle of a ramp: the level is whole at once: %f", w2[0]);
        }
        // Triggered again: the envelope starts over.
        chTrigger(st2);
        std::vector<float> z(320, 1.0f);
        run(s, st2, z);
        CHECK(z[0] < 0.05f && z[319] > 0.2f, "a new note restarts the ramp");
    }
    // DRIVE (V1.26): unity for small signals at AMOUNT 0 and flat to 20 kHz, the nominal peak kept at any AMOUNT, a hot input
    // held near it, and it aliases far less than the same curve at the sample rate.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_DRIVE;
        s.driveAmount = 0;
        for (float hz : {40.0f, 200.0f, 1000.0f, 4000.0f, 8000.0f, 16000.0f, 20000.0f}) CHECK(std::fabs(gainDb(s, hz, 0.01f)) < 0.05, "drive 0: unity gain at %.0f Hz: %f", hz, gainDb(s, hz, 0.01f));
        for (uint8_t amt : {30, 60, 100}) {
            s.driveAmount = amt;
            ChState st;
            auto x = sine(1000, kChRef, 8820);
            run(s, st, x);
            float peak = 0;
            for (size_t i = 3000; i < x.size(); i++) peak = std::fmax(peak, std::fabs(x[i]));
            CHECK(peak / kChRef > 0.97f && peak / kChRef < 1.15f, "AMOUNT %u: a hit at the nominal peak keeps it (within the halfbands' ripple on a clipped wave): %f", amt, peak / kChRef);
        }
        s.driveAmount = 100;
        {
            ChState st;
            auto x = sine(1000, 1.0f, 8820);  // 17 dB over the nominal peak
            run(s, st, x);
            float peak = 0;
            for (size_t i = 3000; i < x.size(); i++) peak = std::fmax(peak, std::fabs(x[i]));
            CHECK(peak / kChRef < 1.5f, "full drive holds a hot input near the nominal peak (the halfbands ring on the near-square wave it makes, as any band-limited square does): %f", peak / kChRef);
        }
        // Harmonics: a sine at 7 kHz driven hard: the 5th harmonic (35 kHz) folds to 9.1 kHz at the sample rate.
        s.driveAmount = 60;
        const float g = chDriveGain(60), norm = chDriveNorm(g, 0.0f);
        auto a = sine(7000, 2.0f * kChRef, 44100), naive = a;
        for (auto& v : naive) v = chShape(v * g) * norm;
        ChState st2;
        run(s, st2, a);
        const double over = binHann(a, 9100, 20000), plain = binHann(naive, 9100, 20000), fund = binHann(a, 7000, 20000);
        std::printf("   DRIVE 60 on a 7 kHz sine 6 dB over the nominal peak: the fold at 9.1 kHz %.1f dB (at the sample rate %.1f dB)\n", 20.0 * std::log10(over / fund), 20.0 * std::log10(plain / fund));
        CHECK(over < plain * 0.0001, "oversampling: the folded harmonic is at least 80 dB lower: %g vs %g", over, plain);
        CHECK(fund > 0.4 * kChRef, "the fundamental is still there: %g", fund);
        // The delay of the oversampling filters is five samples.
        ChSettings d = chDefaults();
        d.on = 1u << CH_DRIVE;
        d.driveAmount = 0;
        ChState st3;
        std::vector<float> imp(64, 0.0f);
        imp[0] = 0.01f;
        run(d, st3, imp);
        size_t peakAt = 0;
        for (size_t i = 0; i < imp.size(); i++)
            if (std::fabs(imp[i]) > std::fabs(imp[peakAt])) peakAt = i;
        CHECK(peakAt == 5, "the drive delays by 5 samples: %zu", peakAt);
    }
    // COMP: reduction by the threshold and ratio, nothing below the threshold, makeup, and the sidechain.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_COMP;
        s.compThresh = 67;  // -19.8 dB
        s.compRatio = 6;    // 4:1
        s.compAttack = 20;
        s.compRelease = 30;
        s.compMakeup = 0;
        const double loud = gainDb(s, 1000, 1.0f), quiet = gainDb(s, 1000, 0.05f);
        CHECK(std::fabs(loud + 14.85) < 2.0, "4:1 over a threshold of -19.8 dB: about -14.9 dB: %f", loud);
        CHECK(std::fabs(quiet) < 0.3, "below the threshold nothing changes: %f", quiet);
        s.compMakeup = 20;
        CHECK(std::fabs(gainDb(s, 1000, 0.05f) - 6.0) < 0.3, "makeup of 6 dB: %f", gainDb(s, 1000, 0.05f));
        s.compMakeup = 0;
        s.compRatio = 0;  // 1:1
        CHECK(std::fabs(gainDb(s, 1000, 1.0f)) < 0.3, "ratio 1:1 does nothing");
        // Sidechain: a loud buffer ducks a quiet one.
        s.compRatio = 13;  // 20:1
        ChState st;
        auto main = sine(500, 0.05f, 44100);
        auto side = sine(100, 1.0f, 44100);
        const double before = rms(main, 20000);
        run(s, st, main, nullptr, &side);
        CHECK(rms(main, 20000) < before * 0.3, "the sidechain ducks the layer: %g of %g", rms(main, 20000), before);
        // The release: after the loud part the gain comes back.
        std::vector<float> quietAgain = sine(500, 0.05f, 44100 * 2);
        std::vector<float> silent(44100 * 2, 0.0f);
        run(s, st, quietAgain, nullptr, &silent);
        CHECK(rms(std::vector<float>(quietAgain.end() - 4410, quietAgain.end()), 0) > 0.05 * 0.707 * 0.9, "the gain comes back after the release");
        // Stereo: both channels get the same gain.
        ChState st2;
        std::vector<float> L = sine(1000, 1.0f, 8820), R = sine(1000, 0.5f, 8820);
        s.compRatio = 6;
        run(s, st2, L, &R);
        CHECK(std::fabs(rms(R, 6000) / rms(L, 6000) - 0.5) < 0.01, "stereo link: the ratio of the channels is kept: %f", rms(R, 6000) / rms(L, 6000));
    }
    // The order is fixed: ENV before DRIVE before FILTER (a decaying 1 kHz sine through a LP at 200 Hz is quieter than the ENV alone).
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_ENV) | (1u << CH_FILTER);
        s.filterCutoff = idxOfHz(200);
        ChState st;
        chTrigger(st);
        auto x = sine(1000, 0.5f, 4410);
        run(s, st, x);
        ChSettings e = chDefaults();
        e.on = 1u << CH_ENV;
        ChState st2;
        chTrigger(st2);
        auto y = sine(1000, 0.5f, 4410);
        run(e, st2, y);
        CHECK(rms(x, 1000) < rms(y, 1000) * 0.2, "blocks run together");
    }
    // Stereo and mono go through the same chain: each channel as the mono one.
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_FILTER) | (1u << CH_EQ) | (1u << CH_DRIVE);
        s.eqGain = 48;
        ChState a, b;
        auto m = sine(700, 0.4f, 3200), L = m, R = m;
        run(s, a, m);
        run(s, b, L, &R);
        CHECK(memcmp(m.data(), L.data(), m.size() * sizeof(float)) == 0 && memcmp(m.data(), R.data(), m.size() * sizeof(float)) == 0, "stereo channels equal the mono run");
    }
    // NaN and infinity do not stay: the chain recovers.
    {
        ChSettings s = chDefaults();
        s.on = (1u << CH_FILTER) | (1u << CH_EQ) | (1u << CH_DRIVE) | (1u << CH_COMP) | (1u << CH_ENV);
        ChState st;
        chTrigger(st);
        std::vector<float> x = sine(1000, 0.3f, 3200);
        x[100] = std::nanf("");
        x[200] = INFINITY;
        x[300] = -INFINITY;
        run(s, st, x);
        bool ok = true;
        for (float v : x) ok = ok && std::isfinite(v);
        CHECK(ok, "no non-number leaves the strip");
        chTrigger(st);  // a new note (the first one's envelope has decayed)
        std::vector<float> y = sine(1000, 0.3f, 8820);
        run(s, st, y);
        CHECK(rms(y, 4000) > 0.01 && std::isfinite(rms(y, 4000)), "and the chain still makes sound afterwards: %g", rms(y, 4000));
    }
    // Changing a setting changes the response within a few milliseconds (the filter glides there).
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_FILTER;
        s.filterCutoff = idxOfHz(500);
        ChState st;
        auto a = sine(4000, 0.3f, 4410);
        run(s, st, a);
        const double low = rms(a, 2000);
        s.filterCutoff = 100;
        auto b = sine(4000, 0.3f, 4410);
        run(s, st, b);
        CHECK(rms(b, 2000) > low * 10.0, "opening the filter lets the 4 kHz through");
    }
    // IMAGE: width, bass mono, spread.
    {
        ChSettings s = chDefaults();
        s.on = 1u << CH_IMAGE;
        // WIDTH 50 (100 %) leaves a stereo pair alone; 0 makes it mono; 100 doubles the side.
        auto L = sine(500, 0.4f, 3200), R = sine(700, 0.4f, 3200);
        auto L0 = L, R0 = R;
        ChState st;
        CHECK(run(s, st, L, &R), "a stereo layer stays stereo");
        double dmax = 0;
        for (size_t i = 0; i < L.size(); i++) dmax = std::fmax(dmax, std::fmax(std::fabs(L[i] - L0[i]), std::fabs(R[i] - R0[i])));
        CHECK(dmax < 1e-6, "width 100 percent changes nothing: %g", dmax);
        s.imgWidth = 0;
        L = L0;
        R = R0;
        ChState st2;
        run(s, st2, L, &R);
        dmax = 0;
        for (size_t i = 0; i < L.size(); i++) dmax = std::fmax(dmax, std::fabs(L[i] - R[i]));
        bool mid = true;
        for (size_t i = 0; i < L.size(); i++) mid = mid && (std::fabs(L[i] - 0.5f * (L0[i] + R0[i])) < 1e-6f);
        CHECK(dmax < 1e-6 && mid, "width 0 is the mono sum");
        s.imgWidth = 100;
        L = L0;
        R = R0;
        ChState st3;
        run(s, st3, L, &R);
        bool twice = true;
        for (size_t i = 0; i < L.size(); i++) twice = twice && (std::fabs((L[i] - R[i]) - 2.0f * (L0[i] - R0[i])) < 1e-5f) && (std::fabs((L[i] + R[i]) - (L0[i] + R0[i])) < 1e-5f);
        CHECK(twice, "width 200 percent doubles the side and keeps the middle");
        // BASS MONO: an out-of-phase low tone disappears, an out-of-phase high tone stays, a mono signal is untouched.
        s.imgWidth = 50;
        s.imgBass = 100;  // 400 Hz
        CHECK(std::fabs(chBassHz(100) - 400.0f) < 0.5f && std::fabs(chBassHz(1) - 40.93f) < 0.2f, "bass scale");
        auto low = sine(60, 0.4f, 44096), lowR = low;
        for (auto& v : lowR) v = -v;
        ChState st4;
        run(s, st4, low, &lowR);
        CHECK(rms(low, 20000) < 0.01 && rms(lowR, 20000) < 0.01, "an anti-phase 60 Hz tone becomes mono (and so silent here): %g", rms(low, 20000));
        auto hi = sine(4000, 0.4f, 44096), hiR = hi;
        for (auto& v : hiR) v = -v;
        const double hiIn = rms(hi, 20000);
        ChState st5;
        run(s, st5, hi, &hiR);
        CHECK(std::fabs(rms(hi, 20000) / hiIn - 1.0) < 0.02 && hi[30000] * hiR[30000] < 0.0f, "an anti-phase 4 kHz tone keeps its side: %g", rms(hi, 20000) / hiIn);
        auto mono = sine(150, 0.4f, 3200), monoR = mono, mono0 = mono;
        ChState st6;
        run(s, st6, mono, &monoR);
        double mm = 0;
        for (size_t i = 0; i < mono.size(); i++) mm = std::fmax(mm, std::fmax(std::fabs(mono[i] - mono0[i]), std::fabs(monoR[i] - mono0[i])));
        CHECK(mm < 1e-5, "a mono signal comes out as it went in: %g", mm);
        // The low part is the mono sum: a 60 Hz tone in the left channel only comes out half in each.
        auto leftOnly = sine(60, 0.4f, 44096);
        std::vector<float> silence(44096, 0.0f);
        const double leftIn = rms(leftOnly, 20000);
        ChState st7;
        run(s, st7, leftOnly, &silence);
        CHECK(std::fabs(rms(leftOnly, 20000) / leftIn - 0.5) < 0.03 && std::fabs(rms(silence, 20000) / leftIn - 0.5) < 0.03, "a 60 Hz tone on one side is shared: %g %g", rms(leftOnly, 20000) / leftIn, rms(silence, 20000) / leftIn);
        // SPREAD: a mono layer becomes a pair with the same level and less correlation; the stereo flag is returned.
        ChSettings sp = chDefaults();
        sp.on = 1u << CH_IMAGE;
        sp.imgSpread = 100;
        std::vector<float> noise(44096);
        uint32_t seed = 12345;
        for (auto& v : noise) {
            seed = seed * 1664525u + 1013904223u;
            v = (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f) * 0.3f;
        }
        auto n0 = noise;
        std::vector<float> nr(noise.size(), 0.0f);
        ChState st8;
        const bool made = run(sp, st8, noise, &nr, nullptr, false);
        CHECK(made, "a mono layer with SPREAD becomes stereo");
        double sl = 0, sr = 0, sx = 0, si = 0;
        for (size_t i = 8000; i < noise.size(); i++) {
            sl += static_cast<double>(noise[i]) * noise[i];
            sr += static_cast<double>(nr[i]) * nr[i];
            sx += static_cast<double>(noise[i]) * nr[i];
            si += static_cast<double>(n0[i]) * n0[i];
        }
        const double corr = sx / std::sqrt(sl * sr), side = std::sqrt(1.0 + 0.64);  // the side at 0.8 of the middle
        CHECK(std::fabs(std::sqrt(sl / si) - side) < 0.06 && std::fabs(std::sqrt(sr / si) - side) < 0.06, "spread: each side is the middle and the side signal: %g %g", std::sqrt(sl / si), std::sqrt(sr / si));
        double monoErr = 0;
        for (size_t i = 0; i < noise.size(); i++) monoErr = std::fmax(monoErr, std::fabs(0.5 * (static_cast<double>(noise[i]) + nr[i]) - n0[i]));
        CHECK(monoErr < 1e-6, "spread: the mono sum is the layer itself: %g", monoErr);
        CHECK(std::fabs(corr) < 0.6, "spread decorrelates the pair: %g", corr);
        sp.imgSpread = 0;
        auto n1 = n0;
        std::vector<float> n1r(n1.size(), 0.0f);
        ChState st9;
        run(sp, st9, n1, &n1r, nullptr, false);
        double dd = 0;
        for (size_t i = 0; i < n1.size(); i++) dd = std::fmax(dd, std::fmax(std::fabs(n1[i] - n0[i]), std::fabs(n1r[i] - n0[i])));
        CHECK(dd < 1e-6, "spread 0: both sides are the mono layer: %g", dd);
        // Without a right buffer the block cannot make a pair: the layer stays mono and the left channel is untouched.
        std::vector<float> m2 = n0;
        ChState st10;
        bool stereoBack = false;
        for (size_t i = 0; i + kBlock <= m2.size(); i += kBlock) stereoBack = chProcess(sp, st10, &m2[i], nullptr, false, nullptr, kBlock, kRate);
        CHECK(!stereoBack && memcmp(m2.data(), n0.data(), (m2.size() / kBlock * kBlock) * sizeof(float)) == 0, "no right buffer: mono stays mono");
        // Blocks before the image see the mono layer once, the image makes it two channels: FILTER then IMAGE.
        ChSettings both = chDefaults();
        both.on = (1u << CH_FILTER) | (1u << CH_IMAGE);
        both.filterCutoff = idxOfHz(500);
        both.imgSpread = 60;
        auto x1 = sine(3000, 0.4f, 44096);
        std::vector<float> x1r(x1.size(), 0.0f);
        ChState st11;
        CHECK(run(both, st11, x1, &x1r, nullptr, false) && rms(x1, 20000) < 0.01 && rms(x1r, 20000) < 0.01, "the filter runs before the image");
    }
    // The parameters as the page shows them.
    {
        ChSettings s = chDefaults();
        // Every parameter of every block: its byte is inside ChSettings, its range holds, stepping stays inside it, the text is 10 characters of legal font.
        const char* legal = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ !#%+,-./:<>?[]_|";
        for (uint8_t b = 0; b < CH_BLOCKS; b++) {
            CHECK(chParamCount(static_cast<ChBlock>(b)) >= 1 && chParamCount(static_cast<ChBlock>(b)) <= 9, "block %u has 1 to 9 parameters", b);
            for (uint8_t i = 0; i < chParamCount(static_cast<ChBlock>(b)); i++) {
                const ChParamInfo& p = chParam(static_cast<ChBlock>(b), i);
                CHECK(p.offset < sizeof(ChSettings) && strlen(p.name) == 10 && p.min <= p.max, "param %u.%u", b, i);
                ChSettings t = s;
                chField(t, p.offset) = p.max;
                chParamStep(t, static_cast<ChBlock>(b), i, true);
                CHECK(chFieldGet(t, p.offset) == p.max, "%u.%u: no step past the top", b, i);
                chField(t, p.offset) = p.min;
                chParamStep(t, static_cast<ChBlock>(b), i, false);
                CHECK(chFieldGet(t, p.offset) == p.min, "%u.%u: no step below the bottom", b, i);
                chParamStep(t, static_cast<ChBlock>(b), i, true);
                CHECK(chFieldGet(t, p.offset) == p.min + 1 || p.max == p.min, "%u.%u: a step up", b, i);
                // Every value of the range has a text of 10 legal characters and a 3 character sign.
                for (int v = p.min; v <= p.max; v++) {
                    chField(t, p.offset) = static_cast<uint8_t>(v);
                    char text[20], sign[8];
                    chParamText(static_cast<ChBlock>(b), i, t, text, sizeof text);
                    chParamSign(static_cast<ChBlock>(b), i, t, sign, sizeof sign);
                    bool ok = (strlen(text) == 10) && (strlen(sign) == 3);
                    for (const char* ch = text; *ch; ch++) ok = ok && (strchr(legal, *ch) != nullptr);
                    for (const char* ch = sign; *ch; ch++) ok = ok && (strchr(legal, *ch) != nullptr);
                    if (!ok) CHECK(false, "text of %u.%u at %d: '%s' '%s'", b, i, v, text, sign);
                }
                CHECK(true, "ok");
            }
        }
        // Some texts.
        char text[20], sign[8];
        s.filterCutoff = 50;
        chParamText(CH_FILTER, 1, s, text, sizeof text);
        chParamSign(CH_FILTER, 1, s, sign, sizeof sign);
        CHECK(strcmp(text, "       632") == 0 && strcmp(sign, " HZ") == 0, "cutoff 50: '%s' '%s'", text, sign);
        s.filterCutoff = 80;
        chParamText(CH_FILTER, 1, s, text, sizeof text);
        chParamSign(CH_FILTER, 1, s, sign, sizeof sign);
        CHECK(strcmp(text, "       5.0") == 0 && strcmp(sign, "KHZ") == 0, "cutoff 80: '%s' '%s'", text, sign);
        s.eqGain = 48;
        chParamText(CH_EQ, 2, s, text, sizeof text);
        CHECK(strcmp(text, "      +6.0") == 0, "eq gain: '%s'", text);
        s.compRatio = 6;
        chParamText(CH_COMP, 1, s, text, sizeof text);
        CHECK(strcmp(text, "     4.0:1") == 0, "ratio: '%s'", text);
        s.envDecay = 100;
        chParamText(CH_ENV, 1, s, text, sizeof text);
        CHECK(strcmp(text, "      HOLD") == 0, "decay hold: '%s'", text);
        s.imgWidth = 50;
        chParamText(CH_IMAGE, 0, s, text, sizeof text);
        CHECK(strcmp(text, "       100") == 0, "width 100 percent: '%s'", text);
        s.imgBass = 0;
        chParamText(CH_IMAGE, 1, s, text, sizeof text);
        CHECK(strcmp(text, "       OFF") == 0, "bass off: '%s'", text);
        s.filterType = 4;
        chParamText(CH_FILTER, 0, s, text, sizeof text);
        CHECK(strcmp(text, "     NOTCH") == 0, "notch: '%s'", text);
        CHECK(strcmp(chBlockName(CH_IMAGE), "IMAGE") == 0 && strcmp(chBlockName(CH_ENV), "ENV") == 0, "block names");
    }
    // The file block.
    {
        ChSettings set[10];
        for (int l = 0; l < 10; l++) {
            set[l] = chDefaults();
            set[l].on = static_cast<uint8_t>(l % 32);
            set[l].filterCutoff = static_cast<uint8_t>(10 * l);
            set[l].compSide = static_cast<uint8_t>(l);
        }
        uint8_t blob[kChFileSize];
        chWriteBlock(set, blob);
        ChSettings back[10];
        CHECK(chReadBlock(back, blob, kChFileSize), "reads what it wrote");
        bool same = true;
        for (int l = 0; l < 10; l++) same = same && (memcmp(&set[l], &back[l], sizeof(ChSettings)) == 0);
        CHECK(same && kChFileSize == 224, "round trip");
        CHECK(!chReadBlock(back, blob, kChFileSize - 1), "too short");
        uint8_t bad[kChFileSize];
        memcpy(bad, blob, kChFileSize);
        bad[4 + 3 * kChSettingBytes + 4] = 9;  // a filter type of 9
        CHECK(!chReadBlock(back, bad, kChFileSize) && back[3].on == chDefaults().on && back[3].filterCutoff == chDefaults().filterCutoff, "an out-of-range value rejects the block and leaves the defaults");
        memcpy(bad, blob, kChFileSize);
        bad[0] = 'X';
        CHECK(!chReadBlock(back, bad, kChFileSize), "wrong marker");
        memcpy(bad, blob, kChFileSize);
        bad[3] = 2;
        CHECK(!chReadBlock(back, bad, kChFileSize), "unknown version");
        memcpy(bad, blob, kChFileSize);
        bad[4] = 64;  // a block bit that does not exist
        CHECK(!chReadBlock(back, bad, kChFileSize), "an unknown block switch rejects the block");
    }
    testGlides();
    testV126();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
