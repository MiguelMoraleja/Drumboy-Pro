// Host-side tests for the stems' copy kernels (Core/Library/Global/StemCopy.h).
//
// 1. EQ: six bands of shelves and peaks (some off), band by band on both channels, against the module's sample-by-sample
//    code (processEqBiquadRight without its anti-denormal offset), block after block with moving input: no further from
//    the exact (double) response than the module's own rounding (a 30 Hz band in float is about -65 dB from exact, as
//    the module is: backlog 84).
// 2. EQ at rest: after the input stops, every copy state falls below the stems' rest threshold (kStemRest); with the
//    module's anti-denormal offset a 30 Hz low shelf never does (why the copies ran on for ever, backlog 84).
// 3. Filters: every TYPE and SLOPE, the cutoff swept by an LFO, the Q and DRIVE moving, TYPE / SLOPE changes that
//    crossfade: a copy run from the block's table (glideTableMake, glideCopyPair) against the filter's own glideRun.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

#include "StemCopy.h"

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                                    \
    do {                                                                    \
        ++checks;                                                           \
        if (!(cond)) {                                                      \
            ++failures;                                                     \
            std::printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond);     \
            std::printf(__VA_ARGS__);                                       \
            std::printf("\n");                                              \
        }                                                                   \
    } while (0)

const uint16_t N = 32;  // I2S_BLOCK_SIZE
const float kRate = 44100.0f;
const float kStemRest = 1.0e-15f;  // ControllerStems.cpp

struct Band {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};

// RBJ cookbook: 0 low shelf, 1 high shelf, 2 peak.
static Band design(int kind_, float hz_, float db_, float q_) {
    const float A = std::pow(10.0f, db_ / 40.0f), w = 2.0f * 3.14159265f * hz_ / kRate, cw = std::cos(w), sw = std::sin(w);
    Band b;
    float a0, b0, b1, b2, a1, a2;
    if (kind_ == 2) {
        const float alpha = sw / (2.0f * q_);
        b0 = 1 + alpha * A, b1 = -2 * cw, b2 = 1 - alpha * A, a0 = 1 + alpha / A, a1 = -2 * cw, a2 = 1 - alpha / A;
    } else {
        const float alpha = sw / 2.0f * std::sqrt(2.0f), sA = 2.0f * std::sqrt(A) * alpha;
        if (kind_ == 0) {
            b0 = A * ((A + 1) - (A - 1) * cw + sA), b1 = 2 * A * ((A - 1) - (A + 1) * cw), b2 = A * ((A + 1) - (A - 1) * cw - sA);
            a0 = (A + 1) + (A - 1) * cw + sA, a1 = -2 * ((A - 1) + (A + 1) * cw), a2 = (A + 1) + (A - 1) * cw - sA;
        } else {
            b0 = A * ((A + 1) + (A - 1) * cw + sA), b1 = -2 * A * ((A - 1) + (A + 1) * cw), b2 = A * ((A + 1) + (A - 1) * cw - sA);
            a0 = (A + 1) - (A - 1) * cw + sA, a1 = 2 * ((A - 1) - (A + 1) * cw), a2 = (A + 1) - (A - 1) * cw - sA;
        }
    }
    b.b0 = b0 / a0, b.b1 = b1 / a0, b.b2 = b2 / a0, b.a1 = a1 / a0, b.a2 = a2 / a0;
    return b;
}

// The module's code (Global.h, processEqBiquadRight), with or without its anti-denormal offset.
static float moduleBand(const Band& f, float* s, float x, float offset_) {
    const float y = (f.b0 * x) + (f.b1 * s[0]) + (f.b2 * s[1]) - (f.a1 * s[2]) - (f.a2 * s[3]) + offset_;
    s[1] = s[0], s[0] = x, s[3] = s[2], s[2] = y;
    return y;
}

static void testEq() {
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    const Band bands[6] = {design(0, 80.0f, 6.0f, 0.7f), design(1, 9000.0f, -4.0f, 0.7f), design(2, 250.0f, -9.0f, 2.0f),
                           design(2, 1200.0f, 5.0f, 0.9f), design(2, 3500.0f, 12.0f, 4.0f), design(2, 30.0f, 3.0f, 1.0f)};
    const bool on[6] = {true, true, true, false, true, true};
    float refS[2][6][4] = {}, cpyS[2][6][4] = {};
    double dS[2][6][4] = {};
    double kernelErr = 0.0, moduleErr = 0.0, level = 0.0;
    for (int blk = 0; blk < 3000; blk++) {
        float l[N], r[N], rl[N], rr[N];
        double dl[N], dr[N];
        const float amp = (blk % 400 < 300) ? 0.6f : 0.0f;  // bursts and silences
        for (uint16_t i = 0; i < N; i++) {
            l[i] = rl[i] = amp * u(rng);
            r[i] = rr[i] = amp * std::sin(0.05f * (blk * N + i));
            dl[i] = l[i], dr[i] = r[i];
        }
        for (uint16_t i = 0; i < N; i++) {
            for (uint8_t k = 0; k < 6; k++) {
                if (!on[k]) continue;
                const Band& f = bands[k];
                rl[i] = moduleBand(f, refS[0][k], rl[i], 0.0f);
                rr[i] = moduleBand(f, refS[1][k], rr[i], 0.0f);
                for (int c = 0; c < 2; c++) {
                    double* h = dS[c][k];
                    double& x = c ? dr[i] : dl[i];
                    const double y = f.b0 * x + f.b1 * h[0] + f.b2 * h[1] - f.a1 * h[2] - f.a2 * h[3];
                    h[1] = h[0], h[0] = x, h[3] = h[2], h[2] = y;
                    x = y;
                }
            }
        }
        for (uint8_t k = 0; k < 6; k++) {
            if (!on[k]) continue;
            const Band& b = bands[k];
            stemEqBandPair(b.b0, b.b1, b.b2, b.a1, b.a2, cpyS[0][k], cpyS[1][k], l, r, N);
        }
        for (uint16_t i = 0; i < N; i++) {
            kernelErr = std::fmax(kernelErr, std::fmax(std::fabs(l[i] - dl[i]), std::fabs(r[i] - dr[i])));
            moduleErr = std::fmax(moduleErr, std::fmax(std::fabs(rl[i] - dl[i]), std::fabs(rr[i] - dr[i])));
            level = std::fmax(level, std::fabs(dl[i]));
        }
    }
    CHECK(level > 0.3, "the test signal comes through (%.3g)", level);
    CHECK(kernelErr <= 1.5 * moduleErr + 1e-6, "band by band, both channels: as close to the exact response as the module (%.3g, the module %.3g, of %.3g)", kernelErr, moduleErr,
          level);
}

static void testEqRest() {
    const Band shelf = design(0, 30.0f, 6.0f, 0.7f);
    float s[4] = {}, m[4] = {};
    float x[N];
    // one hit, then silence
    for (uint16_t i = 0; i < N; i++) x[i] = (i < 4) ? 0.9f : 0.0f;
    float y[N], z[N];
    memcpy(y, x, sizeof(x));
    stemEqBandPair(shelf.b0, shelf.b1, shelf.b2, shelf.a1, shelf.a2, s, m, y, z, 0);  // n 0: nothing moves
    CHECK(s[0] == 0.0f && s[2] == 0.0f, "an empty block leaves the states");
    float t[N];
    memcpy(t, x, sizeof(x));
    stemEqBandPair(shelf.b0, shelf.b1, shelf.b2, shelf.a1, shelf.a2, s, m, y, t, N);
    float off[4] = {};
    for (uint16_t i = 0; i < N; i++) moduleBand(shelf, off, x[i], 1.0e-18f);
    int restAt = -1;
    bool offRests = false;
    for (int blk = 1; blk < 40000; blk++) {  // 29 s
        float a[N] = {}, b[N] = {};
        stemEqBandPair(shelf.b0, shelf.b1, shelf.b2, shelf.a1, shelf.a2, s, m, a, b, N);
        for (uint16_t i = 0; i < N; i++) moduleBand(shelf, off, 0.0f, 1.0e-18f);
        bool rest = true;
        for (int k = 0; k < 4; k++) rest = rest && (std::fabs(s[k]) < kStemRest) && (std::fabs(m[k]) < kStemRest);
        if (rest && (restAt < 0)) restAt = blk;
        bool r2 = true;
        for (int k = 0; k < 4; k++) r2 = r2 && (std::fabs(off[k]) < kStemRest);
        offRests = offRests || r2;
    }
    CHECK((restAt > 0) && (restAt < 3000), "a 30 Hz low shelf's copy comes to rest after a hit (block %d, %.2f s)", restAt, restAt * N / kRate);
    CHECK(!offRests, "with the anti-denormal offset it never would (%.3g)", std::fabs(off[2]));
}

static void testFilters() {
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    int fadingBlocks = 0, driveBlocks = 0;
    for (uint8_t type = 1; type <= 4; type++) {
        for (uint8_t slope = 0; slope <= 2; slope++) {
            FilterGlide g;
            glideInit(g, kRate, N);
            GlideChannel st[2] = {}, os[2] = {};
            static GlideTable t;
            double worst = 0.0, level = 0.0;
            uint8_t curType = type, curSlope = slope;
            for (int blk = 0; blk < 2500; blk++) {
                // an LFO on the cutoff, a moving Q, DRIVE now and then, a TYPE / SLOPE change now and then
                const float hz = 200.0f * std::pow(2.0f, 5.0f + 4.0f * std::sin(0.004f * blk)) / 32.0f;
                const float q = 0.7f + 3.0f * (0.5f + 0.5f * std::sin(0.0013f * blk));
                const float drive = ((blk / 500) % 2) ? 40.0f * (0.5f + 0.5f * std::sin(0.01f * blk)) : 0.0f;
                if (blk % 700 == 350) curType = static_cast<uint8_t>(1 + (curType % 4));
                if (blk % 900 == 450) curSlope = static_cast<uint8_t>((curSlope + 1) % 3);
                if (blk == 1800) curType = type, curSlope = slope;
                glideBlock(g, curType, curSlope, hz, q, drive);
                float l[N], r[N], wl[N], wr[N], rl[N], rr[N];
                for (uint16_t i = 0; i < N; i++) {
                    l[i] = 0.5f * u(rng);
                    r[i] = 0.4f * std::sin(0.03f * (blk * N + i)) + 0.1f * u(rng);
                }
                glideRun(g, 0, l, rl, N);
                glideRun(g, 1, r, rr, N);
                glideFollow(g, st, os);
                glideTableMake(g, t, N);
                glideCopyPair(t, st, os, l, r, wl, wr, N);
                if (t.fading) fadingBlocks++;
                if (t.drive) driveBlocks++;
                for (uint16_t i = 0; i < N; i++) {
                    worst = std::fmax(worst, std::fabs(static_cast<double>(wl[i]) - rl[i]));
                    worst = std::fmax(worst, std::fabs(static_cast<double>(wr[i]) - rr[i]));
                    level = std::fmax(level, std::fabs(static_cast<double>(rl[i])));
                }
            }
            CHECK(level > 0.05, "type %u slope %u: the test signal comes through (%.3g)", type, slope, level);
            CHECK(worst < 1e-5, "type %u slope %u: the copy from the table is the filter (worst %.3g of %.3g)", type, slope, worst, level);
        }
    }
    CHECK(fadingBlocks > 100, "TYPE / SLOPE crossfades were tested (%d blocks)", fadingBlocks);
    CHECK(driveBlocks > 1000, "DRIVE was tested (%d blocks)", driveBlocks);
}

int main() {
    testEq();
    testEqRest();
    testFilters();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
