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
    CHECK(stemStreamsFor(STEM_WHAT_CUSTOM, s, (1u << 2) | (1u << STEM_REV) | 0xFFF00000u) == ((1u << 2) | (1u << STEM_REV)), "CUSTOM: the chosen streams, nothing past MIX");
    CHECK(stemStreamsFor(STEM_WHAT_CUSTOM, s) == 0, "CUSTOM with nothing chosen records nothing");
    CHECK(stemCount(stemStreamsFor(STEM_WHAT_ALL, s)) == kStemStreams, "ALL");
}

// The audio side appends a block to every stream's ring (interleaved, stemRingAt); the card takes one write at a time
// with pauses (a busy card) and a cost per write (overheadBytes_: what it could have written meanwhile); a write takes
// one chunk, or several in a row (merge_: the striped files), each chunk to its stream's file at kStemDataOffset +
// its offset. At the end every file holds the take.
static void runWriter(uint32_t seed_, uint8_t streams_, uint32_t free_, double cardBytesPerBlock_, uint32_t blocks_, bool expectSlow_,
                      bool merge_ = false, uint32_t overheadBytes_ = 0) {
    std::mt19937 rng(seed_);
    StemPlan p;
    if (!stemPlanMake(free_, streams_, p)) {
        CHECK(false, "plan");
        return;
    }
    if (merge_) p.jobChunks = stemJobChunksFor(p);
    std::vector<uint8_t> ring(static_cast<size_t>(streams_) * p.ringBytes);
    uint32_t writes = 0, merged = 0;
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
                    float* dst = reinterpret_cast<float*>(ring.data() + stemRingAt(p, s, produced));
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
        if (busy && (credit >= job.bytes + overheadBytes_)) {
            credit -= job.bytes + overheadBytes_;
            for (uint32_t c = 0; c < job.chunks; c++) {  // chunk jobs + c: its stream, its place in that stream
                const uint32_t j = jobs + c, bytes = (job.chunks > 1) ? p.chunkBytes : job.bytes;
                const uint32_t at = kStemDataOffset + (j / streams_) * p.chunkBytes;
                CHECK((c > 0) || ((j % streams_ == job.stream) && ((j / streams_) * p.chunkBytes == job.dataOffset)), "the write starts at its chunk");
                memcpy(file[j % streams_].data() + at, ring.data() + job.ringOffset + c * p.chunkBytes, bytes);
            }
            busy = false;
            jobs += job.chunks;
            writes++;
            if (job.chunks > 1) merged++;
        }
        if (!busy && stemNextJob(p, jobs, produced, final, job)) {
            CHECK((job.ringOffset + job.bytes <= ring.size()) && (job.bytes % kStemSector == 0), "a write stays inside the rings");
            CHECK((job.chunks >= 1) && (job.chunks <= p.jobChunks) && ((job.chunks == 1) || (job.bytes == job.chunks * p.chunkBytes)), "%u chunks of at most %u",
                  job.chunks, p.jobChunks);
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
    if (merge_ && (p.jobChunks > 1)) CHECK(merged > 0, "seed %u: %u of %u writes took several chunks (up to %u)", seed_, merged, writes, p.jobChunks);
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
    // the striped files: the same takes with writes of several chunks
    for (uint32_t seed = 11; seed <= 13; seed++) runWriter(seed, 12, 10u * 1024 * 1024, 6.0e6 * kBlock / 44100.0, 4000, false, true);
    runWriter(14, 17, 3u * 1024 * 1024, 7.0e6 * kBlock / 44100.0, 3000, false, true);
    runWriter(15, 1, 1u * 1024 * 1024, 0.5e6 * kBlock / 44100.0, 3000, false, true);
    // a card of 7 MB/s that loses 4 ms on each write (17 streams need 6.0 MB/s): one 128 KB chunk per write falls behind,
    // writes of several chunks keep up
    const uint32_t lost = 28000;
    runWriter(16, 17, 10u * 1024 * 1024, 7.0e6 * kBlock / 44100.0, 40000, true, false, lost);
    runWriter(17, 17, 10u * 1024 * 1024, 7.0e6 * kBlock / 44100.0, 40000, false, true, lost);
}

static void testStripePlan() {
    // FAT32 as formatted (32 KB clusters), 128 KB chunks, 14 streams, an hour: the run holds the hour rounded up to a chunk
    const uint32_t hour = 60u * 60u * kStemRate;
    StemStripe s = stemStripePlan(32768, 131072, 14, 0xFFFFFFFFu / 8u, hour);
    CHECK(stemStripeFits(32768, 131072) && (s.files == 14) && (s.head == 1) && (s.stripe == 4), "the layout %u %u %u", s.files, s.head, s.stripe);
    CHECK((stemStripeFrames(s, 131072) >= hour) && (stemStripeFrames(s, 131072) < hour + 131072 / 8), "an hour: %u stripes, %u frames", s.stripes,
          stemStripeFrames(s, 131072));
    // the card's free space allows less: whole chunks of it, never more
    const uint32_t space = 1000000u;
    s = stemStripePlan(32768, 131072, 14, space, hour);
    CHECK((stemStripeFrames(s, 131072) <= space) && (stemStripeFrames(s, 131072) > space - 131072 / 8), "the free space: %u frames", stemStripeFrames(s, 131072));
    // small clusters, and none that fit (larger than the head, or larger than a chunk)
    s = stemStripePlan(4096, 65536, 3, 0xFFFFFFFFu / 8u, hour);
    CHECK((s.head == 8) && (s.stripe == 16), "4 KB clusters: head %u, stripe %u", s.head, s.stripe);
    CHECK(!stemStripeFits(65536, 262144) && !stemStripeFits(32768, 16384) && !stemStripeFits(0, 32768) && !stemStripeFits(256, 32768), "the layouts that do not fit");
    // what a file keeps: its head and its data in whole clusters
    s = stemStripePlan(32768, 131072, 2, 0xFFFFFFFFu / 8u, hour);
    CHECK((stemStripeKeep(s, 0) == 0) && (stemStripeKeep(s, 1) == 2) && (stemStripeKeep(s, 4096) == 2) && (stemStripeKeep(s, 4097) == 3), "kept clusters");
    // the write sizes: a quarter of the rings, at most 512 KB
    StemPlan p;
    p.streams = 17, p.chunkBytes = 131072, p.ringBytes = 4 * 131072;
    CHECK(stemJobChunksFor(p) == 4, "17 rings of 512 KB: writes of up to 512 KB (%u chunks)", stemJobChunksFor(p));
    p.streams = 2;
    CHECK(stemJobChunksFor(p) == 2, "2 rings of 512 KB: a quarter, 256 KB (%u)", stemJobChunksFor(p));
    p.streams = 1;
    CHECK(stemJobChunksFor(p) == 1, "1 ring: one chunk");
    p.chunkBytes = 32768, p.ringBytes = 8 * 32768, p.streams = 14;
    CHECK(stemJobChunksFor(p) == 16, "14 rings of 256 KB in 32 KB chunks: 16 a write (%u)", stemJobChunksFor(p));
    // the interleaved rings: chunk j at (j % (slots x streams)) x chunk
    p.streams = 3, p.chunkBytes = 32768, p.ringBytes = 5 * 32768;
    bool ok = true;
    for (uint32_t j = 0; j < 100; j++) {
        const uint32_t stream = j % 3, round = j / 3;
        ok = ok && (stemRingAt(p, static_cast<uint8_t>(stream), round * 32768u + 1000u) == (j % 15) * 32768u + 1000u);
    }
    CHECK(ok, "the interleaved rings");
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

// The safety stop (backlog 84): only blocks over 95 % of the budget in a row count, and 64 of them end the take.
static void testCpuStop() {
    const uint32_t budget = 550000000ull * 32u / 44100u;  // loadBlockBudget at 550 MHz
    const uint32_t limit = stemCpuLimitOf(budget);
    CHECK((limit > budget * 94u / 100u) && (limit < budget * 96u / 100u), "the limit is 95 %% of the block (%u of %u)", limit, budget);
    uint16_t over = 0;
    bool full = false;
    for (int round = 0; round < 3; round++) {
        for (uint16_t b = 0; b + 1 < kStemCpuBlocks; b++) full = full || stemCpuFull(over, limit + 1u, limit);
        full = full || stemCpuFull(over, limit, limit);  // one block at the limit: the count starts again
    }
    CHECK(!full && (over == 0), "short peaks do not stop a take");
    for (uint16_t b = 0; b + 1 < kStemCpuBlocks; b++) full = full || stemCpuFull(over, budget, limit);
    CHECK(!full, "63 full blocks in a row do not");
    CHECK(stemCpuFull(over, budget * 2u, limit), "the 64th does");
    for (int b = 0; b < 100000; b++) stemCpuFull(over, budget, limit);
    CHECK(stemCpuFull(over, budget, limit) && (over == kStemCpuBlocks), "and it stays full without counting past it");
    CHECK(!stemCpuFull(over, budget / 2u, limit), "a block with room ends it");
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
    CHECK(!strcmp(back.dir, m.dir) && (back.frames == m.frames) && (back.count == m.count) && (back.sclust == 0), "same take");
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
    // the striped files' run: 17 long names and the STRIPE line still fit one sector
    m.sclust = 4123456789u, m.head = 1, m.stripe = 4, m.stripes = 4846;
    m.frames = 4294967295u;
    CHECK(stemMarkerWrite(m, buf), "17 names and the run fit one sector");
    CHECK(stemMarkerRead(buf, kStemMarkerBytes, back) && (back.sclust == m.sclust) && (back.head == 1) && (back.stripe == 4) && (back.stripes == 4846) &&
              (back.frames == m.frames),
          "the run read back");
    const StemStripe st = stemStripeOf(back);
    CHECK((st.files == kStemStreams) && (st.head == 1) && (st.stripe == 4) && (st.stripes == 4846), "its layout");
    // a run that cannot be (no head, a head that does not divide the file's head, cluster 0) is no marker
    const char* const bad[] = {"0 1 4 10", "100 0 4 10", "100 3 4 10", "100 1 0 10", "100 1 4", "100 1 4 10 7", "100 1 4 1x"};
    for (const char* b : bad) {
        char text[kStemMarkerBytes], body[200];
        snprintf(body, sizeof body, "DRUMBOY STEMS 1\nDIR T001_120BPM\nFRAMES 44100\nSTRIPE %s\nFILE MIX.WAV\nSUM ", b);
        const uint16_t n = static_cast<uint16_t>(strlen(body));
        uint16_t at = stemAppendU32(body, n, sizeof body, stemMarkerSum(body, static_cast<uint16_t>(n - 4)), true);
        at = stemAppend(body, at, sizeof body, "\n");
        memset(text, '\n', sizeof text);
        memcpy(text, body, at);
        CHECK(!stemMarkerRead(text, kStemMarkerBytes, back), "STRIPE %s is refused", b);
    }
    {  // and a good one written by hand reads
        char text[kStemMarkerBytes], body[200];
        snprintf(body, sizeof body, "DRUMBOY STEMS 1\nDIR T001_120BPM\nFRAMES 44100\nSTRIPE 100 8 16 10\nFILE MIX.WAV\nSUM ");
        const uint16_t n = static_cast<uint16_t>(strlen(body));
        uint16_t at = stemAppendU32(body, n, sizeof body, stemMarkerSum(body, static_cast<uint16_t>(n - 4)), true);
        at = stemAppend(body, at, sizeof body, "\n");
        memset(text, '\n', sizeof text);
        memcpy(text, body, at);
        CHECK(stemMarkerRead(text, kStemMarkerBytes, back) && (back.sclust == 100) && (back.head == 8) && (back.stripe == 16) && (back.stripes == 10), "STRIPE 100 8 16 10");
    }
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
    v.takeRate100 = 1234, v.takeLongestMs = 1999;  // the card measured in the take, the widest text
    cases.push_back({"stems_rec_rate", v});
    v.takeRate100 = 387, v.takeLongestMs = 312;
    v.fill = 93;
    v.state = STEM_TAIL;
    cases.push_back({"stems_tail", v});
    v.state = STEM_FINISH;
    cases.push_back({"stems_saving", v});
    // the STEMS page: CUSTOM with the cursor, the layers' names and live meters at every level
    {
        StemView p = v;
        p.page = true;
        p.state = STEM_REC;
        p.what = STEM_WHAT_CUSTOM;
        p.mask = (1u << 0) | (1u << 3) | (1u << 9) | (1u << STEM_FX1) | (1u << STEM_REV) | (1u << STEM_MIX);
        const char* names[kStemLayers] = {"KICK", "SNARE", "HATCLOSE", "BIGBASSLINE", "", "RIM", "CLAP", "TOM", "PERC", "VOX"};
        for (uint8_t i = 0; i < kStemLayers; i++) snprintf(p.names[i], sizeof p.names[i], "%.8s", names[i]);
        const float levels[kStemStreams] = {-3, -99, -12, 2.5f, -40, -59, -61, -6.5f, 0, 6, 12, -20, -1, -30, -8, -70, -0.4f};
        for (uint8_t s = 0; s < kStemStreams; s++) p.meterDb[s] = p.topDb[s] = levels[s];
        for (uint8_t c = 0; c < kStemStreams; c += 4) {
            p.cursor = c;
            cases.push_back({"stems_page", p});
        }
        p.state = STEM_OFF;
        p.cursor = STEM_MIX;
        cases.push_back({"stems_page_idle", p});
    }
    for (uint8_t r = STEM_END_STOP; r <= STEM_END_CPU; r++) {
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
        if ((c.v.state == STEM_REC) && !c.v.page) {
            CHECK(hasText(lcd, "1:02:05") && hasText(lcd, " 34%") && hasText(lcd, "T123_128BPM"), "%s: the take's time, buffer and folder", c.name);
            CHECK(hasText(lcd, "ECHO") && hasText(lcd, "17 FILES") && hasText(lcd, "NEEDS 6.0 MB/S"), "%s: DUB names FX1 ECHO, ALL is 17 files at 6 MB/s", c.name);
        }
        if (c.v.hasLast) CHECK(hasText(lcd, stemResultText(c.v.result)), "%s: how the last take ended", c.name);
        if (c.v.page) CHECK(hasText(lcd, "L04 BIGBASSL") && hasText(lcd, "  +3") && hasText(lcd, "REC: RECORD"), "%s: names cut to 8, the take's loudest, the page's help", c.name);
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
    // the meters likewise
    {
        StemView m1 = a, m2 = a;
        m1.page = m2.page = true;
        m1.mask = m2.mask = (1u << kStemStreams) - 1u;
        for (uint8_t s = 0; s < kStemStreams; s++) {
            m1.meterDb[s] = m1.topDb[s] = 6.0f - s * 4.0f;
            m2.meterDb[s] = m2.topDb[s] = -66.0f + s * 4.0f;
        }
        FakeLcd o2, f2;
        stemDraw(o2, m1);
        stemDrawMeters(o2, m2);
        stemDraw(f2, m2);
        int d2 = 0;
        for (int y = kGsAreaY; y < kGsAreaY + kGsAreaH; y++)
            for (int x = kGsAreaX; x < kGsAreaX + kGsAreaW; x++) d2 += (o2.pixels[y * FakeLcd::W + x] != f2.pixels[y * FakeLcd::W + x]) ? 1 : 0;
        CHECK(d2 == 0, "the meters drawn over themselves: %d pixels differ from a fresh draw", d2);
        // a cursor moved by drawing the two rows again
        FakeLcd o3, f3;
        m2.cursor = 2;
        stemDraw(o3, m2);
        m2.cursor = 13;
        stemDrawCell(o3, m2, 2);
        stemDrawCell(o3, m2, 13);
        stemDraw(f3, m2);
        int d3 = 0;
        for (int y = kGsAreaY; y < kGsAreaY + kGsAreaH; y++)
            for (int x = kGsAreaX; x < kGsAreaX + kGsAreaW; x++) d3 += (o3.pixels[y * FakeLcd::W + x] != f3.pixels[y * FakeLcd::W + x]) ? 1 : 0;
        CHECK(d3 == 0, "the cursor moved: %d pixels differ from a fresh draw", d3);
    }
    // the meter's scale and fall
    CHECK(stemMeterWidth(-99.0f, 260) == 0 && stemMeterWidth(-60.0f, 260) == 0 && stemMeterWidth(6.0f, 260) == 260 && stemMeterWidth(20.0f, 260) == 260, "meter ends");
    CHECK(stemMeterWidth(-27.0f, 260) == 130, "meter middle %u", stemMeterWidth(-27.0f, 260));
    CHECK(std::fabs(stemMeterFall(-99.0f, 1.0f)) < 0.01f, "a full-scale peak shows 0 dB at once");
    CHECK(std::fabs(stemMeterFall(0.0f, 0.0f) + 6.0f) < 0.01f, "silence: falls 6 dB per drawing");
    CHECK(stemMeterFall(-98.0f, 0.0f) == -99.0f, "and stops at the floor");
    // the field
    char buf[12];
    StemView f;
    CHECK(!strcmp(stemFieldText(f, buf), "    PLAYED"), "field idle");
    f.state = STEM_REC;
    f.frames = 44100u * 83u;
    CHECK(!strcmp(stemFieldText(f, buf), "     01:23"), "field recording '%s'", stemFieldText(f, buf));
    CHECK(!strcmp(stemRecText(f, buf), "     01:23"), "REC recording");
    f.state = STEM_DONE;
    CHECK(!strcmp(stemRecText(f, buf), "       OFF"), "REC idle");
    f.what = STEM_WHAT_CUSTOM;
    CHECK(!strcmp(stemFieldText(f, buf), "    CUSTOM"), "field CUSTOM");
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
    testStripePlan();
    testTake();
    testCpuStop();
    testMarker();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
