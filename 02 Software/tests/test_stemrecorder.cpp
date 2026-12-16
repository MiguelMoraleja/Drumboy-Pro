// Host-side tests for the stems recorder (Core/Library/Global/StemRecorder.h).
//
// 1. The WAV header: what stemWavHeader / stemWavDataHeader write, read back; a full file written here opens as a float
//    WAV with the samples where they belong (the data at 32 KB).
// 2. Names: file names, cleaned layer names, take folders and their numbers.
// 3. The plan: chunk and ring sizes for the free memory; the frames the card's free space holds.
// 4. The writer: an audio side appending blocks and a card that takes chunks with random pauses; every file ends up
//    holding exactly the blocks recorded, in order; a card too slow ends the take where the data is whole.
// 5. The take: it starts on a bar while the song plays, a stop waits for the next bar, a stopped song records the
//    tail until it is quiet (or 10 s), LENGTH ends it.
// 6. The marker: written and read back; a damaged one is refused.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

#include "StemScreens.h"
#include "fakelcd.h"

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

const uint16_t kBlock = 32;
const uint32_t kBlockBytes = kBlock * kStemFrameBytes;

static void testHeader() {
    uint8_t head[512], tail[8];
    for (uint32_t frames : {0u, 32u, 44100u * 60u * 20u, kStemMaxFrames}) {
        stemWavHeader(head, frames);
        stemWavDataHeader(tail, frames);
        uint32_t back = 1;
        CHECK(stemWavParse(head, tail, back) && (back == frames), "frames %u read back %u", frames, back);
    }
    stemWavHeader(head, 1000);
    stemWavDataHeader(tail, 1001);
    uint32_t back = 0;
    CHECK(!stemWavParse(head, tail, back), "a data size that does not match the fact chunk is refused");
    CHECK(kStemMaxFrames * 8ull + kStemDataOffset <= 0xFFFFFFFFull, "the longest stream fits a FAT32 file");

    // a whole file as a reader walks it: RIFF chunks from offset 12, the data where the samples were put
    const uint32_t frames = 96;
    std::vector<uint8_t> file(stemFileBytes(frames), 0xEE);
    stemWavHeader(file.data(), frames);
    memset(file.data() + 512, 0, kStemDataOffset - 512 - 8);
    stemWavDataHeader(file.data() + kStemDataOffset - 8, frames);
    for (uint32_t i = 0; i < frames * 2; i++) {
        const float v = 0.001f * static_cast<float>(i);
        memcpy(file.data() + kStemDataOffset + 4 * i, &v, 4);
    }
    uint32_t at = 12, dataAt = 0, dataSize = 0, fmtTag = 0, fmtCh = 0, factFrames = 0;
    CHECK(stemGet32(file.data() + 4) + 8 == file.size(), "RIFF size is the file less 8");
    while (at + 8 <= file.size()) {
        const uint32_t size = stemGet32(file.data() + at + 4);
        if (!memcmp(file.data() + at, "fmt ", 4)) fmtTag = stemGet16(file.data() + at + 8), fmtCh = stemGet16(file.data() + at + 10);
        if (!memcmp(file.data() + at, "fact", 4)) factFrames = stemGet32(file.data() + at + 8);
        if (!memcmp(file.data() + at, "data", 4)) {
            dataAt = at + 8;
            dataSize = size;
            break;
        }
        at += 8 + size + (size & 1);
    }
    CHECK((fmtTag == 3) && (fmtCh == 2) && (factFrames == frames), "float, stereo, %u frames", factFrames);
    CHECK((dataAt == kStemDataOffset) && (dataSize == frames * 8), "the samples start at 32 KB (%u), %u bytes", dataAt, dataSize);
    float v = 0;
    memcpy(&v, file.data() + dataAt + 4 * 77, 4);
    CHECK(std::fabs(v - 0.077f) < 1e-6f, "sample 77 is %f", v);
}

static void testNames() {
    char out[32], clean[16];
    stemCleanName("Kick 909 (hard)", clean, 12);
    CHECK(!strcmp(clean, "KICK_909_HAR"), "cleaned %s", clean);
    stemCleanName("  --snare--  ", clean, 12);
    CHECK(!strcmp(clean, "SNARE"), "cleaned %s", clean);
    stemFileName(2, "Snare.wav", false, out);
    CHECK(!strcmp(out, "L03_SNARE_WAV.WAV"), "%s", out);
    stemFileName(9, "", false, out);
    CHECK(!strcmp(out, "L10.WAV"), "%s", out);
    stemFileName(STEM_FX1, "", true, out);
    CHECK(!strcmp(out, "ECHO.WAV"), "%s", out);
    stemFileName(STEM_FX1, "", false, out);
    CHECK(!strcmp(out, "FX1.WAV"), "%s", out);
    stemFileName(STEM_REV, "", false, out);
    CHECK(!strcmp(out, "REVERB.WAV"), "%s", out);
    stemFileName(STEM_MIX, "", false, out);
    CHECK(!strcmp(out, "MIX.WAV"), "%s", out);
    for (uint8_t s = 0; s < kStemStreams; s++) {
        stemFileName(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", false, out);
        CHECK(strlen(out) <= 20, "stream %u name %s within 20 characters", s, out);
    }
    stemTakeDir(3, 120, out);
    CHECK(!strcmp(out, "T003_120BPM"), "%s", out);
    stemTakeDir(42, 95, out);
    CHECK(!strcmp(out, "T042_95BPM"), "%s", out);
    CHECK(stemTakeNumber("T042_95BPM") == 42, "number");
    CHECK(stemTakeNumber("T04_95BPM") == 0 && stemTakeNumber("X001_1BPM") == 0 && stemTakeNumber(nullptr) == 0, "not a take");
    const size_t path = strlen("Stems/T999_999BPM/") + 20;
    CHECK(path <= 40, "a path fits the firmware's buffers (%zu)", path);
}

static void testPlan() {
    StemPlan p;
    CHECK(stemPlanMake(10u * 1024 * 1024, 17, p) && (p.chunkBytes == 131072u) && (p.ringBytes == 4u * 131072u), "17 streams in 10 MB: %u x %u", p.ringBytes, p.chunkBytes);
    CHECK(stemPlanMake(14u * 1024 * 1024, 12, p) && (p.chunkBytes == 262144u) && (p.ringBytes == kStemRingMax), "12 streams in 14 MB: %u x %u", p.ringBytes, p.chunkBytes);
    CHECK(stemPlanMake(3u * 1024 * 1024, 17, p) && (p.chunkBytes == 32768u), "17 streams in 3 MB: chunk %u", p.chunkBytes);
    CHECK(!stemPlanMake(1u * 1024 * 1024, 17, p), "17 streams in 1 MB do not fit");
    CHECK(stemPlanMake(1u * 1024 * 1024, 1, p) && (p.ringBytes == kStemRingMax), "the mix alone");
    for (uint32_t free = 0; free < 16u * 1024 * 1024; free += 333333u) {
        for (uint8_t n = 1; n <= kStemStreams; n++) {
            if (!stemPlanMake(free, n, p)) continue;
            CHECK((static_cast<uint64_t>(p.ringBytes) * n <= free) && (p.ringBytes % p.chunkBytes == 0) && (p.ringBytes >= kStemRingMinChunks * p.chunkBytes) && (p.chunkBytes % kBlockBytes == 0),
                  "plan %u x %u for %u streams in %u", p.ringBytes, p.chunkBytes, n, free);
        }
    }
    // a 4 GB card nearly empty, 17 streams, 32 KB clusters: 11 minutes each
    const uint32_t f = stemFramesForSpace(4000000000ull, 17, 32768);
    CHECK((f % 32 == 0) && (stemFileBytes(f) <= 4000000000ull / 17) && (f > 44100u * 60u * 11u), "frames for the space: %u (%.1f min)", f, f / 44100.0 / 60.0);
    CHECK(stemFramesForSpace(10000, 1, 32768) == 0, "no room");
}

static StemSources noSources() {
    StemSources s;
    s.layerLoaded = 0;
    s.lineIn = s.click = s.fx1 = s.fx2 = s.rev = s.hiss = false;
    return s;
}

static void testStreams() {
    StemSources s = noSources();
    s.layerLoaded = 0x0205;
    s.rev = true;
    const uint32_t m = stemStreamsFor(STEM_WHAT_PLAYED, s);
    CHECK(m == (0x0205u | (1u << STEM_REV) | (1u << STEM_MIX)), "PLAYED %05x", m);
    CHECK(stemCount(m) == 5, "five");
    CHECK(stemStreamsFor(STEM_WHAT_MIX, s) == (1u << STEM_MIX), "MIX ONLY");
    CHECK(stemCount(stemStreamsFor(STEM_WHAT_ALL, s)) == kStemStreams, "ALL");
}

// The audio side appends a block to every stream's ring; the card takes one chunk at a time with pauses (a busy card),
// each chunk written to that stream's file at kStemDataOffset + dataOffset. At the end every file holds the take.
static void runWriter(uint32_t seed_, uint8_t streams_, uint32_t free_, double cardBytesPerBlock_, uint32_t blocks_, bool expectSlow_) {
    std::mt19937 rng(seed_);
    StemPlan p;
    if (!stemPlanMake(free_, streams_, p)) {
        CHECK(false, "plan");
        return;
    }
    std::vector<std::vector<uint8_t>> ring(streams_, std::vector<uint8_t>(p.ringBytes));
    std::vector<std::vector<uint8_t>> file(streams_, std::vector<uint8_t>(stemFileBytes(blocks_ * kBlock) + kStemSector, 0));
    StemTake t;
    t.state = STEM_ARMED;
    t.maxFrames = blocks_ * kBlock;
    uint32_t produced = 0, jobs = 0;
    bool busy = false;
    StemJob job{};
    double credit = 0.0;
    uint32_t pauseBlocks = 0;
    auto sample = [](uint8_t s_, uint32_t frame_, uint8_t ch_) -> float { return static_cast<float>(s_) + 0.5f * ch_ + static_cast<float>(frame_) * 1e-6f; };
    uint32_t b = 0;
    for (; b < blocks_ + 100000u; b++) {
        // audio
        if ((t.state == STEM_ARMED) || (t.state == STEM_REC)) {
            const bool record = stemTakeBlock(t, (b % 16) == 0, true, stemRoomFor(p, jobs, produced, kBlockBytes), 0.5f, kBlock);
            if (record) {
                const uint32_t frame0 = produced / kStemFrameBytes;
                for (uint8_t s = 0; s < streams_; s++) {
                    float* dst = reinterpret_cast<float*>(ring[s].data() + produced % p.ringBytes);
                    for (uint16_t i = 0; i < kBlock; i++) dst[2 * i] = sample(s, frame0 + i, 0), dst[2 * i + 1] = sample(s, frame0 + i, 1);
                }
                produced += kBlockBytes;
            }
        }
        const bool final = (t.state == STEM_FLUSH);
        // the card: bytes it can take per block, now and then a pause of up to 250 ms
        if (pauseBlocks > 0) {
            pauseBlocks--;
        } else {
            if ((rng() % 4000) == 0) pauseBlocks = rng() % 345;  // about every 3 s
            credit += cardBytesPerBlock_;
        }
        if (busy && (credit >= job.bytes)) {
            credit -= job.bytes;
            const uint32_t at = kStemDataOffset + job.dataOffset;
            memcpy(file[job.stream].data() + at, ring[job.stream].data() + job.ringOffset, job.bytes);
            busy = false;
            jobs++;
        }
        if (!busy && stemNextJob(p, jobs, produced, final, job)) {
            CHECK((job.ringOffset + job.bytes <= p.ringBytes) && (job.bytes % kStemSector == 0), "a chunk stays inside its ring");
            busy = true;
        }
        if (final && !busy && stemFlushed(p, jobs, produced)) break;
        CHECK(stemOnCard(p, jobs, produced) <= produced, "never more on the card than made");
    }
    CHECK(stemFlushed(p, jobs, produced), "seed %u: all on the card", seed_);
    const uint32_t frames = produced / kStemFrameBytes;
    CHECK(frames == t.frames, "frames %u, take %u", frames, t.frames);
    CHECK(expectSlow_ == (t.result == STEM_END_SLOW), "seed %u: result %u (slow expected %d), %u of %u blocks", seed_, t.result, expectSlow_, frames / kBlock, blocks_);
    if (!expectSlow_) CHECK(t.result == STEM_END_FULL, "a take to its LENGTH ends FULL");
    bool ok = true;
    for (uint8_t s = 0; s < streams_ && ok; s++) {
        for (uint32_t f = 0; f < frames && ok; f++) {
            float l, r;
            memcpy(&l, file[s].data() + kStemDataOffset + 8 * f, 4);
            memcpy(&r, file[s].data() + kStemDataOffset + 8 * f + 4, 4);
            ok = (l == sample(s, f, 0)) && (r == sample(s, f, 1));
            if (!ok) std::printf("   stream %u frame %u: %f %f\n", s, f, l, r);
        }
    }
    CHECK(ok, "seed %u: every file holds its stream, in order", seed_);
}

static void testWriter() {
    // 12 streams, a card of 6 MB/s (4.2 needed), pauses: never too slow
    for (uint32_t seed = 1; seed <= 6; seed++) runWriter(seed, 12, 10u * 1024 * 1024, 6.0e6 * kBlock / 44100.0, 4000, false);
    // 17 streams in little memory, a card of 7 MB/s
    runWriter(7, 17, 3u * 1024 * 1024, 7.0e6 * kBlock / 44100.0, 3000, false);
    // 17 streams on a card of 4 MB/s: too slow, the take ends whole
    runWriter(8, 17, 10u * 1024 * 1024, 4.0e6 * kBlock / 44100.0, 40000, true);
    // the mix alone on a slow card
    runWriter(9, 1, 1u * 1024 * 1024, 0.5e6 * kBlock / 44100.0, 3000, false);
}

static void testTake() {
    StemTake t;
    t.state = STEM_ARMED;
    t.maxFrames = 1000u * kBlock;
    CHECK(!stemTakeBlock(t, false, true, true, 0.5f, kBlock) && (t.state == STEM_ARMED), "waits for a bar");
    CHECK(!stemTakeBlock(t, true, false, true, 0.5f, kBlock) && (t.state == STEM_ARMED), "and for the song");
    CHECK(stemTakeBlock(t, true, true, true, 0.5f, kBlock) && (t.state == STEM_REC) && (t.frames == kBlock), "starts on the bar");
    for (int i = 0; i < 10; i++) stemTakeBlock(t, false, true, true, 0.5f, kBlock);
    t.stopAsked = true;
    CHECK(stemTakeBlock(t, false, true, true, 0.5f, kBlock), "a stop waits for the bar");
    CHECK(!stemTakeBlock(t, true, true, true, 0.5f, kBlock) && (t.state == STEM_FLUSH) && (t.result == STEM_END_STOP), "ends on it, without the new bar's block");
    CHECK(t.frames == 12u * kBlock, "12 blocks: %u", t.frames / kBlock);

    // the song stops: the tail until 0.5 s of quiet
    t = StemTake();
    t.state = STEM_ARMED;
    t.maxFrames = 100000u * kBlock;
    stemTakeBlock(t, true, true, true, 0.5f, kBlock);
    CHECK(stemTakeBlock(t, false, false, true, 0.5f, kBlock) && (t.state == STEM_TAIL), "the song stopped: the tail");
    int blocks = 0;
    for (; blocks < 2000 && stemTakeBlock(t, false, false, true, (blocks < 100) ? 0.2f : 0.00005f, kBlock); blocks++) {
    }
    CHECK((t.state == STEM_FLUSH) && (blocks >= 100 + (int)kStemTailQuietBlocks - 2) && (blocks <= 100 + (int)kStemTailQuietBlocks + 2), "quiet for 0.5 s ends it (%d)", blocks);
    // a tail that never goes quiet ends after 10 s
    t = StemTake();
    t.state = STEM_ARMED;
    t.maxFrames = 100000u * kBlock;
    stemTakeBlock(t, true, true, true, 0.5f, kBlock);
    blocks = 0;
    while (stemTakeBlock(t, false, false, true, 0.3f, kBlock) && (blocks < 20000)) blocks++;
    CHECK((t.state == STEM_FLUSH) && (blocks >= (int)kStemTailMaxBlocks) && (blocks <= (int)kStemTailMaxBlocks + 2), "the tail ends after 10 s (%d)", blocks);
    // the song plays again during the tail: the take ends
    t = StemTake();
    t.state = STEM_ARMED;
    t.maxFrames = 100000u * kBlock;
    stemTakeBlock(t, true, true, true, 0.5f, kBlock);
    stemTakeBlock(t, false, false, true, 0.5f, kBlock);
    CHECK(!stemTakeBlock(t, true, true, true, 0.5f, kBlock) && (t.state == STEM_FLUSH), "played again: ended");
    // cancelled while armed
    t = StemTake();
    t.state = STEM_ARMED;
    t.stopAsked = true;
    CHECK(!stemTakeBlock(t, true, true, true, 0.5f, kBlock) && (t.state == STEM_FLUSH) && (t.result == STEM_END_CANCEL) && (t.frames == 0), "cancelled");
}

static void testMarker() {
    StemMarker m;
    memset(&m, 0, sizeof(m));
    strcpy(m.dir, "T012_128BPM");
    m.frames = 123456789u;
    m.count = kStemStreams;
    for (uint8_t s = 0; s < kStemStreams; s++) stemFileName(s, "LONGSAMPLENAME", (s % 2) != 0, m.name[s]);
    char buf[kStemMarkerBytes];
    CHECK(stemMarkerWrite(m, buf), "17 names fit one sector");
    StemMarker back;
    CHECK(stemMarkerRead(buf, kStemMarkerBytes, back), "read back");
    CHECK(!strcmp(back.dir, m.dir) && (back.frames == m.frames) && (back.count == m.count), "same take");
    bool same = true;
    for (uint8_t s = 0; s < kStemStreams; s++) same = same && !strcmp(back.name[s], m.name[s]);
    CHECK(same, "same files");
    for (uint16_t i = 0; i < 200; i += 7) {
        char bad[kStemMarkerBytes];
        memcpy(bad, buf, sizeof(bad));
        bad[i] = static_cast<char>(bad[i] ^ 0x04);
        CHECK(!stemMarkerRead(bad, kStemMarkerBytes, back), "a damaged marker (byte %u) is refused", i);
    }
    char zero[kStemMarkerBytes] = {};
    CHECK(!stemMarkerRead(zero, kStemMarkerBytes, back), "an empty sector is no marker");
}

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

static bool hasText(const FakeLcd& lcd, const char* text) {
    for (size_t i = 0; i < lcd.texts.size(); i++)
        if (lcd.texts[i].text.find(text) != std::string::npos) return true;
    return false;
}

static void testScreens() {
    struct Case {
        const char* name;
        StemView v;
    };
    std::vector<Case> cases;
    StemView v;
    StemSources src = noSources();
    src.layerLoaded = 0x03FF;
    src.fx1 = src.rev = src.lineIn = true;
    v.mask = stemStreamsFor(STEM_WHAT_PLAYED, src);
    v.maxMinutes = 60;
    cases.push_back({"stems_ready", v});
    v.cardRate100 = 412;
    cases.push_back({"stems_ready_card", v});
    v.note = "NO CARD";
    cases.push_back({"stems_nocard", v});
    v.note = nullptr;
    v.what = STEM_WHAT_ALL;
    v.mask = stemStreamsFor(STEM_WHAT_ALL, src);
    v.dub = true;
    v.state = STEM_PREPARE;
    strcpy(v.dir, "T123_128BPM");
    cases.push_back({"stems_prepare", v});
    v.state = STEM_ARMED;
    cases.push_back({"stems_armed", v});
    v.state = STEM_REC;
    v.frames = 44100u * 3725u;
    v.fill = 34;
    cases.push_back({"stems_rec", v});
    v.fill = 93;
    v.state = STEM_TAIL;
    cases.push_back({"stems_tail", v});
    v.state = STEM_FINISH;
    cases.push_back({"stems_saving", v});
    for (uint8_t r = STEM_END_STOP; r <= STEM_END_CANCEL; r++) {
        StemView d = v;
        d.state = STEM_DONE;
        d.result = r;
        d.hasLast = true;
        d.lastFiles = 17;
        d.lastFrames = 44100u * 75u;
        cases.push_back({"stems_done", d});
    }
    for (const Case& c : cases) {
        FakeLcd lcd;
        stemDraw(lcd, c.v);
        checkScreen(lcd, c.name);
        CHECK(hasText(lcd, "STEMS"), "%s: the title", c.name);
        if (c.v.state == STEM_REC) {
            CHECK(hasText(lcd, "1:02:05") && hasText(lcd, " 34%") && hasText(lcd, "T123_128BPM"), "%s: the take's time, buffer and folder", c.name);
            CHECK(hasText(lcd, "ECHO") && hasText(lcd, "17 FILES") && hasText(lcd, "NEEDS 6.0 MB/S"), "%s: DUB names FX1 ECHO, ALL is 17 files at 6 MB/s", c.name);
        }
        if (c.v.hasLast) CHECK(hasText(lcd, stemResultText(c.v.result)), "%s: how the last take ended", c.name);
        std::string file = std::string(c.name) + ((c.v.state == STEM_DONE) ? std::to_string(c.v.result) : std::string());
        lcd.dump(file.c_str());
    }
    // the updates drawn over themselves leave the same picture as a fresh draw
    StemView a = v, b = v;
    a.state = b.state = STEM_REC;
    a.fill = 99, a.frames = 44100u * 5000u;
    b.fill = 7, b.frames = 44100u * 12u;
    FakeLcd over, fresh;
    stemDraw(over, a);
    stemDrawTake(over, b);
    stemDraw(fresh, b);
    int differ = 0;
    for (int y = kGsAreaY; y < kGsAreaY + kGsAreaH; y++)
        for (int x = kGsAreaX; x < kGsAreaX + kGsAreaW; x++) differ += (over.pixels[y * FakeLcd::W + x] != fresh.pixels[y * FakeLcd::W + x]) ? 1 : 0;
    CHECK(differ == 0, "the take's line drawn over itself: %d pixels differ from a fresh draw", differ);
    // the field
    char buf[12];
    StemView f;
    CHECK(!strcmp(stemFieldText(f, buf), "    PLAYED"), "field idle");
    f.state = STEM_REC;
    f.frames = 44100u * 83u;
    CHECK(!strcmp(stemFieldText(f, buf), "     01:23"), "field recording '%s'", stemFieldText(f, buf));
    for (uint8_t st = STEM_OFF; st <= STEM_DONE; st++) {
        f.state = st;
        CHECK(strlen(stemFieldText(f, buf)) == 10, "field text of state %u is 10 characters", st);
    }
}

int main() {
    testScreens();
    testHeader();
    testNames();
    testPlan();
    testStreams();
    testWriter();
    testTake();
    testMarker();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
