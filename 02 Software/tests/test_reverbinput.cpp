// Host-side tests for the reverb's input stage (ReverbInput.h, V1.23): LOW CUT has the response of a 12 dB high-pass at
// rest, passes untouched while OFF, and moves without clicks; PREDELAY and SURROUND crossfade between two read positions
// without a step and end exactly on the new delay; the ROOM's coefficients glide; the RVX file block.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "ReverbInput.h"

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

// The bilinear 12 dB high-pass prewarped at fc_ (Q 0.707), the response LOW CUT should have at rest.
static double hpExact(double f_, double fc_) {
    const double w = std::tan(kPi * f_ / kRate) / std::tan(kPi * fc_ / kRate);
    const double q = 0.70710678;
    return (w * w) / std::sqrt((1.0 - w * w) * (1.0 - w * w) + (w / q) * (w / q));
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

// The amplitude of a sine of frequency f_ in y_ (whole cycles).
static double amplitude(const std::vector<float>& y_, double f_) {
    double c = 0, s = 0;
    for (size_t i = 0; i < y_.size(); i++) {
        const double ph = 2.0 * kPi * f_ * static_cast<double>(i) / kRate;
        c += y_[i] * std::cos(ph), s += y_[i] * std::sin(ph);
    }
    return 2.0 * std::sqrt(c * c + s * s) / static_cast<double>(y_.size());
}

int main() {
    float blk[kN];

    // 1. At rest LOW CUT is the 12 dB high-pass: the level of sines against the exact response, cutoffs 20 Hz to 1 kHz
    double worst = 0.0;
    for (float fc : {20.0f, 80.0f, 200.0f, 1000.0f}) {
        for (double f : {10.0, 30.0, 100.0, 220.5, 441.0, 1000.0, 4410.0}) {
            ReverbLowCut lc;
            reverbLowCutInit(lc, kRate, kN);
            std::vector<float> y;
            const int blocks = 4410;  // 3.2 s: settled, then whole cycles of every test frequency over the last second
            for (int b = 0; b < blocks; b++) {
                for (int i = 0; i < kN; i++) blk[i] = static_cast<float>(std::sin(2.0 * kPi * f * static_cast<double>(b * kN + i) / kRate));
                reverbLowCutRun(lc, fc, blk, kN);
                if (b >= blocks - 1378) y.insert(y.end(), blk, blk + kN);
            }
            const double got = amplitude(y, f), want = hpExact(f, fc);
            const double errDb = std::fabs(20.0 * std::log10(std::fmax(got, 1e-12) / want));
            if (want > 0.01) worst = std::fmax(worst, errDb);  // above -40 dB: the level must match
            CHECK((want > 0.01) ? (errDb < 0.05) : (got < 0.012), "LOW CUT %.0f Hz at %.1f Hz: %f against %f", fc, f, got, want);
        }
    }
    std::printf("   LOW CUT at rest: largest difference from the exact high-pass %.4f dB\n", worst);

    // 2. OFF: the samples pass untouched (also after it was on and has faded out)
    {
        ReverbLowCut lc;
        reverbLowCutInit(lc, kRate, kN);
        bool same = true;
        for (int b = 0; b < 200; b++) {
            float in[kN];
            for (int i = 0; i < kN; i++) blk[i] = in[i] = 0.3f * std::sin(0.05f * static_cast<float>(b * kN + i));
            reverbLowCutRun(lc, (b >= 50) && (b < 100) ? 500.0f : 0.0f, blk, kN);
            if ((b < 50) || (b >= 120)) {
                for (int i = 0; i < kN; i++) same = same && (blk[i] == in[i]);
            }
        }
        CHECK(same, "OFF passes the samples untouched");
    }

    // 3. Moves without clicks: a 60 Hz sine, LOW CUT switched on at 1 kHz, moved from 1 kHz to 20 Hz in one jump, then OFF
    {
        ReverbLowCut lc;
        reverbLowCutInit(lc, kRate, kN);
        std::vector<float> y, in;
        for (int b = 0; b < 1200; b++) {
            const float hz = (b < 200) ? 0.0f : ((b < 600) ? 1000.0f : ((b < 1000) ? 20.0f : 0.0f));
            for (int i = 0; i < kN; i++) blk[i] = static_cast<float>(0.5 * std::sin(2.0 * kPi * 60.0 * static_cast<double>(b * kN + i) / kRate));
            in.insert(in.end(), blk, blk + kN);
            reverbLowCutRun(lc, hz, blk, kN);
            y.insert(y.end(), blk, blk + kN);
        }
        const double base = clickPeak(in, 1000), got = clickPeak(y, 1000);
        std::printf("   LOW CUT on, 1 kHz -> 20 Hz, off under a 60 Hz sine: above 10 kHz %.2e (the sine alone %.2e)\n", got, base);
        CHECK(got < 2e-5, "no click when LOW CUT moves (-88 dB under the sine): %e", got);
        // and the 60 Hz sine is down by the high-pass at 1 kHz once the fade is over
        std::vector<float> mid(y.begin() + 300 * kN, y.begin() + 300 * kN + 8820);  // 12 cycles, before the jump
        const double a = amplitude(mid, 60.0);
        CHECK(std::fabs(a - 0.5 * hpExact(60.0, 1000.0)) < 0.002, "60 Hz under a 1 kHz LOW CUT: %f", a);
    }

    // 4. PREDELAY: a 440 Hz sine, the delay from 10 to 90 ms and back, a second change during a crossfade
    {
        const uint16_t size = 4500;
        std::vector<float> line(size, 0.0f);
        uint16_t w = 0;
        ReverbTap tap;
        reverbTapInit(tap, 441, kRate);
        std::vector<float> in, y;
        float biggest = 0.0f, prev = 0.0f;
        bool waited = false;
        for (int b = 0; b < 1000; b++) {
            uint16_t target = 441;
            if (b >= 300) target = 3969;  // 90 ms
            if (b >= 310) target = 2205;  // during the crossfade (20 ms = 27.6 blocks): taken after it
            if ((b == 312) && (tap.next == 3969) && (tap.x < 1.0f)) waited = true;
            reverbTapBlock(tap, target, size);
            for (int i = 0; i < kN; i++) {
                const float x = static_cast<float>(0.5 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(b * kN + i) / kRate));
                in.push_back(x);
                const float o = reverbTapRun(tap, line.data(), size, w, x);
                if (b > 200) biggest = std::fmax(biggest, std::fabs(o - prev));
                prev = o;
                y.push_back(o);
            }
        }
        // the sine's own largest step is 0.5 * 2 pi 440 / 44100 = 0.031; a jump of the read position could step up to 1.0
        CHECK(biggest < 0.034f, "the crossfade has no step: %f", biggest);
        // the click: what lies above 10 kHz, against the same changes made by jumping the read position
        std::vector<float> line2(size, 0.0f), jump;
        uint16_t wj = 0, lagJ = 441;
        for (int b = 0; b < 1000; b++) {
            if (b == 300) lagJ = 3969;
            if (b == 328) lagJ = 2205;
            for (int i = 0; i < kN; i++) {
                line2[wj] = in[b * kN + i];
                int32_t r = static_cast<int32_t>(wj) - lagJ;
                if (r < 0) r += size;
                jump.push_back(line2[r]);
                if (++wj >= size) wj = 0;
            }
        }
        const double cFade = clickPeak(y, 250 * kN), cJump = clickPeak(jump, 250 * kN), cSine = clickPeak(in, 250 * kN);
        std::printf("   PREDELAY changes, above 10 kHz: crossfade %.2e, jump %.2e, the sine alone %.2e\n", cFade, cJump, cSine);
        CHECK(cFade < 0.001 * cJump, "the crossfade has at least 60 dB less click than a jump: %e against %e", cFade, cJump);
        CHECK(waited, "a change during a crossfade waits for it");
        CHECK(tap.lag == 2205, "it ends on the last delay set: %u", static_cast<unsigned>(tap.lag));
        bool exact = true;
        for (size_t n = 900 * kN; n < y.size(); n++) exact = exact && (y[n] == in[n - 2205]);
        CHECK(exact, "then the line plays exactly the input 50 ms late");
        std::printf("   PREDELAY 10 -> 90 -> 50 ms under a 440 Hz sine: largest step %.4f (the sine's own 0.0313)\n", biggest);
        // delay 0: the sample itself, as before
        ReverbTap t0;
        reverbTapInit(t0, 0, kRate);
        uint16_t w0 = 7;
        CHECK(reverbTapRun(t0, line.data(), size, w0, 0.25f) == 0.25f, "delay 0 is the sample itself");
        // a constant goes through a crossfade unchanged (the two shares add up to one)
        std::vector<float> l2(size, 0.7f);
        ReverbTap t2;
        reverbTapInit(t2, 100, kRate);
        reverbTapBlock(t2, 3000, size);
        float worstDc = 0.0f;
        uint16_t w2 = 0;
        for (int n = 0; n < 2000; n++) worstDc = std::fmax(worstDc, std::fabs(reverbTapRun(t2, l2.data(), size, w2, 0.7f) - 0.7f));
        CHECK(worstDc < 1e-6f, "a constant passes a crossfade unchanged: %e", worstDc);
        // a delay longer than the line is held to it
        reverbTapBlock(t2, 60000, size);
        CHECK(t2.next == size - 1, "the delay stays inside the line");
    }

    // 5. The ROOM's coefficients glide: 63 % of the way in 30 ms, there after 300 ms
    {
        const float c = glideBlockCoef(kReverbRoomGlideMs, kRate, kN);
        float v = 0.05f;
        int b63 = -1, bThere = -1;
        for (int b = 0; b < 1000; b++) {
            v = reverbGlide(v, 0.5f, c);
            if ((b63 < 0) && (v >= 0.05f + 0.632f * 0.45f)) b63 = b;
            if ((bThere < 0) && (v == 0.5f)) bThere = b;
        }
        const float ms63 = static_cast<float>((b63 + 1) * kN) * 1000.0f / kRate, msThere = static_cast<float>((bThere + 1) * kN) * 1000.0f / kRate;
        CHECK((ms63 > 27.0f) && (ms63 < 33.0f), "63 %% after %.1f ms", ms63);
        CHECK((bThere > 0) && (msThere < 400.0f), "at the target after %.0f ms", msThere);
    }

    // 6. The RVX block
    {
        uint8_t blkFile[kReverbInputFileSize];
        uint8_t lc = 0;
        reverbInputWriteBlock(37, blkFile);
        CHECK(reverbInputReadBlock(lc, blkFile, kReverbInputFileSize) && (lc == 37), "the block reads back");
        CHECK(!reverbInputReadBlock(lc, blkFile, kReverbInputFileSize - 1), "a short block is ignored");
        blkFile[4] = kReverbLowCutMax + 1;
        CHECK(!reverbInputReadBlock(lc, blkFile, kReverbInputFileSize), "a value out of range is ignored");
        blkFile[4] = 5;
        blkFile[3] = 2;
        CHECK(!reverbInputReadBlock(lc, blkFile, kReverbInputFileSize), "another version is ignored");
        reverbInputWriteBlock(200, blkFile);
        CHECK(blkFile[4] == 0, "an impossible value is written as OFF");
    }

    std::printf("test_reverbinput: %d checks, %d failures\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
