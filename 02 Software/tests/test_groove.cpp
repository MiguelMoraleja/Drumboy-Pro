// Host-side tests for the groove (Groove.h, V1.25, backlog 78 sprint 3): SWING moves only the second step of each pair,
// is monotonic, keeps the pair and bar boundaries, and its inverse never plays a hit twice; the due window; LOOP START
// and END; the start position and the Song Position Pointer bytes; HUMANIZE stays in range and before the next hit; the
// shown tempo in slave mode is steady and follows a real change; the GRV file block.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Groove.h"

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

static void testSwingShape() {
    // straight: nothing moves
    const GrooveSwing straight = grooveSwingOf(50, kGrooveGrid16th, 3200);
    CHECK(straight.off == 0, "off %u", straight.off);
    for (uint32_t t = 0; t < 12800; t += 7) CHECK(grooveSwingTick(static_cast<uint16_t>(t), straight) == t, "t %u", t);

    // 16ths at 66 %: the second 16th of each pair is a third of a 16th later (about a triplet)
    const GrooveSwing s66 = grooveSwingOf(66, kGrooveGrid16th, 3200);
    CHECK(s66.grid == 200 && s66.off == 64, "grid %u off %u", s66.grid, s66.off);
    CHECK(grooveSwingTick(0, s66) == 0, "%u", grooveSwingTick(0, s66));
    CHECK(grooveSwingTick(200, s66) == 264, "%u", grooveSwingTick(200, s66));
    CHECK(grooveSwingTick(400, s66) == 400, "%u", grooveSwingTick(400, s66));
    CHECK(grooveSwingTick(600, s66) == 664, "%u", grooveSwingTick(600, s66));
    CHECK(grooveSwingTick(800, s66) == 800, "%u", grooveSwingTick(800, s66));

    // 8ths at 75 %: the off-beat 8th lands three quarters through the beat
    const GrooveSwing s75 = grooveSwingOf(75, kGrooveGrid8th, 3200);
    CHECK(s75.grid == 400 && s75.off == 200, "grid %u off %u", s75.grid, s75.off);
    CHECK(grooveSwingTick(400, s75) == 600, "%u", grooveSwingTick(400, s75));
    CHECK(grooveSwingTick(800, s75) == 800, "%u", grooveSwingTick(800, s75));

    // a SWING out of range is clamped; an unknown grid is the default
    CHECK(grooveSwingOf(99, kGrooveGrid16th, 3200).off == 100, "%u", grooveSwingOf(99, kGrooveGrid16th, 3200).off);
    CHECK(grooveSwingOf(10, kGrooveGrid16th, 3200).off == 0, "%u", grooveSwingOf(10, kGrooveGrid16th, 3200).off);
    CHECK(grooveSwingOf(60, 9, 3200).grid == 200, "%u", grooveSwingOf(60, 9, 3200).grid);

    // every grid, every amount, MEASURE 1 to 7 (bars of 800 to 5600 ticks), four bars
    for (uint8_t grid = 0; grid < kGrooveGridCount; grid++) {
        for (uint8_t sw = kGrooveSwingMin; sw <= kGrooveSwingMax; sw++) {
            for (uint32_t measure = 1; measure <= 7; measure++) {
                const uint32_t bar = 800 * measure, song = bar * 4;
                const GrooveSwing s = grooveSwingOf(sw, grid, bar);
                const uint32_t g = s.grid;
                uint32_t prev = 0;
                bool mono = true, inSong = true, boundaries = true, inverse = true, offOnly = true;
                for (uint32_t t = 0; t < song; t++) {
                    const uint32_t p = grooveSwingTick(static_cast<uint16_t>(t), s);
                    if ((t > 0) && (p < prev)) mono = false;
                    if (p >= song) inSong = false;
                    // the bar line and every pair start stay where they are
                    if ((t % bar == 0) && (p != t)) boundaries = false;
                    if (((t % bar) % (2 * g) == 0) && (p != t)) boundaries = false;
                    // the first step of a pair never moves; a hit never moves earlier
                    if (((t % bar) % (2 * g) == 0) && (p != t)) offOnly = false;
                    if (p < t) offOnly = false;
                    // stored straight from where it was heard, it plays no later than heard (never twice)
                    const uint32_t u = grooveUnswingTick(static_cast<uint16_t>(t), s);
                    if (grooveSwingTick(static_cast<uint16_t>(u), s) > t) inverse = false;
                    // a stored position heard and stored again comes back within 2 ticks (two ticks of the compressed
                    // step can play on one), and exactly on the grid
                    const uint32_t back = grooveUnswingTick(static_cast<uint16_t>(p), s);
                    if ((back > t) || (t - back > 2)) inverse = false;
                    if (((t % bar) % g == 0) && (back != t)) inverse = false;
                    prev = p;
                }
                CHECK(mono, "monotonic grid %u swing %u measure %u", grid, sw, measure);
                CHECK(inSong, "inside the song grid %u swing %u measure %u", grid, sw, measure);
                CHECK(boundaries, "boundaries grid %u swing %u measure %u", grid, sw, measure);
                CHECK(offOnly, "only later grid %u swing %u measure %u", grid, sw, measure);
                CHECK(inverse, "inverse grid %u swing %u measure %u", grid, sw, measure);
            }
        }
    }

    // MEASURE 3 with 8ths: a pair is a beat, so every beat of the bar swings, and the next bar starts straight
    const GrooveSwing odd = grooveSwingOf(75, kGrooveGrid8th, 2400);
    CHECK(grooveSwingTick(400, odd) == 600, "%u", grooveSwingTick(400, odd));
    CHECK(grooveSwingTick(2000, odd) == 2200, "%u", grooveSwingTick(2000, odd));
    CHECK(grooveSwingTick(2400, odd) == 2400, "%u", grooveSwingTick(2400, odd));
    CHECK(grooveSwingTick(2400 + 400, odd) == 2400 + 600, "%u", grooveSwingTick(2800, odd));
    // a bar that is not a whole number of pairs (not reachable from the RHYTHM page, which has whole beats): the
    // incomplete last pair stays straight
    const GrooveSwing part = grooveSwingOf(75, kGrooveGrid8th, 1000);
    CHECK(grooveSwingTick(400, part) == 600, "%u", grooveSwingTick(400, part));
    CHECK(grooveSwingTick(900, part) == 900, "%u", grooveSwingTick(900, part));
    CHECK(grooveUnswingTick(900, part) == 900, "%u", grooveUnswingTick(900, part));
}

static void testDueWindow() {
    CHECK(grooveDueNow(100, 100), "on time");
    CHECK(grooveDueNow(100, 101), "one tick late");
    CHECK(grooveDueNow(100, 100 + kGrooveCatchUp - 1), "late within the window");
    CHECK(!grooveDueNow(100, 100 + kGrooveCatchUp), "too late");
    CHECK(!grooveDueNow(101, 100), "not yet");
    CHECK(!grooveDueNow(3000, 10), "the next pass");
    CHECK(!grooveDueNow(0, 51199), "the first hit at the end of the loop");
    // the window covers a NUDGE swap on a step compressed to 25 ticks (+24 and -24) and one SWING step on 8ths
    CHECK(kGrooveCatchUp > 23, "%u", kGrooveCatchUp);
    CHECK(kGrooveCatchUp > grooveSwingOf(51, kGrooveGrid8th, 3200).off, "%u", grooveSwingOf(51, kGrooveGrid8th, 3200).off);
}

static void testLoop() {
    CHECK(grooveLoopEndBar(0, 8) == 8, "follows the song");
    CHECK(grooveLoopEndBar(9, 8) == 8, "past the end");
    CHECK(grooveLoopEndBar(3, 8) == 3, "inside");
    CHECK(grooveLoopStartBar(0, 0, 8) == 1, "at least 1");
    CHECK(grooveLoopStartBar(5, 3, 8) == 3, "at most the end");
    CHECK(grooveLoopStartBar(2, 0, 4) == 2, "with the end following the song");

    const GrooveLoop whole = grooveLoopOf(1, 0, 4, 3200);
    CHECK(whole.start == 0 && whole.end == 12800, "%u %u", whole.start, whole.end);
    CHECK(grooveLoopIsWhole(whole, 12800), "whole");
    const GrooveLoop mid = grooveLoopOf(2, 3, 4, 3200);
    CHECK(mid.start == 3200 && mid.end == 9600, "%u %u", mid.start, mid.end);
    CHECK(!grooveLoopIsWhole(mid, 12800), "not whole");
    // BAR shortened under the loop: it follows
    const GrooveLoop shorter = grooveLoopOf(3, 4, 2, 3200);
    CHECK(shorter.start == 3200 && shorter.end == 6400, "%u %u", shorter.start, shorter.end);

    CHECK(grooveLoopEnter(100, mid) == 3200, "before the loop");
    CHECK(grooveLoopEnter(9600, mid) == 3200, "at its end");
    CHECK(grooveLoopEnter(5000, mid) == 5000, "inside");
    // recording: bars 2-3 of 4 (3200-9600), the song 12800
    bool w = true;
    CHECK(grooveRecordPos(9500, 9600, mid, 12800, w) == 3200 && w, "rounded up to LOOP END: LOOP START, the next pass skips it");
    CHECK(grooveRecordPos(9500, 9599, mid, 12800, w) == 9599 && !w, "inside");
    CHECK(grooveRecordPos(3230, 3200, mid, 12800, w) == 3200 && !w, "rounded down to LOOP START: played next pass");
    CHECK(grooveRecordPos(3200, 3200, mid, 12800, w) == 3200 && !w, "on LOOP START");
    const GrooveLoop toEnd = grooveLoopOf(2, 0, 4, 3200);  // bars 2-4: LOOP END is the song end
    CHECK(grooveRecordPos(12790, 0, toEnd, 12800, w) == 3200 && w, "rounded up to the song end: LOOP START, not bar 1");
    const GrooveLoop all = grooveLoopOf(1, 0, 4, 3200);
    CHECK(grooveRecordPos(12790, 0, all, 12800, w) == 0 && w, "the whole song: its start, skipped next pass");
    CHECK(grooveRecordPos(30, 0, all, 12800, w) == 0 && !w, "rounded down to the start");
    CHECK(grooveRecordPos(0, 0, all, 12800, w) == 0 && !w, "on the start");
    const GrooveLoop oneBar = grooveLoopOf(1, 0, 1, 3200);  // a grid as long as the song (a whole bar)
    CHECK(grooveRecordPos(1700, 0, oneBar, 3200, w) == 0 && w, "a bar grid rounding up");
    CHECK(grooveRecordPos(1500, 0, oneBar, 3200, w) == 0 && !w, "a bar grid rounding down");
}

static void testStart() {
    const GrooveLoop whole = grooveLoopOf(1, 0, 4, 3200);
    CHECK(grooveStartTick(0, whole) == 0, "top");
    CHECK(grooveStartTick(799, whole) == 800, "a quantized stop one tick before the beat");
    CHECK(grooveStartTick(3199, whole) == 3200, "before the bar");
    CHECK(grooveStartTick(12799, whole) == 0, "before the song end: the next tick wraps");
    CHECK(grooveStartTick(699, whole) == 600, "nearest 16th down");
    CHECK(grooveStartTick(700, whole) == 800, "nearest 16th up");
    const GrooveLoop mid = grooveLoopOf(2, 3, 4, 3200);
    CHECK(grooveStartTick(9599, mid) == 3200, "before LOOP END: LOOP START");
    CHECK(grooveStartTick(3199, mid) == 3200, "before LOOP START");

    uint8_t b[4];
    CHECK(grooveStartBytes(0, b) == 1 && b[0] == 0xFA, "Start");
    CHECK(grooveStartBytes(800, b) == 4 && b[0] == 0xF2 && b[1] == 4 && b[2] == 0 && b[3] == 0xFB, "beat 2 = 16th 4: %02X %02X %02X %02X", b[0], b[1], b[2], b[3]);
    CHECK(grooveStartBytes(200 * 300, b) == 4 && b[1] == (300 & 0x7F) && b[2] == (300 >> 7), "16th 300 in 14 bits: %02X %02X", b[1], b[2]);
}

static void testHumanize() {
    CHECK(grooveHumanizeTicks(0, 120, 65535, 0) == 0, "off");
    CHECK(grooveHumanizeTicks(100, 120, 0, 0) == 0, "the smallest draw is on time");
    // 100 % at 120 BPM: 25 ms = 40 ticks
    uint16_t most = 0;
    for (uint32_t r = 0; r <= 65535; r += 3) {
        const uint16_t d = grooveHumanizeTicks(100, 120, static_cast<uint16_t>(r), 0);
        if (d > most) most = d;
    }
    CHECK(most == 40, "%u", most);
    CHECK(grooveHumanizeTicks(100, 120, 65535, 0) == 40, "%u", grooveHumanizeTicks(100, 120, 65535, 0));
    CHECK(grooveHumanizeTicks(50, 120, 65535, 0) == 20, "%u", grooveHumanizeTicks(50, 120, 65535, 0));
    CHECK(grooveHumanizeTicks(200, 120, 65535, 0) == 40, "clamped to 100 %%");
    // 25 ms at 40 BPM is 13 ticks, at 200 BPM 66
    CHECK(grooveHumanizeTicks(100, 40, 65535, 0) == 13, "%u", grooveHumanizeTicks(100, 40, 65535, 0));
    CHECK(grooveHumanizeTicks(100, 200, 65535, 0) == 66, "%u", grooveHumanizeTicks(100, 200, 65535, 0));
    // before the next hit
    CHECK(grooveHumanizeTicks(100, 120, 65535, 10) == 9, "%u", grooveHumanizeTicks(100, 120, 65535, 10));
    CHECK(grooveHumanizeTicks(100, 120, 65535, 1) == 0, "%u", grooveHumanizeTicks(100, 120, 65535, 1));
    // spread: about uniform over the range (each value drawn)
    uint32_t seen[41] = {0};
    srand(7);
    for (int k = 0; k < 41000; k++) seen[grooveHumanizeTicks(100, 120, static_cast<uint16_t>(rand() & 0xFFFF), 0)]++;
    bool spread = true;
    for (int v = 0; v <= 40; v++) {
        if ((seen[v] < 700) || (seen[v] > 1300)) spread = false;
    }
    CHECK(spread, "uniform: %u %u %u", seen[0], seen[20], seen[40]);

    CHECK(grooveGapTicks(100, 300, 3200) == 200, "ahead");
    CHECK(grooveGapTicks(3100, 0, 3200) == 100, "after the wrap: at least to the loop end");
    CHECK(grooveGapTicks(3200, 0, 3200) == 1, "at the end");
}

static void testTempoShown() {
    TempoShown t;
    // the first measurement is shown at once
    CHECK(tempoShownFeed(t, 120.2f, 0, 40, 200) == 120, "%u", t.whole);
    // a tempo jittering around 129.5 (2 PPQN, each pulse half a beat) does not flip the whole BPM
    TempoShown j;
    uint8_t first = 0;
    int flips = 0;
    srand(3);
    for (uint32_t ms = 0; ms < 60000; ms += 250) {
        const float jitter = (static_cast<float>(rand() % 1000) / 1000.0f - 0.5f) * 0.3f;
        const uint8_t w = tempoShownFeed(j, 129.5f + jitter, ms, 40, 200);
        if (ms == 0) first = w;
        else if (w != first) {
            flips++;
            first = w;
        }
    }
    CHECK(flips == 0, "flips %d", flips);
    // a slow drift across the half-way point moves it once, past the hysteresis
    TempoShown d;
    tempoShownFeed(d, 129.40f, 0, 40, 200);
    CHECK(d.whole == 129, "%u", d.whole);
    for (uint32_t ms = 250; ms < 20000; ms += 250) tempoShownFeed(d, 129.55f, ms, 40, 200);
    CHECK(d.whole == 129, "within the hysteresis: %u", d.whole);
    for (uint32_t ms = 20000; ms < 40000; ms += 250) tempoShownFeed(d, 129.65f, ms, 40, 200);
    CHECK(d.whole == 130, "past it: %u", d.whole);
    // a real change is shown at once
    tempoShownFeed(d, 140.0f, 40250, 40, 200);
    CHECK(d.whole == 140, "%u", d.whole);
    // smoothing: half a BPM step settles within a few seconds
    TempoShown s;
    tempoShownFeed(s, 100.0f, 0, 40, 200);
    for (uint32_t ms = 100; ms <= 1000; ms += 100) tempoShownFeed(s, 100.9f, ms, 40, 200);
    CHECK(s.smooth > 100.4f && s.smooth < 100.7f, "after a second: %.3f", s.smooth);
    for (uint32_t ms = 1100; ms <= 6000; ms += 100) tempoShownFeed(s, 100.9f, ms, 40, 200);
    CHECK(s.whole == 101, "%u", s.whole);
    // the range, and what is not a tempo
    TempoShown r;
    CHECK(tempoShownFeed(r, 250.0f, 0, 40, 200) == 200, "%u", r.whole);
    CHECK(tempoShownFeed(r, NAN, 10, 40, 200) == 200, "%u", r.whole);
    CHECK(tempoShownFeed(r, 0.0f, 20, 40, 200) == 200, "%u", r.whole);
    tempoShownReset(r);
    CHECK(tempoShownFeed(r, 90.0f, 30, 40, 200) == 90, "after a reset: %u", r.whole);
}

static void testFile() {
    GrooveSettings g;
    g.swing = 62;
    g.grid = kGrooveGrid8th;
    g.loopStart = 2;
    g.loopEnd = 3;
    for (uint8_t i = 0; i < kGrooveLayers; i++) g.humanize[i] = static_cast<uint8_t>(i * 10);
    uint8_t data[kGrooveFileSize];
    grooveWriteBlock(g, data);
    CHECK(std::memcmp(data, "GRV", 3) == 0 && data[3] == 1, "header");
    GrooveSettings r;
    CHECK(grooveReadBlock(r, data, kGrooveFileSize), "read back");
    CHECK(r.swing == 62 && r.grid == kGrooveGrid8th && r.loopStart == 2 && r.loopEnd == 3, "values");
    bool same = true;
    for (uint8_t i = 0; i < kGrooveLayers; i++) same = same && (r.humanize[i] == i * 10);
    CHECK(same, "humanize");

    GrooveSettings keep;
    CHECK(!grooveReadBlock(keep, data, kGrooveFileSize - 1), "short");
    uint8_t bad[kGrooveFileSize];
    std::memcpy(bad, data, sizeof bad);
    bad[4] = 80;
    CHECK(!grooveReadBlock(keep, bad, kGrooveFileSize), "swing out of range");
    std::memcpy(bad, data, sizeof bad);
    bad[5] = 2;
    CHECK(!grooveReadBlock(keep, bad, kGrooveFileSize), "grid");
    std::memcpy(bad, data, sizeof bad);
    bad[6] = 4;
    CHECK(!grooveReadBlock(keep, bad, kGrooveFileSize), "end before start");
    std::memcpy(bad, data, sizeof bad);
    bad[17] = 101;
    CHECK(!grooveReadBlock(keep, bad, kGrooveFileSize), "humanize");
    std::memcpy(bad, data, sizeof bad);
    bad[2] = 'X';
    CHECK(!grooveReadBlock(keep, bad, kGrooveFileSize), "tag");
    CHECK(keep.swing == kGrooveSwingMin && keep.loopEnd == 0, "a refused block changes nothing");

    // the defaults: straight, 16ths, the whole song, no HUMANIZE
    GrooveSettings def;
    grooveWriteBlock(def, data);
    CHECK(data[4] == 50 && data[5] == kGrooveGrid16th && data[6] == 1 && data[7] == 0 && data[8] == 0, "defaults");
    CHECK(grooveReadBlock(r, data, kGrooveFileSize), "defaults read");
}

int main() {
    testSwingShape();
    testDueWindow();
    testLoop();
    testStart();
    testHumanize();
    testTempoShown();
    testFile();
    std::printf("test_groove: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
