// Host-side test of the automation (Automation.h): the events of a lane against a brute-force model, the file block (round trip, damaged
// blocks leave nothing half filled) and the recorder (held gestures across a loop and a stop).

#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "Automation.h"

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

static std::mt19937 rng(77);
static uint32_t rnd(uint32_t n) { return std::uniform_int_distribution<uint32_t>(0, n - 1)(rng); }

// A lane is valid when it is sorted with a gap between events, every event is non-empty and inside the song.
static bool valid(const AutoLaneData& l, uint16_t song) {
    if (l.count > kAutoMaxEvents) return false;
    for (uint8_t i = 0; i < l.count; i++) {
        if (l.ev[i].start >= l.ev[i].end || l.ev[i].end > song) return false;
        if (i > 0 && l.ev[i].start <= l.ev[i - 1].end) return false;
    }
    return true;
}

// The model: one flag per point of the song.
static std::vector<bool> model(const AutoLaneData& l, uint16_t song) {
    std::vector<bool> m(song, false);
    for (uint8_t i = 0; i < l.count; i++)
        for (uint16_t p = l.ev[i].start; p < l.ev[i].end && p < song; p++) m[p] = true;
    return m;
}

static void testLane() {
    AutoLaneData l;
    autoClearLane(l);
    CHECK(!autoActive(l, 0) && autoFind(l, 5) == -1, "an empty lane is never active");
    CHECK(autoAdd(l, 100, 200, 3200) && l.count == 1 && autoActive(l, 100) && autoActive(l, 199) && !autoActive(l, 200) && !autoActive(l, 99), "one event: start included, end not");
    CHECK(!autoAdd(l, 300, 300, 3200) && !autoAdd(l, 400, 300, 3200) && !autoAdd(l, 3200, 3300, 3200) && !autoAdd(l, 5000, 6000, 3200) && l.count == 1, "empty or outside spans are refused");
    CHECK(autoAdd(l, 3000, 9999, 3200) && l.count == 2 && l.ev[1].end == 3200, "an end past the song is cut at it");
    CHECK(autoAdd(l, 200, 400, 3200) && l.count == 2 && l.ev[0].start == 100 && l.ev[0].end == 400, "touching events become one");
    CHECK(autoAdd(l, 350, 3100, 3200) && l.count == 1 && l.ev[0].start == 100 && l.ev[0].end == 3200, "an event that reaches others takes them over");
    CHECK(autoRemoveAt(l, 1500) && l.count == 0 && !autoRemoveAt(l, 1500), "remove the event at a point, none left");
    // A lane holds eight events.
    autoClearLane(l);
    for (uint16_t i = 0; i < 8; i++) CHECK(autoAdd(l, static_cast<uint16_t>(i * 400), static_cast<uint16_t>(i * 400 + 100), 3200), "event %u fits", i);
    CHECK(l.count == 8 && !autoAdd(l, 150, 250, 3200) && l.count == 8 && valid(l, 3200), "a ninth separate event is refused, the lane is unchanged");
    CHECK(autoAdd(l, 90, 160, 3200) && l.count == 8 && l.ev[0].start == 0 && l.ev[0].end == 160, "but one that merges fits");
    // Stretch.
    autoClearLane(l);
    autoAdd(l, 100, 200, 3200);
    autoAdd(l, 400, 500, 3200);
    autoAdd(l, 1000, 1100, 3200);
    CHECK(autoSetEnd(l, 0, 300, 3200) && l.ev[0].end == 300 && l.count == 3, "stretched");
    CHECK(autoSetEnd(l, 0, 450, 3200) && l.count == 2 && l.ev[0].start == 100 && l.ev[0].end == 500, "stretched into the next: they are one");
    CHECK(autoSetEnd(l, 0, 150, 3200) && l.ev[0].end == 150 && l.count == 2, "shortened");
    CHECK(!autoSetEnd(l, 0, 100, 3200) && !autoSetEnd(l, 0, 50, 3200) && !autoSetEnd(l, 5, 400, 3200) && !autoSetEnd(l, -1, 400, 3200), "an empty event or a bad index is refused");
    CHECK(autoSetEnd(l, 1, 9000, 3200) && l.ev[1].end == 3200, "cut at the song end");
    // Random operations against the model.
    for (int n = 0; n < 20000; n++) {
        const uint16_t song = static_cast<uint16_t>(200 + rnd(6000));
        AutoLaneData a;
        autoClearLane(a);
        std::vector<bool> m(song, false);
        for (int step = 0; step < 30; step++) {
            const uint32_t op = rnd(5);
            const uint16_t s = static_cast<uint16_t>(rnd(song)), e = static_cast<uint16_t>(s + 1 + rnd(song / 3));
            const AutoLaneData before = a;
            if (op < 3) {
                const bool ok = autoAdd(a, s, e, song);
                if (ok) {
                    for (uint16_t p = s; p < e && p < song; p++) m[p] = true;
                } else {
                    CHECK(memcmp(&before, &a, sizeof a) == 0 || before.count == a.count, "a refused add changes nothing");
                }
            } else if (op == 3) {
                const int8_t idx = autoFind(a, s);
                const bool removed = autoRemoveAt(a, s);
                CHECK(removed == (idx >= 0), "remove finds what find finds");
                if (removed) {
                    for (uint16_t p = before.ev[idx].start; p < before.ev[idx].end; p++) m[p] = false;
                }
            } else if (a.count) {
                const int8_t idx = static_cast<int8_t>(rnd(a.count));
                const AutoEvent was = a.ev[idx];
                const uint16_t newEnd = static_cast<uint16_t>(was.start + 1 + rnd(song / 2));
                if (autoSetEnd(a, idx, newEnd, song)) {
                    const uint16_t cut = newEnd > song ? song : newEnd;
                    for (uint16_t p = was.start; p < was.end; p++) m[p] = false;
                    for (uint16_t p = was.start; p < cut; p++) m[p] = true;
                }
            }
            if (!valid(a, song)) {
                CHECK(false, "the lane is valid after step %d (song %u, op %u)", step, song, op);
                break;
            }
            if (model(a, song) != m) {
                CHECK(false, "the lane matches the model after step %d (song %u, op %u)", step, song, op);
                break;
            }
        }
        for (uint16_t p = 0; p < song; p += 37) CHECK(autoActive(a, p) == m[p], "autoActive at %u", p);
    }
}

// The block through callbacks.
static void sinkToVector(void* ctx, const uint8_t* d, size_t n) {
    std::vector<uint8_t>& v = *static_cast<std::vector<uint8_t>*>(ctx);
    v.insert(v.end(), d, d + n);
}
static std::vector<uint8_t> written(const AutoSet& s) {
    std::vector<uint8_t> v;
    autoWriteBlock(s, sinkToVector, &v);
    return v;
}
struct Reader {
    const std::vector<uint8_t>* v;
    size_t pos;
    size_t cutAt;
};
static bool sourceFromVector(void* ctx, uint8_t* d, size_t n) {
    Reader& r = *static_cast<Reader*>(ctx);
    if (r.pos + n > r.v->size() || r.pos + n > r.cutAt) return false;
    memcpy(d, r.v->data() + r.pos, n);
    r.pos += n;
    return true;
}
static bool readBack(AutoSet& s, const std::vector<uint8_t>& v, size_t cutAt = 0xFFFFFFF) {
    Reader r = {&v, 0, cutAt};
    return autoReadBlock(s, sourceFromVector, &r);
}
static bool sameSet(const AutoSet& a, const AutoSet& b) {
    for (uint8_t l = 0; l < kAutoLayers; l++)
        for (uint8_t bk = 0; bk < kAutoBanks; bk++)
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                const AutoLaneData &x = a.lane[l][bk][k], &y = b.lane[l][bk][k];
                if (x.count != y.count) return false;
                for (uint8_t i = 0; i < x.count; i++)
                    if (x.ev[i].start != y.ev[i].start || x.ev[i].end != y.ev[i].end) return false;
            }
    return true;
}

static void testBlock() {
    static AutoSet s, back;
    autoClearAll(s);
    auto v = written(s);
    CHECK(v.size() == kAutoBlockHeader + kAutoLayers * kAutoBanks && autoBlockBytes(s) == v.size() && v.size() == 54, "an empty set is 54 bytes: %zu", v.size());
    CHECK(v[0] == 'A' && v[1] == 'U' && v[2] == 'T' && v[3] == 1, "AUT, version 1");
    CHECK(readBack(back, v) && autoCountAll(back) == 0, "the empty block reads");
    // A set with events everywhere.
    for (uint8_t l = 0; l < kAutoLayers; l++)
        for (uint8_t b = 0; b < kAutoBanks; b++)
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                if (rnd(3) == 0) continue;
                const uint8_t n = static_cast<uint8_t>(1 + rnd(kAutoMaxEvents));
                for (uint8_t i = 0; i < n; i++) autoAdd(s.lane[l][b][k], static_cast<uint16_t>(i * 700 + rnd(300)), static_cast<uint16_t>(i * 700 + 400 + rnd(250)), 6400);
            }
    v = written(s);
    CHECK(autoBlockBytes(s) == v.size(), "the size function matches what is written: %u vs %zu", static_cast<unsigned>(autoBlockBytes(s)), v.size());
    autoClearAll(back);
    CHECK(readBack(back, v) && sameSet(s, back) && autoCountAll(s) == autoCountAll(back), "the block round trips (%u events)", autoCountAll(s));
    // Damage: nothing half filled.
    {
        static AutoSet keep;
        for (size_t cut = 0; cut < v.size(); cut += 11) {  // a short read anywhere
            autoClearAll(keep);
            autoAdd(keep.lane[2][1][0], 1, 9, 100);
            CHECK(!readBack(keep, v, cut) && autoCountAll(keep) == 0, "a block cut at %zu gives an empty set", cut);
        }
        // Where the first lane with events sits in the block: the position of its count byte.
        size_t firstCount = 0;
        {
            size_t p = kAutoBlockHeader;
            for (uint8_t n = 0; n < kAutoLayers * kAutoBanks && !firstCount; n++) {
                const uint8_t mask = v[p++];
                if (mask) firstCount = p;
                else continue;
            }
        }
        CHECK(firstCount != 0, "the test set has a lane with events");
        for (int variant = 0; variant < 6; variant++) {
            std::vector<uint8_t> bad = v;
            switch (variant) {
                case 0: bad[0] = 'X'; break;                                // the marker
                case 1: bad[3] = 9; break;                                  // the version
                case 2: bad[kAutoBlockHeader] = 0xFF; break;                // a mask with bits that are no lane
                case 3: bad[firstCount] = 0; break;                         // a count of 0 for a lane the mask says has events
                case 4: bad[firstCount] = kAutoMaxEvents + 1; break;        // a count past the most a lane holds
                default: bad.push_back(0); break;                           // trailing data after the block is not this block's business
            }
            static AutoSet keep2;
            autoClearAll(keep2);
            autoAdd(keep2.lane[0][0][0], 1, 9, 100);
            const bool ok = readBack(keep2, bad);
            if (variant == 5) CHECK(ok && sameSet(keep2, s), "trailing bytes are left alone");
            else CHECK(!ok && autoCountAll(keep2) == 0, "damage %d: refused, nothing half filled", variant);
        }
        // An event whose end is not after its start, and events that touch or are out of order.
        for (int variant = 0; variant < 3; variant++) {
            std::vector<uint8_t> bad = v;
            size_t p = firstCount;  // count byte of the first lane; its first event follows
            if (variant == 0) {
                bad[p + 3] = bad[p + 1];  // end := start
                bad[p + 4] = bad[p + 2];
            } else if (bad[p] >= 2) {
                const size_t second = p + 1 + 4;  // the second event
                if (variant == 1) {  // the second begins where the first ends: they would have been one
                    bad[second] = bad[p + 3];
                    bad[second + 1] = bad[p + 4];
                } else {  // the second begins before the first
                    bad[second] = 0;
                    bad[second + 1] = 0;
                }
            } else {
                continue;
            }
            static AutoSet keep3;
            autoClearAll(keep3);
            autoAdd(keep3.lane[1][1][1], 2, 8, 100);
            CHECK(!readBack(keep3, bad) && autoCountAll(keep3) == 0, "bad events (variant %d): refused, nothing half filled", variant);
        }
    }
}

struct Got {
    uint8_t layer, bank, lane;
    uint16_t start, end;
};

static void testRecorder() {
    AutoRecorder r;
    autoRecReset(r);
    std::vector<Got> got;
    auto emit = [&got](uint8_t l, uint8_t b, uint8_t k, uint16_t s, uint16_t e) { got.push_back({l, b, k, s, e}); };
    // A throw held from 400 to 900.
    autoRecTick(r, 400, 3200, 0, true, emit);
    autoRecPress(r, 3, AUTO_ECHO, 400, 0);
    autoRecTick(r, 600, 3200, 0, true, emit);
    autoRecRelease(r, 3, AUTO_ECHO, 900, emit);
    CHECK(got.size() == 1 && got[0].layer == 3 && got[0].lane == AUTO_ECHO && got[0].start == 400 && got[0].end == 900 && got[0].bank == 0, "a held throw is one event");
    // A press and a release at the same point is nothing; a second press while one is open is ignored.
    got.clear();
    autoRecPress(r, 1, AUTO_VERB, 1000, 0);
    autoRecRelease(r, 1, AUTO_VERB, 1000, emit);
    autoRecPress(r, 2, AUTO_DROP, 1100, 0);
    autoRecPress(r, 2, AUTO_DROP, 1500, 0);
    autoRecRelease(r, 2, AUTO_DROP, 1700, emit);
    autoRecRelease(r, 2, AUTO_DROP, 1800, emit);
    CHECK(got.size() == 1 && got[0].start == 1100 && got[0].end == 1700, "an empty press is dropped, a second press while held is ignored, a release without a press is nothing");
    // Held across the loop: cut at the song end, goes on from 0 in the bank then playing.
    got.clear();
    autoRecReset(r);
    autoRecTick(r, 3000, 3200, 1, true, emit);
    autoRecPress(r, 4, AUTO_DROP, 3000, 1);
    autoRecTick(r, 3150, 3200, 1, true, emit);
    autoRecTick(r, 20, 3200, 2, true, emit);  // looped, the chain moved to bank 2
    CHECK(got.size() == 1 && got[0].bank == 1 && got[0].start == 3000 && got[0].end == 3200, "cut at the song end in the bank it began in");
    autoRecRelease(r, 4, AUTO_DROP, 300, emit);
    CHECK(got.size() == 2 && got[1].bank == 2 && got[1].start == 0 && got[1].end == 300, "and goes on from the start in the next bank");
    // Stopped while held: closed at the last point seen.
    got.clear();
    autoRecReset(r);
    autoRecTick(r, 100, 3200, 0, true, emit);
    autoRecPress(r, 0, AUTO_ECHO, 100, 0);
    autoRecPress(r, 9, AUTO_VERB, 150, 0);
    autoRecTick(r, 700, 3200, 0, true, emit);
    autoRecTick(r, 700, 3200, 0, false, emit);
    CHECK(got.size() == 2 && got[0].end == 700 && got[1].end == 700 && got[0].start == 100 && got[1].start == 150, "stopping closes what is held at the last point seen");
    autoRecTick(r, 0, 3200, 0, false, emit);
    CHECK(got.size() == 2, "nothing more while stopped");
    // Bad indices are ignored.
    autoRecPress(r, 10, 0, 5, 0);
    autoRecPress(r, 0, 3, 5, 0);
    autoRecRelease(r, 10, 0, 50, emit);
    CHECK(got.size() == 2, "layers and lanes that do not exist are ignored");
    // Several loops in a row (a held gesture across three loops).
    got.clear();
    autoRecReset(r);
    autoRecTick(r, 2000, 3200, 0, true, emit);
    autoRecPress(r, 5, AUTO_ECHO, 2000, 0);
    for (int loop = 0; loop < 3; loop++) {
        autoRecTick(r, 3199, 3200, 0, true, emit);
        autoRecTick(r, 5, 3200, 0, true, emit);
    }
    CHECK(got.size() == 3 && got[0].start == 2000 && got[0].end == 3200 && got[1].start == 0 && got[1].end == 3200 && got[2].start == 0 && got[2].end == 3200, "held for three loops: one event cut at each end");
}

// The whole path of a gesture across the song end, as the Controller runs it: the recorder looks at the position first (auto_recordSync), then
// the release is put at the same position, and each finished event is snapped (autoSnapSpan) and added to the lane.
static void testGestureAcrossLoop() {
    struct Lane {
        AutoLaneData l;
    } lane = {};
    auto emit = [&](uint8_t, uint8_t, uint8_t, uint16_t st, uint16_t en) {
        uint16_t a, b;
        if (autoSnapSpan(st, en, 3200, 2, 100, a, b)) autoAdd(lane.l, a, b, 3200);
    };
    AutoRecorder r;
    autoRecReset(r);
    autoRecTick(r, 2990, 3200, 0, true, emit);
    autoRecPress(r, 3, AUTO_DROP, 3150, 0);  // MUTE + pad a little before the end of the song
    autoRecTick(r, 3190, 3200, 0, true, emit);
    // The song loops; the performer lets go at 50. The recorder looks first, then the release:
    const uint16_t at = 50;
    autoRecTick(r, at, 3200, 0, true, emit);
    autoRecRelease(r, 3, AUTO_DROP, at, emit);
    CHECK(lane.l.count == 2 && lane.l.ev[0].start == 0 && lane.l.ev[0].end == 200 && lane.l.ev[1].start == 3000 && lane.l.ev[1].end == 3200,
          "a drop held across the song end is its last point and the first one: %u events, [%u,%u) [%u,%u)", lane.l.count, lane.l.ev[0].start, lane.l.ev[0].end, lane.l.ev[1].start, lane.l.ev[1].end);
    // Without the look (the old order) the release came first and the take was lost.
    AutoRecorder r2;
    autoRecReset(r2);
    int emitted = 0;
    auto count = [&](uint8_t, uint8_t, uint8_t, uint16_t, uint16_t) { emitted++; };
    autoRecTick(r2, 2990, 3200, 0, true, count);
    autoRecPress(r2, 3, AUTO_DROP, 3150, 0);
    autoRecTick(r2, 3190, 3200, 0, true, count);
    autoRecRelease(r2, 3, AUTO_DROP, 50, count);
    CHECK(emitted == 0, "(a release put before the recorder saw the loop is lost: that is why the Controller looks first)");
}

// The span a recorded gesture becomes (autoSnapSpan): snapped to the grid, never wrapped to the start, always inside the song.
static void testSnapSpan() {
    uint16_t a = 0, b = 0;
    CHECK(autoSnapSpan(3150, 3200, 3200, 2, 100, a, b) && a == 3000 && b == 3200, "a gesture pressed just before the song end is the last point of the grid ([%u,%u)), not the whole song", a, b);
    CHECK(autoSnapSpan(3000, 3200, 3200, 2, 100, a, b) && a == 3000 && b == 3200, "a take on the grid up to the end stays as it is");
    CHECK(autoSnapSpan(0, 50, 3200, 2, 100, a, b) && a == 0 && b == 200, "the part after the loop (0 to 50) lasts one point: [%u,%u)", a, b);
    CHECK(autoSnapSpan(100, 110, 3200, 2, 100, a, b) && a == 200 && b == 400, "a short take in the middle lasts one point (200 to 400)");
    CHECK(autoSnapSpan(1000, 1400, 3200, 2, 100, a, b) && a == 1000 && b == 1400, "a take on the grid keeps its ends");
    CHECK(autoSnapSpan(1030, 1390, 3200, 2, 100, a, b) && a == 1000 && b == 1400, "ends snap to the nearest points");
    CHECK(autoSnapSpan(3190, 3199, 3200, 2, 100, a, b) && a == 3000 && b == 3200, "a take wholly after the last point is that point to the end");
    CHECK(autoSnapSpan(5, 9, 100, 2, 100, a, b) && a == 0 && b == 100, "a song shorter than the grid step: the whole song");
    CHECK(autoSnapSpan(0, 1, 1, 13, 100, a, b) && a == 0 && b == 1, "the shortest song");
    CHECK(!autoSnapSpan(0, 10, 0, 2, 100, a, b), "a song of no length has no span");
    // Every grid, strength and song length: start < end <= song, no longer than the take plus one grid step.
    const uint16_t songs[] = {3200, 1600, 800, 400, 100, 7, 1};
    for (uint16_t song : songs) {
        for (uint8_t grid = 0; grid < kQuantizeGridCount; grid++) {
            const QuantizeGridInfo& g = quantizeGrid(grid);
            const uint32_t step = (grid == kQuantizeGridOff) ? 50u : (g.periodThirds + 2u) / 3u;  // (OFF is snapped to 1 interval but a take lasts at least a 1:64)
            for (uint8_t strength : {100, 50, 0}) {
                for (int n = 0; n < 400; n++) {
                    const uint16_t s0 = static_cast<uint16_t>(rnd(song + 40)), len = static_cast<uint16_t>(rnd(rnd(2) ? 60 : 3000));
                    const uint16_t e0 = static_cast<uint16_t>(s0 + len > 65000 ? 65000 : s0 + len);
                    if (!autoSnapSpan(s0, e0, song, grid, strength, a, b)) {
                        CHECK(false, "a span exists (song %u grid %u in %u..%u)", song, grid, s0, e0);
                        continue;
                    }
                    const bool okRange = (a < b) && (b <= song) && (a < song);
                    const bool okLen = (s0 >= song) || (static_cast<uint32_t>(b - a) <= static_cast<uint32_t>(len) + step + 2u) || (b == song && a + step >= song);
                    CHECK(okRange, "inside the song: song %u grid %u strength %u %u..%u gave %u..%u", song, grid, strength, s0, e0, a, b);
                    CHECK(okLen, "no longer than the take plus a step: song %u grid %u strength %u %u..%u gave %u..%u", song, grid, strength, s0, e0, a, b);
                }
            }
        }
    }
}

int main() {
    testLane();
    testBlock();
    testRecorder();
    testSnapSpan();
    testGestureAcrossLoop();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
