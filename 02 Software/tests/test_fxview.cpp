// Host-side test of the REVERB and DELAY views: the numbers (FxView.h) against the engines themselves, and the drawing (FxScreens.h)
// on a pixel buffer with the firmware's own font tables: every pixel inside the lane area, only characters the font has, no overlapping
// texts, the lines and bars where the numbers put them, and the pictures with GS_DUMP_DIR.
//
// The tails: the ROOM (RoomReverb.h since V1.26), the SPRING and the SPACE (their headers) get a burst of
// noise; the output through a band filter at 250 Hz and at 4 kHz gives the time to fall 60 dB (Schroeder), which the view's lines
// must match. The repeats: the firmware's delay loop on a 250 Hz and a 4 kHz tone burst.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "FxScreens.h"
#include "fakelcd.h"
#include "roomref.h"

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

static const float kFs = 44100.0f;

static void checkScreen(const FakeLcd& lcd, const char* what) {
    CHECK(lcd.offscreen == 0, "%s: %d pixels off the screen", what, lcd.offscreen);
    CHECK(lcd.outsideArea == 0, "%s: %d pixels outside the lane area", what, lcd.outsideArea);
    CHECK(lcd.unsupported == 0, "%s: %d characters the font has no glyph for: %s", what, lcd.unsupported, lcd.badChars.c_str());
    for (size_t i = 0; i < lcd.texts.size(); i++) {
        const TextBox& t = lcd.texts[i];
        CHECK((t.x >= kGsAreaX) && (t.x + t.w <= kGsAreaX + kGsAreaW) && (t.y >= kGsAreaY) && (t.y + t.h <= kGsAreaY + kGsAreaH), "%s: text '%s' leaves the area", what, t.text.c_str());
        for (size_t j = i + 1; j < lcd.texts.size(); j++) CHECK(!fakeLcdOverlap(t, lcd.texts[j]), "%s: texts '%s' and '%s' overlap", what, t.text.c_str(), lcd.texts[j].text.c_str());
    }
}

static uint16_t pixelAt(const FakeLcd& lcd, int x, int y) { return lcd.pixels[y * FakeLcd::W + x]; }

// ---- measuring the engines ----

static uint32_t rngState = 4242;
static float rnd() {
    rngState = rngState * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int32_t>(rngState)) * (1.0f / 2147483648.0f);
}

// A band-pass (RBJ, constant 0 dB peak) at hz_, Q 2.
struct Band {
    double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Band(double hz_) {
        const double w = 2.0 * M_PI * hz_ / kFs, alpha = std::sin(w) / (2.0 * 2.0), a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b1 = 0.0;
        b2 = -alpha / a0;
        a1 = -2.0 * std::cos(w) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y;
    }
};

static void render(uint8_t type, const ReverbSet& s, float seconds, std::vector<float>& out) {
    const size_t n = static_cast<size_t>(seconds * kFs);
    out.assign(n, 0.0f);
    rngState = 4242;
    std::vector<float> mem(kReverbPoolFloats, 0.0f);
    RoomReverb room;  // the ROOM as the unit runs it since V1.26
    SpringPair sp;
    SpaceReverb sr;
    if (type == REVERB_ROOM) room.init(mem.data(), roomFromSet(s, kFs), kFs);
    else if (type == REVERB_SPRING) sp.init(mem.data(), springFromSet(s), kFs);
    else sr.init(mem.data(), spaceFromSet(s), kFs);
    for (size_t i = 0; i < n; i++) {
        const float in = (i < 441) ? 0.5f * rnd() : 0.0f;
        float l = 0.0f, r = 0.0f;
        if (type == REVERB_ROOM) {
            room.process(in, l, r);
            if ((i & 31) == 31) room.renorm();
        }
        else if (type == REVERB_SPRING) sp.process(in, l, r);
        else {
            sr.process(in, l, r);
            if ((i & 31) == 31) sr.renorm();
        }
        out[i] = 0.5f * (l + r);
    }
}

// The time to fall 60 dB in a band: Schroeder's backward integral, its fall from -5 to -25 dB, times three. Four band-passes in a row,
// so the other band (which can last far longer) does not leak in: 1 kHz is 70 dB down from 4 kHz.
static double bandT60(const std::vector<float>& x, double hz) {
    Band b[4] = {Band(hz), Band(hz), Band(hz), Band(hz)};
    std::vector<double> e(x.size());
    for (size_t i = 0; i < x.size(); i++) {
        const double y = b[3].run(b[2].run(b[1].run(b[0].run(x[i]))));
        e[i] = y * y;
    }
    for (size_t i = x.size() - 1; i-- > 0;) e[i] += e[i + 1];
    if (e[0] <= 0.0) return 0.0;
    size_t i5 = 0, i25 = 0;
    for (size_t i = 0; i < x.size(); i++) {
        const double db = 10.0 * std::log10(e[i] / e[0] + 1e-30);
        if (!i5 && db <= -5.0) i5 = i;
        if (!i25 && db <= -25.0) {
            i25 = i;
            break;
        }
    }
    if (!i5 || !i25) return 0.0;
    return 3.0 * static_cast<double>(i25 - i5) / kFs;
}

static void checkTail(uint8_t type, const ReverbSet& s, const char* what, double tolerance) {
    const FvTail t = fvReverbTail(type, s, 0.0f, 0.0f);
    std::vector<float> out;
    render(type, s, 4.0f + 1.3f * t.t60[0], out);
    const double lo = bandT60(out, kFvLowHz), hi = bandT60(out, kFvHighHz);
    std::printf("%-26s lows %.2f s (view %.2f)  highs %.2f s (view %.2f)\n", what, lo, t.t60[0], hi, t.t60[1]);
    CHECK(lo > t.t60[0] / tolerance && lo < t.t60[0] * tolerance, "%s: the lows fall in %.2f s, the view says %.2f s", what, lo, t.t60[0]);
    CHECK(hi > t.t60[1] / tolerance && hi < t.t60[1] * tolerance, "%s: the highs fall in %.2f s, the view says %.2f s", what, hi, t.t60[1]);
}

static void testTails() {
    CHECK(fvLoopT60(0.1f, 0.1f) > 0.299f && fvLoopT60(0.1f, 0.1f) < 0.301f, "a loop of 0.1 s that keeps a tenth falls 20 dB a pass: 60 dB in 0.3 s (%f)", fvLoopT60(0.1f, 0.1f));
    CHECK(fvLoopT60(0.1f, 1.0f) == kFvForever && fvLoopT60(0.1f, 0.0f) == 0.0f, "a loop that keeps all never ends, one that keeps nothing ends at once");
    CHECK(std::fabs(fvOnePoleMag(1.0f, 4000.0f) - 1.0f) < 1e-5f && fvOnePoleMag(0.1f, 4000.0f) < 0.3f && std::fabs(fvOnePoleMag(0.3f, 1.0f) - 1.0f) < 1e-3f, "the one-pole lowpass");
    CHECK(std::fabs(fvHighPass2Mag(1000.0f, 1000.0f) - 0.70710678f) < 1e-4f && fvHighPass2Mag(0.0f, 50.0f) == 1.0f, "LOW CUT: -3 dB at its corner, OFF passes all");
    CHECK(std::fabs(fvDb(fvHighPass2Mag(1000.0f, 250.0f)) + 24.1f) < 0.3f, "LOW CUT 1 kHz takes 24 dB off 250 Hz (12 dB an octave)");
    CHECK(std::fabs(fvAllpassDelay(-0.6f, 0.0f) - 4.0f) < 1e-3f, "an allpass section with a = -0.6 delays the lows 4 samples");

    // Each type at its defaults, and at the ends of DECAY and DAMPING: the view's lines against what the engine does.
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        static const char* const kName[3] = {"ROOM", "SPRING", "SPACE"};
        char what[48];
        ReverbSet s = reverbDefaultSet(type);
        snprintf(what, sizeof what, "%s default", kName[type]);
        checkTail(type, s, what, 1.25);
        s.decay = 15;
        s.damping = 0;
        snprintf(what, sizeof what, "%s short bright", kName[type]);
        checkTail(type, s, what, 1.25);
        s.decay = 80;
        s.damping = 90;
        snprintf(what, sizeof what, "%s long dark", kName[type]);
        checkTail(type, s, what, 1.25);
    }

    // What the view does with the settings.
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        ReverbSet s = reverbDefaultSet(type);
        float last = 0.0f;
        for (int d = 0; d <= 100; d += 10) {
            s.decay = static_cast<uint8_t>(d);
            const FvTail t = fvReverbTail(type, s, 0.0f, 0.0f);
            CHECK(t.t60[0] > last, "type %u DECAY %d: the tail is longer (%.2f after %.2f)", type, d, t.t60[0], last);
            CHECK(t.t60[1] <= t.t60[0] * 1.001f, "type %u DECAY %d: the highs never outlast the lows", type, d);
            last = t.t60[0];
        }
        s = reverbDefaultSet(type);
        s.damping = 0;
        const float bright = fvReverbTail(type, s, 0.0f, 0.0f).t60[1];
        s.damping = 100;
        const float dark = fvReverbTail(type, s, 0.0f, 0.0f).t60[1];
        CHECK(dark < 0.75f * bright, "type %u: DAMPING shortens the highs (%.2f against %.2f)", type, dark, bright);
        const FvTail cut = fvReverbTail(type, reverbDefaultSet(type), 0.05f, 1000.0f);
        const FvTail open = fvReverbTail(type, reverbDefaultSet(type), 0.05f, 0.0f);
        CHECK(std::fabs(cut.startDb[0] - open.startDb[0] + 24.1f) < 0.5f && std::fabs(cut.startDb[1] - open.startDb[1]) < 0.1f, "type %u: LOW CUT lowers the lows, not the highs", type);
        CHECK(fvTailDb(cut, 0, 0.04f) == kFvSilentDb && fvTailDb(cut, 0, 0.05f + cut.firstSec + 0.001f) > -30.0f, "type %u: nothing before PREDELAY and the first pass", type);
    }
    ReverbSet spring = reverbDefaultSet(REVERB_SPRING);
    const FvTail st = fvReverbTail(REVERB_SPRING, spring, 0.0f, 0.0f);
    CHECK(st.boingSec > 0.02f && st.boingSec < 0.06f, "the SPRING's round trip: %.3f s", st.boingSec);
    CHECK(st.startDb[1] < -1.0f && st.startDb[1] > -6.0f, "TONE at 50 takes a little off the highs: %.1f dB", st.startDb[1]);
    spring.size = 100;
    CHECK(fvReverbTail(REVERB_SPRING, spring, 0.0f, 0.0f).boingSec > st.boingSec, "a bigger tank, a longer round trip");
    CHECK(fvTailSpan(st) == 3.0f, "the default SPRING fits 3 s");
    ReverbSet space = reverbDefaultSet(REVERB_SPACE);
    space.decay = 100;
    CHECK(fvTailSpan(fvReverbTail(REVERB_SPACE, space, 0.1f, 0.0f)) == 12.0f, "a 10 s SPACE needs the 12 s plot");
}

// ---- the delay, as Controller::processAudioEffectHelper runs it (EF_DELAY, no ping-pong, no boost) ----
static void delayRun(const FvDelayIn& d, uint32_t lag, const std::vector<float>& in, std::vector<float>& wet) {
    std::vector<float> buf(96000, 0.0f);
    uint32_t r = 0, p = (96000 - lag) % 96000;
    float last = 0.0f;
    wet.assign(in.size(), 0.0f);
    for (size_t i = 0; i < in.size(); i++) {
        const float delayed = buf[p];
        const float target = in[i] * d.level + delayed * d.loopGain;
        last = last + d.dampingAlpha * (target - last);
        buf[r] = last;
        wet[i] = delayed * d.wet;
        if (++p >= 96000) p = 0;
        if (++r >= 96000) r = 0;
    }
}

static void testRepeats() {
    FvDelayIn d;
    d.beats = 0.5f;  // TIME 1/2 at 120 BPM: 250 ms
    d.tempo = 120;
    d.level = 0.5f;
    d.loopGain = 0.6f;
    const float alpha = (101.0f - 30.0f) * 0.01f;  // DAMPING 30 (Delay::update)
    d.dampingAlpha = alpha * alpha;
    d.wet = 0.5f;
    d.dry = 1.0f;
    const FvRepeats r = fvDelayRepeats(d);
    CHECK(std::fabs(r.lagSec - 0.25f) < 1e-4f && r.dryDb == 0.0f, "250 ms; the hit at 0 dB");
    CHECK(std::fabs(r.db[0][0] - fvDb(0.25f * fvOnePoleMag(d.dampingAlpha, kFvLowHz))) < 0.01f, "the first repeat: LEVEL x WET through the lowpass once");
    CHECK(r.count >= 6 && r.count <= kFvMaxRepeats && r.db[0][r.count - 1] < -kFvRangeDb && r.db[0][r.count - 2] >= -kFvRangeDb, "the repeats go down to -60 dB: %u", r.count);
    CHECK(r.spanBeats >= (r.count + 0.5f) * r.stepBeats && r.spanBeats <= kFvMaxSpanBeats, "the plot holds them: %.1f beats", r.spanBeats);
    for (uint8_t n = 1; n < r.count; n++) CHECK(r.db[1][n] < r.db[0][n] && r.db[0][n] < r.db[0][n - 1], "repeat %u: lower than the one before, the highs lower still", n + 1);

    // The loop itself on a tone burst at each line's frequency: the burst's level in each repeat.
    const uint32_t lag = static_cast<uint32_t>(0.25f * kFs);
    for (uint8_t k = 0; k < 2; k++) {
        const float hz = (k == 0) ? kFvLowHz : kFvHighHz;
        std::vector<float> in(static_cast<size_t>(2.0f * kFs), 0.0f), wet;
        const size_t burst = 4000;
        for (size_t i = 0; i < burst; i++) in[i] = std::sin(2.0f * static_cast<float>(M_PI) * hz * static_cast<float>(i) / kFs);
        delayRun(d, lag, in, wet);
        for (uint8_t n = 1; n <= 4; n++) {
            float peak = 0.0f;
            for (size_t i = n * lag + 1000; i < n * lag + burst; i++) peak = std::fmax(peak, std::fabs(wet[i]));
            const float db = fvDb(peak);
            CHECK(std::fabs(db - r.db[k][n - 1]) < 0.5f, "%s repeat %u: the loop gives %.2f dB, the view %.2f dB", k ? "highs" : "lows", n, db, r.db[k][n - 1]);
        }
    }

    // TIME 1/1 holds 15 repeats in the 16-beat plot; a boosted loop holds at full scale; DUB without the dry.
    FvDelayIn slow = d;
    slow.beats = 1.0f;
    slow.loopGain = 0.8f;
    slow.dampingAlpha = 1.0f;
    const FvRepeats rs = fvDelayRepeats(slow);
    CHECK(rs.count == 15 && rs.spanBeats == 16.0f, "1/1: %u repeats in %.0f beats", rs.count, rs.spanBeats);
    FvDelayIn boost = d;
    boost.loopGain = 1.3f;
    boost.level = 1.0f;
    boost.wet = 1.0f;
    boost.dampingAlpha = 1.0f;
    const FvRepeats rb = fvDelayRepeats(boost);
    CHECK(rb.count == kFvMaxRepeats && rb.db[0][rb.count - 1] == 0.0f, "a boosted loop does not die: %u repeats at %.1f dB", rb.count, rb.db[0][rb.count - 1]);
    FvDelayIn dub = d;
    dub.dry = 0.0f;
    CHECK(fvDelayRepeats(dub).dryDb == kFvSilentDb, "DUB: no dry hit");
    CHECK(std::strcmp(fvDelayNote(2), "A 16TH") == 0 && std::strcmp(fvDelayNote(5), "A QUARTER NOTE") == 0, "TIME 1/4 is a 16th note, 1/1 a quarter note");
    char title[96], info[128];
    fvDelayTitle(0, r, "1/2", 4, 120, title, sizeof title);
    CHECK(std::strcmp(title, "EFFECT 1  DELAY 1/2: AN 8TH, 250 MS AT 120 BPM") == 0, "title: %s", title);
    fvDelayInfo(25, true, 30, 100, true, 50, 100, true, 40, info, sizeof info);
    CHECK(std::strcmp(info, "FEEDBACK 25 + BOOST   DAMPING 30   LEVEL 100 DUB   WET 50   DRY OFF   PING-PONG 40") == 0, "info: %s", info);
}

static void testMeters() {
    FvMeter m;
    fvMeterUpdate(m, 0.5f, 1000, 40);
    CHECK(std::fabs(m.shownDb + 6.02f) < 0.05f && std::fabs(m.holdDb + 6.02f) < 0.05f, "a peak shows at once: %.2f", m.shownDb);
    fvMeterUpdate(m, 0.0f, 1040, 40);
    CHECK(std::fabs(m.shownDb + 6.02f + 0.96f) < 0.05f && std::fabs(m.holdDb + 6.02f) < 0.05f, "then falls 24 dB a second; the hold stays");
    for (uint32_t t = 1080; t <= 2600; t += 40) fvMeterUpdate(m, 0.0f, t, 40);
    CHECK(m.holdDb < -30.0f, "after 1.5 s the hold follows: %.1f", m.holdDb);
    for (uint32_t t = 2640; t <= 6000; t += 40) fvMeterUpdate(m, 0.0f, t, 40);
    CHECK(m.shownDb < -kFvRangeDb && m.holdDb < -kFvRangeDb, "silence ends under the meter");
    char text[12];
    fvMeterText(m, text, sizeof text);
    CHECK(std::strcmp(text, "---") == 0, "silence: %s", text);
    fvMeterUpdate(m, 1.2f, 7000, 40);
    fvMeterText(m, text, sizeof text);
    CHECK(std::strcmp(text, "+1.6") == 0, "over full scale: %s", text);
    FvMeter a, b;
    CHECK(fvMeterKey(a, true) == fvMeterKey(b, true) && fvMeterKey(a, true) != fvMeterKey(a, false), "the redraw key");
}

// ---- the screens ----

static void drawReverb(uint8_t type, const ReverbSet& s, float pre, float cut, bool active, bool dub, const char* name) {
    FakeLcd lcd;
    const FvTail t = fvReverbTail(type, s, pre, cut);
    char title[48], info[128];
    snprintf(title, sizeof title, "REVERB  %s%s", (type == REVERB_SPRING) ? "SPRING" : ((type == REVERB_SPACE) ? "SPACE" : "ROOM"), active ? "" : "  OFF");
    fvReverbInfo(t, static_cast<uint16_t>(cut), 50, dub, info, sizeof info);
    fvDrawReverbView(lcd, t, active, title, info, type == REVERB_SPRING);
    FvMeter in, out;
    fvMeterUpdate(in, 0.4f, 100, 40);
    fvMeterUpdate(out, 0.05f, 100, 40);
    fvDrawMeter(lcd, 0, in, active);
    fvDrawMeter(lcd, 1, out, active);
    checkScreen(lcd, name);
    // the lows line: at 0.5 s after the start of the tail, its row is the lows colour (or the highs one where they cross)
    const float span = fvTailSpan(t);
    const float sec = t.preSec + t.firstSec + 0.5f;
    const uint16_t col = static_cast<uint16_t>(sec / span * static_cast<float>(kFvPlotW - 1));
    const float db = fvTailDb(t, 0, sec);
    if (active && (db > -kFvRangeDb + 2.0f)) {
        const uint16_t y = fvYOfDb(db), c = pixelAt(lcd, kFvPlotX + col, y);
        CHECK(c == kGsCyan || c == kGsMagenta || c == kGsWhite || pixelAt(lcd, kFvPlotX + col, y + 1) == kGsCyan || pixelAt(lcd, kFvPlotX + col, y - 1) == kGsCyan, "%s: the lows line at column %u row %u (%04X)", name, col, y,
              c);
        CHECK(pixelAt(lcd, kFvPlotX + col, kFvPlotY + kFvPlotH - 1) == kGsCyanDim, "%s: the area under it is filled", name);
    }
    lcd.dump(name);
}

static void drawDelay(const FvDelayIn& d, uint8_t timeIndex, const char* timeName, bool active, bool dub, uint8_t ping, const char* name) {
    FakeLcd lcd;
    const FvRepeats r = fvDelayRepeats(d);
    char title[96], info[128];
    fvDelayTitle(1, r, timeName, timeIndex, d.tempo, title, sizeof title);
    fvDelayInfo(40, d.loopGain > 0.81f, 30, dub ? 100 : 50, dub, 50, dub ? 0 : 100, dub, ping, info, sizeof info);
    fvDrawDelayView(lcd, r, active, title, info);
    FvMeter in, out;
    fvMeterUpdate(in, 0.9f, 100, 40);
    fvMeterUpdate(out, 1.1f, 100, 40);
    fvDrawMeter(lcd, 0, in, active);
    fvDrawMeter(lcd, 1, out, active);
    checkScreen(lcd, name);
    if (active && (r.count > 0) && (r.db[0][0] > -kFvRangeDb)) {
        const uint16_t x = static_cast<uint16_t>(kFvPlotX + fvRepeatStepPx(r) + 0.5f);
        const uint16_t top = fvYOfDb(r.db[1][0]);
        CHECK(pixelAt(lcd, x, kFvPlotY + kFvPlotH - 2) == kGsMagenta && pixelAt(lcd, x, top) == kGsMagenta, "%s: the first repeat's highs bar", name);
        const uint16_t edge = static_cast<uint16_t>(x + fvRepeatBarW(r) / 2 - 1);
        CHECK(pixelAt(lcd, edge, fvYOfDb(r.db[0][0]) + 1) == kGsCyan, "%s: the lows bar around it", name);
    }
    lcd.dump(name);
}

static void testScreens() {
    drawReverb(REVERB_ROOM, reverbDefaultSet(REVERB_ROOM), 0.02f, 0.0f, true, false, "fx_room");
    drawReverb(REVERB_SPRING, reverbDefaultSet(REVERB_SPRING), 0.0f, 120.0f, true, true, "fx_spring_dub");
    drawReverb(REVERB_SPACE, reverbDefaultSet(REVERB_SPACE), 0.1f, 1000.0f, true, false, "fx_space");
    ReverbSet longSpace = reverbDefaultSet(REVERB_SPACE);
    longSpace.decay = 100;
    longSpace.damping = 100;
    drawReverb(REVERB_SPACE, longSpace, 0.1f, 0.0f, true, false, "fx_space_long");
    ReverbSet bigSpring = reverbDefaultSet(REVERB_SPRING);
    bigSpring.size = 100;
    bigSpring.decay = 100;
    drawReverb(REVERB_SPRING, bigSpring, 0.05f, 0.0f, true, false, "fx_spring_big");
    drawReverb(REVERB_ROOM, reverbDefaultSet(REVERB_ROOM), 0.0f, 0.0f, false, false, "fx_room_off");

    FvDelayIn d;
    d.beats = 0.25f;
    d.tempo = 120;
    d.level = 0.5f;
    d.loopGain = 0.4f;
    const float alpha = (101.0f - 30.0f) * 0.01f;
    d.dampingAlpha = alpha * alpha;
    d.wet = 0.5f;
    d.dry = 1.0f;
    drawDelay(d, 2, "1/4", true, false, 0, "fx_delay");
    FvDelayIn slow = d;
    slow.beats = 1.0f;
    slow.tempo = 90;
    slow.loopGain = 0.8f;
    drawDelay(slow, 5, "1/1", true, false, 0, "fx_delay_slow");
    FvDelayIn fast = d;
    fast.beats = 0.125f;
    fast.tempo = 200;
    fast.loopGain = 0.8f;
    fast.dampingAlpha = 0.02f;
    drawDelay(fast, 0, "1/8", true, false, 0, "fx_delay_fast_dark");
    FvDelayIn dub = d;
    dub.level = 1.0f;
    dub.dry = 0.0f;
    dub.loopGain = 0.8f + 0.5f;
    dub.beats = 0.3333f;
    drawDelay(dub, 3, "1/3", true, true, 40, "fx_delay_dub_boost");
    drawDelay(d, 2, "1/4", false, false, 0, "fx_delay_off");

    // The meter alone: the bar, its colours and the hold mark.
    FakeLcd lcd;
    FvMeter m;
    fvMeterUpdate(m, 0.7f, 100, 40);  // -3.1 dB: into the yellow
    fvDrawMeter(lcd, 1, m, true);
    const uint16_t x = static_cast<uint16_t>(kFvMeterX + kFvMeterStep + 3);
    CHECK(pixelAt(lcd, x, kFvPlotY + kFvPlotH - 2) == kGsGreen && pixelAt(lcd, x, fvYOfDb(-5.0f)) == kGsYellow && pixelAt(lcd, x, fvYOfDb(-1.0f)) == kGsBlack, "the bar's colours");
    CHECK(pixelAt(lcd, x, fvYOfDb(m.holdDb)) == kGsWhite, "the hold mark");
    checkScreen(lcd, "meter");
}

int main() {
    testTails();
    testRepeats();
    testMeters();
    testScreens();
    std::printf("test_fxview: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
