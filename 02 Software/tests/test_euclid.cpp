// Host-side tests for Euclidean rhythms (Core/Library/Global/Euclid.h).
//
// 1. Known rhythms from Toussaint (2005), e.g. E(3,8) = x..x..x.
// 2. Every steps/hits/rotate: hit count, maximal evenness (gaps differ by at most one step),
//    first hit on step 0 before rotation, rotation is a cyclic shift.
// 3. Laying out on a bank: REPLACE gives exactly the pattern's beats; MERGE keeps the base
//    beats and their fills; full banks report the dropped hits.

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <random>
#include <vector>

#include "Euclid.h"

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

static void testKnown() {
    struct {
        uint8_t hits, steps;
        const char* text;
    } known[] = {
        {1, 4, "x..."},     {2, 5, "x.x.."},       {3, 4, "x.xx"},          {3, 5, "x.x.x"},
        {3, 7, "x.x.x.."},  {3, 8, "x..x..x."},    {4, 7, "x.x.x.x"},       {4, 9, "x.x.x.x.."},
        {4, 11, "x..x..x..x."}, {5, 6, "x.xxxx"},  {5, 7, "x.xx.xx"},       {5, 8, "x.xx.xx."},
        {5, 9, "x.x.x.x.x"},    {5, 11, "x.x.x.x.x.."}, {5, 12, "x..x.x..x.x."},
        {5, 16, "x..x..x..x..x..."}, {7, 8, "x.xxxxxx"}, {7, 12, "x.xx.x.xx.x."},
        {4, 16, "x...x...x...x..."}, {16, 16, "xxxxxxxxxxxxxxxx"}, {0, 8, "........"},
    };
    char text[kEuclidMaxSteps + 1];
    for (const auto& k : known) {
        euclidText(euclidPattern(k.steps, k.hits, 0), k.steps, text);
        CHECK(!strcmp(text, k.text), "E(%u,%u) = %s, expected %s", k.hits, k.steps, text, k.text);
    }
    euclidText(euclidPattern(8, 3, 1), 8, text);
    CHECK(!strcmp(text, ".x..x..x"), "E(3,8) rotated 1 = %s", text);
    euclidText(euclidPattern(8, 3, 9), 8, text);
    CHECK(!strcmp(text, ".x..x..x"), "rotation wraps: %s", text);
    CHECK(euclidPattern(4, 9, 0) == 0xF, "more hits than steps fills every step");
    CHECK(euclidPattern(0, 3, 0) == 0 && euclidPattern(33, 3, 0) == 0, "invalid step counts give no hits");
    CHECK(euclidPattern(32, 32, 0) == 0xFFFFFFFFUL, "32 steps all hit");
}

static void testProperties() {
    for (uint8_t steps = 1; steps <= kEuclidMaxSteps; steps++) {
        for (uint8_t hits = 0; hits <= steps; hits++) {
            const uint32_t p = euclidPattern(steps, hits, 0);
            CHECK((steps == 32) || !(p >> steps), "E(%u,%u) has bits past the last step", hits, steps);
            CHECK(static_cast<uint8_t>(__builtin_popcount(p)) == hits, "E(%u,%u) has %d hits", hits, steps, __builtin_popcount(p));
            if (hits == 0) continue;
            CHECK(p & 1, "E(%u,%u) starts with a hit", hits, steps);
            // Gaps between consecutive hits (cyclic) take at most two neighbouring values.
            int minGap = 99, maxGap = 0, prev = -1, first = -1;
            for (int i = 0; i < steps; i++) {
                if (!(p & (1UL << i))) continue;
                if (prev >= 0) {
                    minGap = std::min(minGap, i - prev);
                    maxGap = std::max(maxGap, i - prev);
                } else {
                    first = i;
                }
                prev = i;
            }
            const int wrap = first + steps - prev;
            minGap = std::min(minGap, wrap);
            maxGap = std::max(maxGap, wrap);
            CHECK(maxGap - minGap <= 1, "E(%u,%u) gaps %d..%d not even", hits, steps, minGap, maxGap);
            for (uint8_t r = 0; r < steps; r++) {
                const uint32_t q = euclidPattern(steps, hits, r);
                for (uint8_t i = 0; i < steps; i++) {
                    const bool a = p & (1UL << i), b = q & (1UL << ((i + r) % steps));
                    if (a != b) {
                        CHECK(false, "E(%u,%u) rotate %u is not a cyclic shift", hits, steps, r);
                        break;
                    }
                }
            }
        }
    }
}

static int beatsAt(const Bank& b, uint16_t start) { return beatListFind(b, start) != -1; }

static void testApply() {
    // REPLACE: E(3,8) on 1/16 (200) in a 2-bar 4/4 song (6400): two cycles of 1600.
    Bank base, out;
    beatListAdd(base, 100, 6400);
    beatListAdd(base, 600, 6400);
    beatListRebuild(base, 6400);
    base.setBeatFill(1, 1, 2, 0, 0);  // 600: WAVE_C
    const uint32_t e38 = euclidPattern(8, 3, 0);
    CHECK(euclidApply(out, base, false, e38, 8, 200, 6400) == 0, "fits");
    CHECK(out.lastActiveBeatNum == 11, "3 hits x 4 cycles = 12 beats, got %d", out.lastActiveBeatNum + 1);
    for (uint16_t c = 0; c < 6400; c += 1600) {
        CHECK(beatsAt(out, c) && beatsAt(out, c + 600) && beatsAt(out, c + 1200), "hits at cycle %u", c);
    }
    CHECK(!beatsAt(out, 100), "REPLACE drops the old beats");

    // MERGE keeps the old beats and their fills; a hit on an old beat keeps that beat.
    CHECK(euclidApply(out, base, true, e38, 8, 200, 6400) == 0, "fits");
    CHECK(out.lastActiveBeatNum == 12, "12 hits + 1 extra old beat, got %d", out.lastActiveBeatNum + 1);
    CHECK(beatsAt(out, 100), "MERGE keeps beat at 100");
    const int16_t i600 = beatListFind(out, 600);
    CHECK(i600 != -1 && out.beatLibrary[i600].getFillType() == 1 && out.beatLibrary[i600].getFillPattern() == 2, "MERGE keeps the fill of the beat a hit landed on");

    // Pattern longer than the song: cut at the song end.
    CHECK(euclidApply(out, base, false, euclidPattern(32, 32, 0), 32, 3200, 6400) == 0, "fits");
    CHECK(out.lastActiveBeatNum == 1, "only steps 0 and 3200 are inside a 6400 song, got %d", out.lastActiveBeatNum + 1);

    // Too many hits: the bank fills up and the rest are counted.
    const uint16_t dropped = euclidApply(out, base, false, euclidPattern(16, 16, 0), 16, 50, 6400);
    CHECK(out.lastActiveBeatNum == kBeatLibrarySize - 1 && dropped == 128 - kBeatLibrarySize, "full bank: %d beats, %u dropped", out.lastActiveBeatNum + 1, dropped);

    // Zero hits in REPLACE empties the layer; in MERGE leaves the base.
    euclidApply(out, base, false, 0, 8, 200, 6400);
    CHECK(out.lastActiveBeatNum == -1, "no hits, no beats");
    euclidApply(out, base, true, 0, 8, 200, 6400);
    CHECK(out.lastActiveBeatNum == 1 && beatsAt(out, 100) && beatsAt(out, 600), "no hits keeps the base");

    // Random settings: the result always satisfies the sequencer's bank rules.
    std::mt19937 rng(7);
    const uint16_t grids[] = {50, 100, 200, 400, 800, 1600, 3200};
    for (int n = 0; n < 20000; n++) {
        const uint16_t song = static_cast<uint16_t>(800 * (1 + rng() % 8) * (1 + rng() % 8));
        const uint8_t steps = static_cast<uint8_t>(1 + rng() % 32);
        const uint32_t p = euclidPattern(steps, static_cast<uint8_t>(rng() % (steps + 1)), static_cast<uint8_t>(rng() % steps));
        const uint16_t grid = grids[rng() % 7];
        const bool merge = rng() % 2;
        euclidApply(out, base, merge, p, steps, grid, song);
        bool sorted = true;
        for (int16_t i = 0; i <= out.lastActiveBeatNum; i++) {
            const Beat& b = out.beatLibrary[i];
            const uint16_t end = (i < out.lastActiveBeatNum) ? out.beatLibrary[i + 1].getStartInterval() : song;
            if (!b.getActive() || b.getStartInterval() >= song || b.getEndInterval() != end || (i && out.beatLibrary[i - 1].getStartInterval() >= b.getStartInterval())) sorted = false;
        }
        CHECK(sorted, "bank rules broken: steps %u grid %u song %u merge %d", steps, grid, song, merge);
        for (int16_t i = out.lastActiveBeatNum + 1; i < static_cast<int16_t>(kBeatLibrarySize); i++) {
            if (out.beatLibrary[i].getActive()) {
                CHECK(false, "active beat past the end");
                break;
            }
        }
    }
}

static void testAccents() {
    char text[kEuclidMaxSteps + 1];
    euclidText(euclidPattern(8, 5, 0), 8, text, euclidAccents(8, 5, 0, 2));
    CHECK(!strcmp(text, "X.xX.xx."), "E(5,8) with 2 accents = %s", text);
    euclidText(euclidPattern(8, 5, 0), 8, text, euclidAccents(8, 5, 0, 0));
    CHECK(!strcmp(text, "x.xx.xx."), "no accents shows plain hits: %s", text);
    euclidText(euclidPattern(8, 5, 0), 8, text, euclidAccents(8, 5, 0, 5));
    CHECK(!strcmp(text, "x.xx.xx."), "all hits accented is the plain pattern: %s", text);
    euclidText(euclidPattern(8, 5, 1), 8, text, euclidAccents(8, 5, 1, 2));
    CHECK(!strcmp(text, ".X.xX.xx"), "accents rotate with the pattern: %s", text);
    euclidText(euclidPattern(16, 4, 0), 16, text, euclidAccents(16, 4, 0, 1));
    CHECK(!strcmp(text, "X...x...x...x..."), "one accent on the first hit: %s", text);

    // Every steps/hits/accents/rotate: accents are a subset of the hits, the right count, and
    // spread evenly over the hits (gaps between accents, counted in hits, differ by <= 1).
    for (uint8_t steps = 1; steps <= kEuclidMaxSteps; steps++) {
        for (uint8_t hits = 1; hits <= steps; hits++) {
            for (uint8_t acc = 0; acc <= hits; acc++) {
                for (uint8_t rot = 0; rot < steps; rot += (steps > 8 ? 5 : 1)) {
                    const uint32_t p = euclidPattern(steps, hits, rot), a = euclidAccents(steps, hits, rot, acc);
                    if ((a & ~p) || (__builtin_popcount(a) != ((acc == 0) ? hits : acc))) {
                        CHECK(false, "accents %u of E(%u,%u) rot %u: wrong set", acc, hits, steps, rot);
                        continue;
                    }
                    if ((acc == 0) || (acc == hits)) continue;
                    int k = 0, first = -1, prev = -1, minGap = 99, maxGap = 0;
                    for (int i = 0; i < steps; i++) {
                        const int s = (i + rot) % steps;
                        if (!(p & (1UL << s))) continue;
                        if (a & (1UL << s)) {
                            if (prev >= 0) minGap = std::min(minGap, k - prev), maxGap = std::max(maxGap, k - prev);
                            else first = k;
                            prev = k;
                        }
                        k++;
                    }
                    const int wrap = first + hits - prev;
                    minGap = std::min(minGap, wrap), maxGap = std::max(maxGap, wrap);
                    CHECK(maxGap - minGap <= 1, "accents %u of E(%u,%u): gaps %d..%d", acc, hits, steps, minGap, maxGap);
                }
            }
        }
    }

    // On a bank: unaccented new hits are GHOST, accented FLAT; a hit on a beat already there
    // keeps that beat untouched.
    Bank base, out;
    beatListAdd(base, 600, 3200);
    beatListRebuild(base, 3200);
    base.setBeatFill(0, 1, 2, 0, 0);  // WAVE_C on the beat at 600
    const uint32_t p = euclidPattern(8, 5, 0), a = euclidAccents(8, 5, 0, 2);  // X.xX.xx. on 1:16
    euclidApply(out, base, true, p, 8, 200, 3200, a);
    const uint16_t at[] = {0, 400, 600, 1000, 1200};
    const uint8_t want[] = {0, 1, 0, 1, 1};  // fill pattern: 0 FLAT, 1 GHOST; 600 keeps WAVE_C
    for (int c = 0; c < 2; c++) {
        for (int i = 0; i < 5; i++) {
            const int16_t idx = beatListFind(out, static_cast<uint16_t>(at[i] + c * 1600));
            if (idx < 0) { CHECK(false, "missing hit at %u", at[i] + c * 1600); continue; }
            const Beat& b = out.beatLibrary[idx];
            if ((at[i] == 600) && (c == 0)) {
                CHECK(b.getFillType() == 1 && b.getFillPattern() == 2, "existing beat keeps its fill");
            } else {
                CHECK(b.getFillType() == 0 && b.getFillPattern() == want[i], "hit at %u: pattern %u, want %u", at[i] + c * 1600, b.getFillPattern(), want[i]);
            }
        }
    }
    euclidApply(out, base, false, p, 8, 200, 3200);  // no accent mask: all FLAT, as before
    bool flat = true;
    for (int16_t i = 0; i <= out.lastActiveBeatNum; i++) flat = flat && (out.beatLibrary[i].getFillPattern() == 0);
    CHECK(flat && out.lastActiveBeatNum == 9, "without accents every hit is FLAT");
}

static void testSettings() {
    // Defaults, as the page started before.
    EuclidSettings d;
    CHECK(d.steps == 16 && d.hits == 4 && d.rotate == 0 && d.grid == 2 && d.merge == 0 && d.accents == 0, "defaults");

    // Clamping brings every field into range.
    EuclidSettings w;
    w.steps = 0;
    w.hits = 9;
    w.rotate = 9;
    w.accents = 9;
    w.grid = 200;
    w.merge = 7;
    EuclidSettings c = euclidSettingsClamp(w, 7, 2);
    CHECK(c.steps == 1 && c.hits == 1 && c.rotate == 0 && c.accents == 1 && c.grid == 2 && c.merge == 1, "clamped: %u %u %u %u %u %u", c.steps, c.hits, c.rotate, c.accents, c.grid, c.merge);
    w = EuclidSettings();
    w.steps = 99;
    w.hits = 99;
    c = euclidSettingsClamp(w, 7, 2);
    CHECK(c.steps == kEuclidMaxSteps && c.hits == kEuclidMaxSteps, "steps and hits capped at %u", kEuclidMaxSteps);
    w = EuclidSettings();
    w.steps = 8;
    w.hits = 5;
    w.rotate = 7;
    w.accents = 3;
    w.grid = 6;
    w.merge = 1;
    c = euclidSettingsClamp(w, 7, 2);
    CHECK(c.steps == 8 && c.hits == 5 && c.rotate == 7 && c.accents == 3 && c.grid == 6 && c.merge == 1, "a valid set is unchanged");

    // A different accent count per layer survives a round trip through the block.
    EuclidSettings sets[kEuclidFileLayers];
    for (uint8_t i = 0; i < kEuclidFileLayers; i++) {
        sets[i].steps = static_cast<uint8_t>(8 + i);
        sets[i].hits = static_cast<uint8_t>(3 + i % 4);
        sets[i].rotate = static_cast<uint8_t>(i % 3);
        sets[i].accents = static_cast<uint8_t>(i % 3);
        sets[i].grid = static_cast<uint8_t>(i % 7);
        sets[i].merge = static_cast<uint8_t>(i & 1);
    }
    uint8_t block[kEuclidFileSize];
    euclidWriteBlock(sets, block);
    CHECK(kEuclidFileSize == 64 && block[0] == 'E' && block[1] == 'U' && block[2] == 'C' && block[3] == 1, "block header and size");
    EuclidSettings back[kEuclidFileLayers];
    CHECK(euclidReadBlock(back, block, kEuclidFileSize, 7, 2), "block reads");
    bool same = true;
    for (uint8_t i = 0; i < kEuclidFileLayers; i++) same = same && back[i].steps == sets[i].steps && back[i].hits == sets[i].hits && back[i].rotate == sets[i].rotate && back[i].accents == sets[i].accents && back[i].grid == sets[i].grid && back[i].merge == sets[i].merge;
    CHECK(same, "every layer keeps its own set");
    CHECK(back[0].accents != back[1].accents && back[1].accents != back[2].accents, "the accents differ by layer");

    // Bad or missing blocks leave the sets alone.
    EuclidSettings keep[kEuclidFileLayers];
    keep[3].steps = 12;
    uint8_t bad[kEuclidFileSize];
    memcpy(bad, block, sizeof bad);
    bad[0] = 'X';
    CHECK(!euclidReadBlock(keep, bad, kEuclidFileSize, 7, 2) && keep[3].steps == 12, "wrong marker");
    memcpy(bad, block, sizeof bad);
    bad[3] = 2;
    CHECK(!euclidReadBlock(keep, bad, kEuclidFileSize, 7, 2) && keep[3].steps == 12, "unknown version");
    CHECK(!euclidReadBlock(keep, block, kEuclidFileSize - 1, 7, 2) && keep[3].steps == 12, "short block");
    CHECK(!euclidReadBlock(keep, block, 0, 7, 2), "no block");
    // Out-of-range bytes in a block are clamped, not trusted.
    memcpy(bad, block, sizeof bad);
    bad[4] = 200;
    bad[5] = 200;
    bad[6] = 200;
    bad[7] = 200;
    bad[8] = 200;
    bad[9] = 200;
    CHECK(euclidReadBlock(keep, bad, kEuclidFileSize, 7, 2) && keep[0].steps == kEuclidMaxSteps && keep[0].hits == kEuclidMaxSteps && keep[0].rotate == 0 && keep[0].grid == 2 && keep[0].accents == kEuclidMaxSteps && keep[0].merge == 1, "values from a file are clamped");

    // The same pattern with different accents gives different beats on two layers.
    Bank base, a, b;
    beatListClear(base);
    const uint32_t p = euclidPattern(8, 5, 0);
    euclidApply(a, base, false, p, 8, 200, 1600, euclidAccents(8, 5, 0, 2));
    euclidApply(b, base, false, p, 8, 200, 1600, euclidAccents(8, 5, 0, 4));
    int ghostA = 0, ghostB = 0;
    for (int16_t i = 0; i <= a.lastActiveBeatNum; i++) ghostA += (a.beatLibrary[i].getFillPattern() == 1);
    for (int16_t i = 0; i <= b.lastActiveBeatNum; i++) ghostB += (b.beatLibrary[i].getFillPattern() == 1);
    CHECK(ghostA == 3 && ghostB == 1, "2 accents leave 3 ghosts, 4 accents leave 1: %d %d", ghostA, ghostB);
}

// A triplet grid: step k of a pattern sits at the rounded k x period / 3, so three steps of 1:8T are exactly one
// beat (no drift), and the grid list EUCLID offers is the eleven single grids.
static void testTripletGrid() {
    const QuantizeSpec t8 = quantizeSpec(9);  // 1:8T
    Bank out, base;
    const uint16_t song = 3200;
    // E(3,8) = x..x..x. on 1:8T: hits at steps 0, 3, 6 of each cycle of 8 steps.
    CHECK(euclidApply(out, base, false, euclidPattern(8, 3, 0), 8, t8, song) == 0, "fits");
    std::vector<uint16_t> want;
    for (uint32_t cycle = 0; (cycle * 800 + 1) / 3 < song; cycle += 8) {
        for (uint32_t i : {0u, 3u, 6u}) {
            const uint32_t at = ((cycle + i) * 800 + 1) / 3;
            if (at < song) want.push_back(static_cast<uint16_t>(at));
        }
    }
    std::vector<uint16_t> got;
    for (int16_t i = 0; i <= out.lastActiveBeatNum; i++) got.push_back(out.beatLibrary[i].getStartInterval());
    CHECK(got == want, "E(3,8) on 1:8T: %zu beats, expected %zu", got.size(), want.size());
    CHECK((got.size() >= 4) && (got[0] == 0) && (got[1] == 800) && (got[2] == 1600) && (got[3] == 2133), "first hits 0, 800, 1600, 2133");
    // Every step on 1:16T over a 4-beat song: 24 points, the last at 3066.
    CHECK(euclidApply(out, base, false, euclidPattern(24, 24, 0), 24, quantizeSpec(8), song) == 0 && out.lastActiveBeatNum == 23, "24 steps of 1:16T");
    CHECK(out.beatLibrary[23].getStartInterval() == 3067 || out.beatLibrary[23].getStartInterval() == 3066, "last 1:16T point: %u", out.beatLibrary[23].getStartInterval());
    // A straight grid through the spec gives what the plain step gave.
    Bank a, b;
    euclidApply(a, base, false, euclidPattern(8, 5, 2), 8, quantizeSpec(2), 3200);
    euclidApply(b, base, false, euclidPattern(8, 5, 2), 8, static_cast<uint16_t>(200), 3200);
    bool same = a.lastActiveBeatNum == b.lastActiveBeatNum;
    for (int16_t i = 0; same && i <= a.lastActiveBeatNum; i++) same = a.beatLibrary[i].getStartInterval() == b.beatLibrary[i].getStartInterval();
    CHECK(same, "1:16 by grid or by step");
    // The grids EUCLID offers: indices 0..10; a settings block with a mixed grid or OFF reads as the default.
    CHECK(kEuclidGridCount == 11 && quantizeIsSingleGrid(0) && quantizeIsSingleGrid(kEuclidGridCount - 1) && !quantizeIsSingleGrid(kEuclidGridCount), "EUCLID offers exactly the single grids");
    EuclidSettings w;
    w.grid = 10;
    CHECK(euclidSettingsClamp(w, kEuclidGridCount, 2).grid == 10, "1:4T is offered");
    w.grid = 11;
    CHECK(euclidSettingsClamp(w, kEuclidGridCount, 2).grid == 2, "a mixed grid is not: default");
    w.grid = 13;
    CHECK(euclidSettingsClamp(w, kEuclidGridCount, 2).grid == 2, "OFF is not: default");
}

// The settings per song part (V1.22): the accents (and every other field) of a layer differ from part to part and survive the file.
static void testBanks() {
    EuclidSettings sets[kEuclidFileLayers][kEuclidBanks];
    for (uint8_t l = 0; l < kEuclidFileLayers; l++) {
        for (uint8_t b = 0; b < kEuclidBanks; b++) {
            EuclidSettings s;
            s.steps = static_cast<uint8_t>(8 + l + b);
            s.hits = static_cast<uint8_t>(3 + (l + b) % 4);
            s.rotate = static_cast<uint8_t>((l + b) % 3);
            s.accents = static_cast<uint8_t>(b % 3);  // part A none, part B one, part C two...
            s.grid = static_cast<uint8_t>((l + 2 * b) % 7);
            s.merge = static_cast<uint8_t>((l + b) & 1);
            sets[l][b] = s;
        }
    }
    uint8_t block[kEuclidBankFileSize];
    euclidBankWriteBlock(sets, block);
    CHECK(kEuclidBankFileSize == 304 && block[0] == 'E' && block[1] == 'U' && block[2] == 'B' && block[3] == 1, "EUB header and size");
    EuclidSettings back[kEuclidFileLayers][kEuclidBanks];
    CHECK(euclidBankReadBlock(back, block, kEuclidBankFileSize, 7, 2), "the block reads");
    bool same = true;
    for (uint8_t l = 0; l < kEuclidFileLayers; l++) {
        for (uint8_t b = 0; b < kEuclidBanks; b++) {
            same = same && back[l][b].steps == sets[l][b].steps && back[l][b].hits == sets[l][b].hits && back[l][b].rotate == sets[l][b].rotate && back[l][b].accents == sets[l][b].accents && back[l][b].grid == sets[l][b].grid && back[l][b].merge == sets[l][b].merge;
        }
    }
    CHECK(same, "every layer keeps its own set in every part");
    CHECK(back[4][0].accents == 0 && back[4][1].accents == 1 && back[4][2].accents == 2, "the accents differ by part, as saved");
    CHECK(back[0][0].steps != back[0][1].steps, "so do the steps");

    // Bad or missing blocks leave the sets alone.
    EuclidSettings keep[kEuclidFileLayers][kEuclidBanks];
    keep[3][2].steps = 12;
    uint8_t bad[kEuclidBankFileSize];
    memcpy(bad, block, sizeof bad);
    bad[2] = 'C';  // the layer block's marker is not this block
    CHECK(!euclidBankReadBlock(keep, bad, kEuclidBankFileSize, 7, 2) && keep[3][2].steps == 12, "wrong marker");
    memcpy(bad, block, sizeof bad);
    bad[3] = 2;
    CHECK(!euclidBankReadBlock(keep, bad, kEuclidBankFileSize, 7, 2) && keep[3][2].steps == 12, "unknown version");
    CHECK(!euclidBankReadBlock(keep, block, kEuclidBankFileSize - 1, 7, 2) && keep[3][2].steps == 12, "short block");
    CHECK(!euclidBankReadBlock(keep, block, 0, 7, 2), "no block");
    {   // the old block is no EUB block and the other way round
        uint8_t old[kEuclidFileSize];
        EuclidSettings layers[kEuclidFileLayers];
        euclidWriteBlock(layers, old);
        CHECK(!euclidBankReadBlock(keep, old, kEuclidFileSize, 7, 2), "an EUC block is not an EUB block");
    }
    // Out-of-range bytes are clamped.
    memcpy(bad, block, sizeof bad);
    for (uint8_t i = 4; i < 10; i++) bad[i] = 200;
    CHECK(euclidBankReadBlock(keep, bad, kEuclidBankFileSize, 7, 2) && keep[0][0].steps == kEuclidMaxSteps && keep[0][0].hits == kEuclidMaxSteps && keep[0][0].rotate == 0 && keep[0][0].grid == 2 && keep[0][0].merge == 1, "values from a file are clamped");

    // A song from before V1.22 (only the EUC block): every part of a layer starts with the layer's set, so it shows what it did before.
    EuclidSettings layers[kEuclidFileLayers];
    for (uint8_t l = 0; l < kEuclidFileLayers; l++) {
        layers[l].steps = static_cast<uint8_t>(10 + l);
        layers[l].accents = static_cast<uint8_t>(l % 3);
        layers[l].hits = static_cast<uint8_t>(4 + l % 3);
    }
    EuclidSettings spread[kEuclidFileLayers][kEuclidBanks];
    euclidSpreadLayerSets(layers, spread);
    bool all = true;
    for (uint8_t l = 0; l < kEuclidFileLayers; l++) {
        for (uint8_t b = 0; b < kEuclidBanks; b++) all = all && spread[l][b].steps == layers[l].steps && spread[l][b].accents == layers[l].accents && spread[l][b].hits == layers[l].hits;
    }
    CHECK(all, "an old song: every part has the layer's set");

    // The EUC block (for firmware that reads only that) carries part A.
    EuclidSettings partA[kEuclidFileLayers];
    euclidSetsOfBank(sets, 0, partA);
    bool a = true;
    for (uint8_t l = 0; l < kEuclidFileLayers; l++) a = a && partA[l].steps == sets[l][0].steps && partA[l].accents == sets[l][0].accents;
    CHECK(a, "part A for the EUC block");
    euclidSetsOfBank(sets, 3, partA);
    CHECK(partA[2].steps == sets[2][3].steps, "any part");
    euclidSetsOfBank(sets, 9, partA);
    CHECK(partA[2].steps == sets[2][0].steps, "a part that does not exist gives part A");
}

int main() {
    testBanks();
    testSettings();
    testKnown();
    testProperties();
    testApply();
    testAccents();
    testTripletGrid();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
