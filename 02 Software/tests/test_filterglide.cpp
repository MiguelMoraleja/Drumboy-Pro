// Host-side tests for FILTER 1 and 2 in the audio path (FilterGlide.h, V1.23): at rest the state-variable filter has
// the response of the biquads the FILTER page draws (FilterCurve.h, computed here in double precision); the cutoff, Q and DRIVE glide; a jump of the
// cutoff (the jog wheel), a TYPE change and a SLOPE change leave far less click energy than the V1.22 way (coefficients
// written at once, TYPE through the dry signal); a TYPE and a SLOPE written one after the other make one crossfade.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "FilterGlide.h"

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

// The V1.22 filter: direct form I biquads designed by filterDesign(), coefficients replaced at once.
struct OldFilter {
    BiquadCoef s[2];
    uint8_t n = 1;
    double x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0};
    void design(uint8_t type_, uint8_t slope_, float hz_, float q_) { n = filterDesign(type_, slope_, hz_, q_, kRate, s[0], s[1]); }
    float run(float x_) {
        double v = x_;
        for (uint8_t i = 0; i < n; i++) {
            const BiquadCoef& c = s[i];
            const double y = c.b0 * v + c.b1 * x1[i] + c.b2 * x2[i] - c.a1 * y1[i] - c.a2 * y2[i];
            x2[i] = x1[i], x1[i] = v, y2[i] = y1[i], y1[i] = y;
            v = y;
        }
        return static_cast<float>(v);
    }
};

// The same design in double precision: what filterDesign() means. (In float, 1 - cos w loses most of its digits at
// low cutoffs: at 25 Hz the V1.22 biquads were up to 7 % off their own curve; the state-variable form is not.)
struct ExactFilter {
    double b[2][3], a[2][2];
    uint8_t n = 1;
    double x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0};
    void section(int i_, uint8_t type_, double hz_, double q_) {
        const double w = 6.283185307179586 * hz_ / kRate, cs = std::cos(w), alpha = std::sin(w) / (2.0 * q_);
        const double omc = 2.0 * std::sin(w / 2.0) * std::sin(w / 2.0);  // 1 - cos w, exact
        const double a0 = 1.0 + alpha;
        double b0, b1, b2;
        switch (type_) {
            case 1: b0 = omc * 0.5, b1 = omc, b2 = omc * 0.5; break;
            case 2: b0 = (1.0 + cs) * 0.5, b1 = -(1.0 + cs), b2 = (1.0 + cs) * 0.5; break;
            case 3: b0 = alpha, b1 = 0.0, b2 = -alpha; break;
            default: b0 = 1.0, b1 = -2.0 * cs, b2 = 1.0; break;
        }
        b[i_][0] = b0 / a0, b[i_][1] = b1 / a0, b[i_][2] = b2 / a0, a[i_][0] = -2.0 * cs / a0, a[i_][1] = (1.0 - alpha) / a0;
    }
    void design(uint8_t type_, uint8_t slope_, double hz_, double q_) {
        if (hz_ > 0.45 * kRate) hz_ = 0.45 * kRate;
        const bool band = (type_ >= 3);
        n = 1;
        if (slope_ == 0) {
            if (band) {
                section(0, type_, hz_, q_ * 0.5);
            } else {
                const double k = std::tan(3.141592653589793 * hz_ / kRate), inv = 1.0 / (1.0 + k);
                a[0][0] = (k - 1.0) * inv, a[0][1] = 0.0;
                if (type_ == 1) b[0][0] = k * inv, b[0][1] = k * inv;
                else b[0][0] = inv, b[0][1] = -inv;
                b[0][2] = 0.0;
            }
        } else if (slope_ == 1) {
            section(0, type_, hz_, q_);
        } else {
            n = 2;
            if (band) section(0, type_, hz_, q_), section(1, type_, hz_, q_);
            else section(0, type_, hz_, kFilterStage1Q), section(1, type_, hz_, q_ * kFilterStage2QScale);
        }
    }
    float run(float x_) {
        double v = x_;
        for (uint8_t i = 0; i < n; i++) {
            const double y = b[i][0] * v + b[i][1] * x1[i] + b[i][2] * x2[i] - a[i][0] * y1[i] - a[i][1] * y2[i];
            x2[i] = x1[i], x1[i] = v, y2[i] = y1[i], y1[i] = y;
            v = y;
        }
        return static_cast<float>(v);
    }
};

// Click energy: the peak of the signal above 10 kHz (four 2nd-order high-pass sections), skipping the first 20 ms.
static float clickPeak(const std::vector<float>& y_) {
    BiquadCoef hp;
    filterDesignSection(2, 10000.0f, 0.707f, kRate, hp);
    double x1[4] = {0}, x2[4] = {0}, y1[4] = {0}, y2[4] = {0};
    float peak = 0.0f;
    for (size_t n = 0; n < y_.size(); n++) {
        double v = y_[n];
        for (int i = 0; i < 4; i++) {
            const double o = hp.b0 * v + hp.b1 * x1[i] + hp.b2 * x2[i] - hp.a1 * y1[i] - hp.a2 * y2[i];
            x2[i] = x1[i], x1[i] = v, y2[i] = y1[i], y1[i] = o;
            v = o;
        }
        if (n > 882) peak = std::fmax(peak, static_cast<float>(std::fabs(v)));
    }
    return peak;
}

// Runs n_ samples of a sine through a glide filter whose targets change per block (setter_(block, type, slope, hz, q)).
template <typename F>
static std::vector<float> runGlide(FilterGlide& g_, int blocks_, float sineHz_, F setter_) {
    std::vector<float> out;
    float buf[kBlock];
    for (int b = 0; b < blocks_; b++) {
        uint8_t type = 1, slope = 1;
        float hz = 1000.0f, q = 0.7f, drive = 0.0f;
        setter_(b, type, slope, hz, q, drive);
        glideBlock(g_, type, slope, hz, q, drive);
        for (int i = 0; i < kBlock; i++) buf[i] = 0.5f * std::sin(6.2831853f * sineHz_ * static_cast<float>(b * kBlock + i) / kRate);
        glideRun(g_, 0, buf, buf, kBlock);
        for (int i = 0; i < kBlock; i++) out.push_back(buf[i]);
    }
    return out;
}

static void testResponseAtRest() {
    // An impulse through both, every TYPE and SLOPE, cutoffs and Qs across the range.
    const float hzs[] = {25.0f, 120.0f, 1000.0f, 6000.0f, 18000.0f};
    const float qs[] = {0.70f, 1.6f, 3.0f, 5.5f};
    float worst = 0.0f;
    for (uint8_t type = 1; type <= 4; type++) {
        for (uint8_t slope = 0; slope <= 2; slope++) {
            for (float hz : hzs) {
                for (float q : qs) {
                    FilterGlide g;
                    glideInit(g, kRate, kBlock);
                    ExactFilter o;
                    o.design(type, slope, hz, q);
                    float peak = 0.0f, diff = 0.0f;
                    float buf[kBlock];
                    for (int b = 0; b < 256; b++) {
                        glideBlock(g, type, slope, hz, q, 0.0f);
                        for (int i = 0; i < kBlock; i++) buf[i] = ((b == 0) && (i == 0)) ? 1.0f : 0.0f;
                        float ref[kBlock];
                        for (int i = 0; i < kBlock; i++) ref[i] = o.run(buf[i]);
                        glideRun(g, 1, buf, buf, kBlock);
                        for (int i = 0; i < kBlock; i++) {
                            peak = std::fmax(peak, std::fabs(ref[i]));
                            diff = std::fmax(diff, std::fabs(ref[i] - buf[i]));
                        }
                    }
                    const float rel = diff / std::fmax(peak, 1e-6f);
                    worst = std::fmax(worst, rel);
                    CHECK(rel < 2e-3f, "type %d slope %d %.0f Hz Q %.2f: impulse responses differ by %.2e of the peak", type, slope, hz, q, rel);
                }
            }
        }
    }
    std::printf("   at rest, worst difference to the biquads: %.1e of the impulse response's peak\n", worst);
    // A type outside 1..4 passes the signal.
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    glideBlock(g, 0, 1, 1000.0f, 0.7f, 0.0f);
    float buf[kBlock];
    for (int i = 0; i < kBlock; i++) buf[i] = 0.01f * static_cast<float>(i);
    glideRun(g, 0, buf, buf, kBlock);
    bool same = true;
    for (int i = 0; i < kBlock; i++) same = same && (buf[i] == 0.01f * static_cast<float>(i));
    CHECK(same, "type 0 passes the signal");
}

static void testGlides() {
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    glideBlock(g, 1, 1, 200.0f, 0.7f, 0.0f);
    CHECK(std::fabs(exp2f(g.logHz) - 200.0f) < 0.01f, "the first block starts at the target: %f", exp2f(g.logHz));
    // 200 Hz -> 8 kHz: every block moves up, by at most 0.15 octave, and arrives
    float last = g.logHz, biggest = 0.0f;
    int blocks = 0;
    while ((std::fabs(exp2f(g.logHz) - 8000.0f) > 8.0f) && (blocks < 1000)) {
        glideBlock(g, 1, 1, 8000.0f, 0.7f, 0.0f);
        CHECK(g.logHz >= last, "moves one way");
        biggest = std::fmax(biggest, g.logHz - last);
        last = g.logHz;
        blocks++;
    }
    const float ms = static_cast<float>(blocks * kBlock) * 1000.0f / kRate;
    CHECK(biggest <= kGlideMaxOctaves + 1e-5f, "at most %.2f octave a block: %f", kGlideMaxOctaves, biggest);
    CHECK((ms > 20.0f) && (ms < 120.0f), "5.3 octaves arrive in a glide, not at once and not slowly: %.1f ms", ms);
    std::printf("   200 Hz -> 8 kHz within 0.1 %%: %.1f ms\n", ms);
    // one jog wheel click (one step of the table, 1.0 -> 1.1 kHz) arrives within about 35 ms
    glideInit(g, kRate, kBlock);
    glideBlock(g, 1, 1, 1000.0f, 0.7f, 0.0f);
    blocks = 0;
    while ((std::fabs(exp2f(g.logHz) - 1100.0f) > 1.1f) && (blocks < 1000)) glideBlock(g, 1, 1, 1100.0f, 0.7f, 0.0f), blocks++;
    const float clickMs = static_cast<float>(blocks * kBlock) * 1000.0f / kRate;
    CHECK((clickMs > 5.0f) && (clickMs < 70.0f), "one step: %.1f ms", clickMs);
    // Q and DRIVE glide and arrive exactly
    for (int b = 0; b < 400; b++) glideBlock(g, 1, 1, 1100.0f, 5.5f, 100.0f);
    CHECK((g.q == 5.5f) && (g.drive == 100.0f), "Q %f and DRIVE %f arrive", g.q, g.drive);
    // after a reset (running false) the next block starts at the targets again
    g.running = false;
    glideBlock(g, 2, 0, 50.0f, 0.7f, 0.0f);
    CHECK((std::fabs(exp2f(g.logHz) - 50.0f) < 0.01f) && (g.drive == 0.0f) && !g.fading, "a reset starts at the targets");
}

static void testCutoffJumpClicks() {
    // A 24 dB low-pass at high resonance on a 220 Hz sine; the cutoff jumps 400 Hz <-> 3 kHz every 50 ms (a fast turn of
    // the jog wheel or a song load).
    auto hzAt = [](int b_) { return ((b_ / 69) % 2) ? 3000.0f : 400.0f; };
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    const auto yNew = runGlide(g, 1400, 220.0f, [&](int b_, uint8_t& t_, uint8_t& s_, float& hz_, float& q_, float&) {
        t_ = 1, s_ = 2, hz_ = hzAt(b_), q_ = 3.0f;
    });
    OldFilter o;
    std::vector<float> yOld;
    for (int b = 0; b < 1400; b++) {
        o.design(1, 2, hzAt(b), 3.0f);
        for (int i = 0; i < kBlock; i++) yOld.push_back(o.run(0.5f * std::sin(6.2831853f * 220.0f * static_cast<float>(b * kBlock + i) / kRate)));
    }
    const float pNew = clickPeak(yNew), pOld = clickPeak(yOld);
    std::printf("   cutoff jumps: click peak above 10 kHz %.2e (V1.22: %.2e, %.1f dB less)\n", pNew, pOld, 20.0f * std::log10(pOld / std::fmax(pNew, 1e-12f)));
    CHECK(pNew < 0.1f * pOld, "at least 20 dB less click energy: %e against %e", pNew, pOld);
    CHECK(pNew < 1e-3f, "below -60 dBFS: %e", pNew);
}

static void testTypeAndSlopeChanges() {
    // TYPE low-pass -> band-pass -> high-pass -> notch and SLOPE 12 -> 24 -> 6, on a 600 Hz sine, cutoff 900 Hz
    auto setting = [](int b_, uint8_t& t_, uint8_t& s_) {
        const int step = b_ / 140;  // every 100 ms
        static const uint8_t types[] = {1, 3, 2, 4, 1, 1, 2, 2};
        static const uint8_t slopes[] = {1, 1, 1, 1, 2, 0, 0, 2};
        t_ = types[step % 8], s_ = slopes[step % 8];
    };
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    int fades = 0;
    bool wasFading = false;
    std::vector<float> yNew;
    float buf[kBlock];
    for (int b = 0; b < 1120; b++) {
        uint8_t t, s;
        setting(b, t, s);
        glideBlock(g, t, s, 900.0f, 1.2f, 0.0f);
        if (g.fading && !wasFading) fades++;
        wasFading = g.fading;
        for (int i = 0; i < kBlock; i++) buf[i] = 0.5f * std::sin(6.2831853f * 600.0f * static_cast<float>(b * kBlock + i) / kRate);
        glideRun(g, 0, buf, buf, kBlock);
        for (int i = 0; i < kBlock; i++) yNew.push_back(buf[i]);
    }
    CHECK(fades == 7, "one crossfade per change: %d", fades);
    // V1.22: a SLOPE change took the new coefficients at once; a TYPE change faded WET out and DRY in (the unfiltered
    // sine), switched, and faded back (kChangeVal steps of the transition timer; here 5 ms each way)
    OldFilter o;
    std::vector<float> yOld;
    uint8_t lastT = 1;
    int fadeLeft = 0;
    for (int b = 0; b < 1120; b++) {
        uint8_t t, s;
        setting(b, t, s);
        if (t != lastT) fadeLeft = 14, lastT = t;
        o.design(t, s, 900.0f, 1.2f);
        for (int i = 0; i < kBlock; i++) {
            const float x = 0.5f * std::sin(6.2831853f * 600.0f * static_cast<float>(b * kBlock + i) / kRate);
            float w = 1.0f;
            if (fadeLeft > 0) w = std::fabs(static_cast<float>(fadeLeft - 7)) / 7.0f;
            yOld.push_back(w * o.run(x) + (1.0f - w) * x);
        }
        if (fadeLeft > 0) fadeLeft--;
    }
    const float pNew = clickPeak(yNew), pOld = clickPeak(yOld);
    std::printf("   TYPE / SLOPE changes: click peak above 10 kHz %.2e (V1.22: %.2e, %.1f dB less)\n", pNew, pOld, 20.0f * std::log10(pOld / std::fmax(pNew, 1e-12f)));
    CHECK(pNew < 0.1f * pOld, "at least 20 dB less: %e against %e", pNew, pOld);
    // the crossfade ends: the filter then is the new structure alone, as at rest
    CHECK(!g.fading && (g.cur.kind == 3) && (g.cur.out == 2), "ends on the last setting (high-pass, 24 dB)");
}

static void testOneCrossfadeForALoad() {
    // a song load writes TYPE, then SLOPE in the next block: one crossfade, to both
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    glideBlock(g, 1, 1, 1000.0f, 0.7f, 0.0f);
    glideBlock(g, 2, 1, 1000.0f, 0.7f, 0.0f);  // TYPE written
    CHECK(!g.fading, "not taken in the block it was written");
    glideBlock(g, 2, 2, 1000.0f, 0.7f, 0.0f);  // SLOPE written next
    CHECK(!g.fading, "still moving");
    glideBlock(g, 2, 2, 1000.0f, 0.7f, 0.0f);
    CHECK(g.fading && (g.type == 2) && (g.slope == 2), "one crossfade to both");
    // a change during a crossfade waits for it to end
    glideBlock(g, 3, 2, 1000.0f, 0.7f, 0.0f);
    glideBlock(g, 3, 2, 1000.0f, 0.7f, 0.0f);
    CHECK(g.type == 2, "waits while a crossfade runs");
    int b = 0;
    while ((g.type != 3) && (b < 200)) glideBlock(g, 3, 2, 1000.0f, 0.7f, 0.0f), b++;
    const float ms = static_cast<float>((b + 2) * kBlock) * 1000.0f / kRate;
    CHECK((g.type == 3) && (ms < 30.0f), "then is taken: after %.1f ms", ms);
}

static void testDriveRamp() {
    // DRIVE 0 -> 100 on a steady 0.3 signal (DC): the output rises without a step bigger than the ramp's
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    float prev = 0.3f, biggest = 0.0f;
    float buf[kBlock];
    for (int b = 0; b < 200; b++) {
        glideBlock(g, 1, 1, 18000.0f, 0.7f, (b < 10) ? 0.0f : 100.0f);
        for (int i = 0; i < kBlock; i++) buf[i] = 0.3f;
        glideRun(g, 0, buf, buf, kBlock);
        for (int i = 0; i < kBlock; i++) {
            if (b > 20) biggest = std::fmax(biggest, std::fabs(buf[i] - prev));
            prev = buf[i];
        }
    }
    CHECK(biggest < 0.01f, "DRIVE ramps: largest step %f", biggest);
    CHECK(std::fabs(prev - softKneeClip(0.3f * 5.0f)) < 1e-3f, "arrives at the V1.22 drive: %f", prev);
}

// The stems (StemSplit.h): copies of the states, each fed one part of the input and run with glideRunWith() and
// glideFollow(), add up to the filter fed the whole (DRIVE 0), through glides, TYPE / SLOPE crossfades and restarts.
static void testCopiesAddUp() {
    FilterGlide g;
    glideInit(g, kRate, kBlock);
    GlideChannel cc[3][2], co[3][2];
    for (int k = 0; k < 3; k++)
        for (int c = 0; c < 2; c++) glideClear(cc[k][c]), glideClear(co[k][c]);
    static const uint8_t types[] = {1, 3, 2, 4, 1, 1, 2, 2};
    static const uint8_t slopes[] = {1, 1, 1, 1, 2, 0, 0, 2};
    double worst = 0.0, level = 0.0;
    bool active = true;
    int events[3] = {0, 0, 0};
    for (int b = 0; b < 3000; b++) {
        const int step = b / 90;
        if ((b % 700) == 650) active = false;  // switched off for a moment: the next start clears the states
        if ((b % 700) == 0) active = true;
        if (!active) {
            g.running = false;
            continue;
        }
        const float hz = 300.0f * std::exp2(4.0f * (0.5f + 0.5f * std::sin(0.013f * b)));  // a slow sweep
        glideBlock(g, types[step % 8], slopes[step % 8], hz, 0.7f + 0.3f * (step % 4), 0.0f);
        events[g.event]++;
        for (int k = 0; k < 3; k++) glideFollow(g, cc[k], co[k]);
        float in[3][2][kBlock], sumIn[2][kBlock], out[2][kBlock], part[2][kBlock];
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < kBlock; i++) {
                const float t = static_cast<float>(b * kBlock + i) / kRate;
                in[0][c][i] = 0.3f * std::sin(6.2831853f * (220.0f + 100.0f * c) * t);
                in[1][c][i] = ((b * kBlock + i) % 97 < 3) ? 0.8f : 0.0f;  // clicks
                in[2][c][i] = 0.2f * std::sin(6.2831853f * 3100.0f * t + c);
                sumIn[c][i] = in[0][c][i] + in[1][c][i] + in[2][c][i];
            }
            glideRun(g, static_cast<uint8_t>(c), sumIn[c], out[c], kBlock);
        }
        float sum[2][kBlock] = {};
        for (int k = 0; k < 3; k++) {
            for (int c = 0; c < 2; c++) {
                glideRunWith(g, cc[k][c], co[k][c], in[k][c], part[c], kBlock);
                for (int i = 0; i < kBlock; i++) sum[c][i] += part[c][i];
            }
        }
        for (int c = 0; c < 2; c++) {
            for (int i = 0; i < kBlock; i++) {
                worst = std::fmax(worst, std::fabs(static_cast<double>(sum[c][i] - out[c][i])));
                level = std::fmax(level, std::fabs(static_cast<double>(out[c][i])));
            }
        }
    }
    CHECK(worst < 2e-5 * level, "the copies add up to the filter: worst %.3g (level %.3g)", worst, level);
    CHECK((events[1] >= 4) && (events[2] >= 20), "starts %d, structure changes %d", events[1], events[2]);
}

int main() {
    testCopiesAddUp();
    testResponseAtRest();
    testGlides();
    testCutoffJumpClicks();
    testTypeAndSlopeChanges();
    testOneCrossfadeForALoad();
    testDriveRamp();
    std::printf("test_filterglide: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
