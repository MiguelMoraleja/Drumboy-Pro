// Host-side tests for the stems' file layout on the card (StemStripe.h and the FatFs functions f_stripe_find,
// f_stripe_link and f_stripe_adopt in ff.c, backlog 85).
//
// The firmware's own FatFs (ff.c R0.12c, its ffconf.h) runs here on a card image in memory, made by mkfs.fat (two FATs,
// as a card formatted on a computer) when it is installed, else by FatFs's f_mkfs. Per layout (FAT32 with small
// clusters, FAT16 with 4 KB and with 32 KB clusters, 1 to 17 files):
// 1. the geometry: every cluster of every file has its own region index, and each stream's chunks in turn are one
//    sequential run of sectors;
// 2. a take is made as the firmware makes it (empty files, one run found among used clusters, the chains written, each
//    file given its chain, its size and its header), the recorder run as the firmware runs it (StemRecorder.h: the
//    interleaved rings, writes of several chunks, each to the sector ControllerStems.cpp works out), and each file read
//    back through FatFs: its data is the stream's;
// 3. the cut to the recorded length (also cut again, as after a power loss), the take removed, a run that would wrap
//    from the last cluster to the first refused; the free count and, with fsck.fat, the whole file system checked.

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
#include "diskio.h"
#include "ff.h"
}
#include "StemRecorder.h"
#include "StemStripe.h"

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

const uint32_t kSector = 512;
const uint32_t kHeadBytes = kStemDataOffset;  // a file's head (StemRecorder.h)

// ---- the card: an image in memory ----------------------------------------------------------------------------------
static std::vector<uint8_t> image;

extern "C" {
DSTATUS disk_initialize(BYTE) { return 0; }
DSTATUS disk_status(BYTE) { return 0; }
DRESULT disk_read(BYTE, BYTE* buff, DWORD sector, UINT count) {
    if ((static_cast<uint64_t>(sector) + count) * kSector > image.size()) return RES_PARERR;
    memcpy(buff, image.data() + static_cast<size_t>(sector) * kSector, static_cast<size_t>(count) * kSector);
    return RES_OK;
}
DRESULT disk_write(BYTE, const BYTE* buff, DWORD sector, UINT count) {
    if ((static_cast<uint64_t>(sector) + count) * kSector > image.size()) return RES_PARERR;
    memcpy(image.data() + static_cast<size_t>(sector) * kSector, buff, static_cast<size_t>(count) * kSector);
    return RES_OK;
}
DRESULT disk_ioctl(BYTE, BYTE cmd, void* buff) {
    switch (cmd) {
        case CTRL_SYNC: return RES_OK;
        case GET_SECTOR_COUNT: *static_cast<DWORD*>(buff) = static_cast<DWORD>(image.size() / kSector); return RES_OK;
        case GET_SECTOR_SIZE: *static_cast<WORD*>(buff) = kSector; return RES_OK;
        case GET_BLOCK_SIZE: *static_cast<DWORD*>(buff) = 1; return RES_OK;
        default: return RES_PARERR;
    }
}
DWORD get_fattime(void) { return ((46u << 25) | (12u << 21) | (19u << 16)); }  // 2026-12-19
}

static bool haveTool(const char* name_) {
    std::string cmd = std::string("command -v ") + name_ + " > /dev/null 2>&1";
    return std::system(cmd.c_str()) == 0;
}

static std::string scratch(const char* name_) {
    const char* dir = std::getenv("TMPDIR");
    return std::string(dir ? dir : "/tmp") + "/drumboy_stemfat_" + std::to_string(getpid()) + "_" + name_;
}

// The image written to a file (only the 4 KB pages that hold something: the rest stays a hole).
static bool saveImage(const std::string& path_) {
    FILE* f = std::fopen(path_.c_str(), "wb");
    if (!f) return false;
    const size_t page = 4096;
    std::vector<uint8_t> zero(page, 0);
    for (size_t at = 0; at < image.size(); at += page) {
        if (!memcmp(image.data() + at, zero.data(), page)) continue;
        std::fseek(f, static_cast<long>(at), SEEK_SET);
        std::fwrite(image.data() + at, 1, page, f);
    }
    const bool ok = (ftruncate(fileno(f), static_cast<off_t>(image.size())) == 0);
    return (std::fclose(f) == 0) && ok;
}

static bool loadImage(const std::string& path_) {
    FILE* f = std::fopen(path_.c_str(), "rb");
    if (!f) return false;
    const size_t n = std::fread(image.data(), 1, image.size(), f);
    std::fclose(f);
    return n == image.size();
}

static bool useMkfs = false, useFsck = false;

// A fresh card: fat_ 16 or 32, clusters of sectors_ sectors, mb_ MiB.
static bool makeCard(int fat_, uint32_t sectors_, uint32_t mb_) {
    image.assign(static_cast<size_t>(mb_) << 20, 0);
    if (useMkfs) {
        const std::string path = scratch("mkfs.img");
        std::remove(path.c_str());
        const std::string cmd = "mkfs.fat -C -F " + std::to_string(fat_) + " -s " + std::to_string(sectors_) + " -S 512 -n STEMTEST '" + path + "' " +
                                std::to_string(static_cast<unsigned long>(mb_) * 1024u) + " > /dev/null 2>&1";
        const bool ok = (std::system(cmd.c_str()) == 0) && loadImage(path);
        std::remove(path.c_str());
        return ok;
    }
    static uint8_t work[4096];
    return f_mkfs("", static_cast<BYTE>(((fat_ == 32) ? FM_FAT32 : FM_FAT) | FM_SFD), sectors_ * kSector, work, sizeof work) == FR_OK;
}

// fsck.fat on the image: true when it finds nothing to change (or is not installed).
static bool fsckClean(const char* what_, bool quiet_ = false) {
    if (!useFsck) return true;
    const std::string path = scratch("fsck.img");
    if (!saveImage(path)) return false;
    const std::string cmd = "fsck.fat -n '" + path + "' > '" + path + ".log' 2>&1";
    const bool ok = (std::system(cmd.c_str()) == 0);
    if (!ok && !quiet_) {
        std::printf("  fsck.fat (%s):\n", what_);
        const std::string show = "sed 's/^/    /' '" + path + ".log' | head -20";
        if (std::system(show.c_str()) != 0) std::printf("    (no log)\n");
    }
    std::remove(path.c_str());
    std::remove((path + ".log").c_str());
    return ok;
}

// A stream's sample bytes: the data byte at offset o_ of stream k_.
static inline uint8_t pattern(uint32_t k_, uint32_t o_) { return static_cast<uint8_t>((o_ * 7u + (o_ >> 9) * 13u + k_ * 101u + 1u) & 0xFF); }

static DWORD freeNow() {
    DWORD n = 0;
    FATFS* fs = nullptr;
    return (f_getfree("", &n, &fs) == FR_OK) ? n : 0;
}

// ---- 1. the geometry -------------------------------------------------------------------------------------------------
static void testGeometry() {
    const StemStripe layouts[] = {{1, 1, 1, 5}, {3, 2, 4, 7}, {17, 1, 4, 30}, {5, 64, 64, 9}, {2, 8, 1, 3}};
    for (const StemStripe& s : layouts) {
        const uint32_t total = stemStripeTotal(&s), per = stemStripeFileClusters(&s);
        std::vector<int> owner(total, -1);
        bool unique = true, where = true, links = true;
        for (uint32_t k = 0; k < s.files; k++) {
            for (uint32_t c = 0; c < per; c++) {
                const uint32_t i = stemStripeIndex(&s, k, c);
                if ((i >= total) || (owner[i] >= 0)) {
                    unique = false;
                    continue;
                }
                owner[i] = static_cast<int>(k);
                uint32_t kk = 0, cc = 0;
                stemStripeWhere(&s, i, &kk, &cc);
                where = where && (kk == k) && (cc == c);
                const uint32_t l = stemStripeLink(&s, i, per);
                links = links && ((c + 1 == per) ? (l == 1) : (l == 2 + stemStripeIndex(&s, k, c + 1)));
            }
        }
        CHECK(unique, "every cluster of every file has its own place (%u files)", s.files);
        CHECK(where, "and the place gives the file and cluster back");
        CHECK(links, "the chains run cluster by cluster, the last one ends");
        // the recorder's chunks, round by round, stream by stream: one run
        uint32_t next = s.files * s.head;
        bool sequential = true;
        for (uint32_t r = 0; r < s.stripes; r++) {
            for (uint32_t k = 0; k < s.files; k++) {
                const uint32_t at = stemStripeChunk(&s, k, r);
                sequential = sequential && (at == next) && (at == stemStripeIndex(&s, k, s.head + r * s.stripe));
                next = at + s.stripe;
            }
        }
        CHECK(sequential && (next == total), "the chunks in the recorder's order are one sequential run");
        // a cut changes nothing before stemStripeCutFrom
        for (uint32_t keep = 0; keep <= per; keep++) {
            const uint32_t from = stemStripeCutFrom(&s, keep);
            bool same = true;
            for (uint32_t i = 0; i < from; i++) same = same && (stemStripeLink(&s, i, keep) == stemStripeLink(&s, i, per));
            CHECK(same, "a cut to %u clusters leaves the run before %u alone", keep, from);
        }
    }
}

// ---- 2 and 3. a take on a card ---------------------------------------------------------------------------------------
struct Card {
    const char* name;
    int fat;
    uint32_t sectors;  // per cluster
    uint32_t mb;
    uint32_t files;
    uint32_t chunk;    // bytes
    uint32_t stripes;
};

static bool makeTake(const char* dir_, const StemStripe& s_, uint32_t clusterBytes_, DWORD& scl_) {
    char path[64];
    for (uint32_t k = 0; k < s_.files; k++) {  // the files, empty (one per pass in the firmware)
        snprintf(path, sizeof path, "%s/S%02u.WAV", dir_, k);
        FIL f;
        if (f_open(&f, path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) return false;
        if (f_close(&f) != FR_OK) return false;
    }
    if (f_stripe_find("", stemStripeTotal(&s_), &scl_) != FR_OK) return false;
    if (f_stripe_link("", scl_, &s_, stemStripeFileClusters(&s_), 0) != FR_OK) return false;
    const FSIZE_t bytes = static_cast<FSIZE_t>(stemStripeFileClusters(&s_)) * clusterBytes_;
    for (uint32_t k = 0; k < s_.files; k++) {  // each file its chain, its size and its header
        snprintf(path, sizeof path, "%s/S%02u.WAV", dir_, k);
        FIL f;
        if (f_open(&f, path, FA_OPEN_EXISTING | FA_WRITE) != FR_OK) return false;
        UINT bw = 0;
        uint8_t head[512];
        memset(head, 0xA5, sizeof head);
        head[0] = static_cast<uint8_t>(k);
        bool ok = (f_stripe_adopt(&f, scl_ + stemStripeIndex(&s_, k, 0), bytes) == FR_OK);
        ok = ok && (f_write(&f, head, sizeof head, &bw) == FR_OK) && (bw == sizeof head);
        ok = ok && (f_lseek(&f, kHeadBytes - 8) == FR_OK) && (f_write(&f, head, 8, &bw) == FR_OK) && (bw == 8);
        if ((f_close(&f) != FR_OK) || !ok) return false;
    }
    return true;
}

// The recorder as the firmware runs it: data_ bytes of each stream (whole blocks) into the interleaved rings while
// they have room (stemRoomFor, stemRingAt), each write (stemNextJob: several whole chunks where the ring has them in a
// row) straight to the sector stem_pump works out (stemSector + round x stemRoundSectors, set as stem_prepareStep sets
// them), then the last part of each stream.
static bool record(const StemStripe& s_, DWORD scl_, uint32_t chunk_, uint32_t data_, uint32_t slots_) {
    FATFS* fs = nullptr;
    DWORD n = 0;
    if ((f_getfree("", &n, &fs) != FR_OK) || !fs) return false;
    StemPlan p;
    p.streams = static_cast<uint8_t>(s_.files);
    p.chunkBytes = chunk_;
    p.ringBytes = slots_ * chunk_;
    p.jobChunks = stemJobChunksFor(p);
    std::vector<uint32_t> first(s_.files);
    const uint32_t roundSectors = s_.files * s_.stripe * fs->csize;
    for (uint32_t k = 0; k < s_.files; k++) first[k] = fs->database + (scl_ + stemStripeChunk(&s_, k, 0) - 2u) * fs->csize;
    std::vector<uint8_t> ring(static_cast<size_t>(s_.files) * p.ringBytes);
    uint32_t produced = 0, jobs = 0, writes = 0, merged = 0;
    uint64_t next = 0;
    bool sequential = true, inside = true;
    for (uint32_t guard = 0; guard < 10000000u; guard++) {
        while ((produced < data_) && stemRoomFor(p, jobs, produced, 256)) {
            for (uint32_t k = 0; k < s_.files; k++) {
                uint8_t* dst = ring.data() + stemRingAt(p, static_cast<uint8_t>(k), produced);
                for (uint32_t b = 0; b < 256; b++) dst[b] = pattern(k, produced + b);
            }
            produced += 256;
        }
        const bool final = (produced >= data_);
        StemJob job;
        if (!stemNextJob(p, jobs, produced, final, job)) {
            if (final) break;
            continue;
        }
        const uint32_t sector = first[job.stream] + (job.dataOffset / chunk_) * roundSectors;
        if (job.bytes == job.chunks * chunk_) {  // whole chunks: each write where the last one ended
            if (next && (sector != next)) sequential = false;
            next = sector + job.bytes / kSector;
        }
        inside = inside && (job.ringOffset + job.bytes <= ring.size());
        writes++;
        if (job.chunks > 1) merged++;
        if (disk_write(0, ring.data() + job.ringOffset, sector, job.bytes / kSector) != RES_OK) return false;
        jobs += job.chunks;
        if (final && stemFlushed(p, jobs, produced)) break;
    }
    CHECK(stemFlushed(p, jobs, produced) && (produced == data_), "the take is on the card (%u of %u bytes)", produced, data_);
    CHECK(sequential, "the recorder's whole chunks went to one sequential run of sectors");
    CHECK(inside, "every write reads inside the rings");
    CHECK((p.jobChunks == 1) || (merged > 0), "writes of several chunks (%u of %u, up to %u)", merged, writes, p.jobChunks);
    return true;
}

// Each file read through FatFs: its header, then data_ bytes of its stream.
static bool readBack(const char* dir_, const StemStripe& s_, uint32_t data_, FSIZE_t size_) {
    char path[64];
    bool ok = true;
    std::vector<uint8_t> buf(data_ + 1);
    for (uint32_t k = 0; k < s_.files; k++) {
        snprintf(path, sizeof path, "%s/S%02u.WAV", dir_, k);
        FIL f;
        if (f_open(&f, path, FA_READ) != FR_OK) return false;
        uint8_t head[1];
        UINT br = 0;
        ok = ok && (f_size(&f) == size_) && (f_read(&f, head, 1, &br) == FR_OK) && (br == 1) && (head[0] == k);
        ok = ok && (f_lseek(&f, kHeadBytes) == FR_OK) && (f_read(&f, buf.data(), data_, &br) == FR_OK) && (br == data_);
        for (uint32_t b = 0; ok && (b < data_); b++) ok = (buf[b] == pattern(k, b));
        f_close(&f);
    }
    return ok;
}

static void testCard(const Card& c_) {
    if (!makeCard(c_.fat, c_.sectors, c_.mb)) {
        CHECK(false, "%s: the card image", c_.name);
        return;
    }
    static FATFS fatfs;
    CHECK(f_mount(&fatfs, "", 1) == FR_OK, "%s: mounted", c_.name);
    const uint32_t cluster = c_.sectors * kSector;
    CHECK(((fatfs.fs_type == FS_FAT32) == (c_.fat == 32)) && (fatfs.csize == c_.sectors), "%s: FAT%d, %u-byte clusters (type %u)", c_.name, c_.fat, cluster, fatfs.fs_type);
    CHECK(fsckClean("new"), "%s: a new card is clean", c_.name);

    // used clusters with holes between them, before the take
    char path[64];
    std::vector<uint8_t> small(3 * cluster, 0x5A);
    for (int i = 0; i < 24; i++) {
        snprintf(path, sizeof path, "OLD%02d.BIN", i);
        FIL f;
        UINT bw = 0;
        if ((f_open(&f, path, FA_CREATE_ALWAYS | FA_WRITE) == FR_OK)) {
            f_write(&f, small.data(), static_cast<UINT>(small.size()), &bw);
            f_close(&f);
        }
    }
    for (int i = 0; i < 24; i += 2) {
        snprintf(path, sizeof path, "OLD%02d.BIN", i);
        f_unlink(path);
    }
    fatfs.last_clst = 2;  // the search starts among the holes
    f_mkdir("T001");
    f_mkdir("T002");
    const DWORD free0 = freeNow();  // with the takes' folders

    const StemStripe s = {c_.files, kHeadBytes / cluster, c_.chunk / cluster, c_.stripes};
    {  // the firmware's plan for this card: the same layout
        const StemStripe p = stemStripePlan(cluster, c_.chunk, static_cast<uint8_t>(c_.files), c_.stripes * c_.chunk / kStemFrameBytes + 4095u, 0xFFFFFFFFu / 8u);
        CHECK(stemStripeFits(cluster, c_.chunk) && (p.files == s.files) && (p.head == s.head) && (p.stripe == s.stripe) && (p.stripes == s.stripes),
              "%s: stemStripePlan gives this layout (%u %u %u %u)", c_.name, p.files, p.head, p.stripe, p.stripes);
    }
    DWORD scl = 0;
    CHECK(makeTake("T001", s, cluster, scl), "%s: the take made", c_.name);
    CHECK(freeNow() + stemStripeTotal(&s) == free0, "%s: it took its run (%lu free of %lu before, %u clusters)", c_.name, static_cast<unsigned long>(freeNow()),
          static_cast<unsigned long>(free0), stemStripeTotal(&s));
    CHECK(fsckClean("made"), "%s: clean with the take made", c_.name);
    const FSIZE_t full = static_cast<FSIZE_t>(stemStripeFileClusters(&s)) * cluster;
    CHECK(readBack("T001", s, 0, full), "%s: each file has its size and its header", c_.name);

    // the recorder, then the cut to what it recorded
    const uint32_t rounds = c_.stripes / 3, tail = c_.chunk / 2 + 1024;
    const uint32_t data = rounds * c_.chunk + tail;
    CHECK(record(s, scl, c_.chunk, data, 4 + c_.files % 5), "%s: recorded", c_.name);
    CHECK(readBack("T001", s, data, full), "%s: each file reads back its stream through its chain", c_.name);
    const uint32_t keep = s.head + (data + cluster - 1) / cluster;
    CHECK(stemStripeKeep(s, data / kStemFrameBytes) == keep, "%s: the firmware keeps %u clusters a file", c_.name, keep);
    for (int pass = 0; pass < 2; pass++) {  // the second as after a power loss during the first
        CHECK(f_stripe_link("", scl, &s, keep, stemStripeCutFrom(&s, keep)) == FR_OK, "%s: cut (pass %d)", c_.name, pass);
        for (uint32_t k = 0; k < s.files; k++) {
            snprintf(path, sizeof path, "T001/S%02u.WAV", k);
            FIL f;
            bool ok = (f_open(&f, path, FA_OPEN_EXISTING | FA_WRITE) == FR_OK);
            ok = ok && (f_stripe_adopt(&f, scl + stemStripeIndex(&s, k, 0), kHeadBytes + data) == FR_OK);
            ok = (f_close(&f) == FR_OK) && ok;
            CHECK(ok, "%s: file %u gets its length", c_.name, k);
        }
        CHECK(freeNow() + s.files * keep == free0, "%s: the rest of the run is free again (pass %d)", c_.name, pass);
        CHECK(readBack("T001", s, data, kHeadBytes + data), "%s: the files keep their streams after the cut", c_.name);
        CHECK(fsckClean("cut"), "%s: clean after the cut (pass %d)", c_.name, pass);
    }
    for (uint32_t k = 0; k < s.files; k++) {
        snprintf(path, sizeof path, "T001/S%02u.WAV", k);
        f_unlink(path);
    }
    CHECK(freeNow() == free0, "%s: the files deleted, the card has its space back", c_.name);
    CHECK(fsckClean("deleted"), "%s: clean after deleting the take", c_.name);

    // a take that recorded nothing: the run freed in one pass, then the files go
    CHECK(makeTake("T002", s, cluster, scl), "%s: a second take made", c_.name);
    CHECK(f_stripe_link("", scl, &s, 0, 0) == FR_OK, "%s: its run freed", c_.name);
    for (uint32_t k = 0; k < s.files; k++) {
        snprintf(path, sizeof path, "T002/S%02u.WAV", k);
        FIL f;
        bool ok = (f_open(&f, path, FA_OPEN_EXISTING | FA_WRITE) == FR_OK) && (f_stripe_adopt(&f, 0, 0) == FR_OK);
        ok = (f_close(&f) == FR_OK) && ok;
        CHECK(ok && (f_unlink(path) == FR_OK), "%s: file %u removed", c_.name, k);
    }
    CHECK(freeNow() == free0, "%s: nothing left of it", c_.name);
    CHECK(makeTake("T002", s, cluster, scl), "%s: the whole run again, where the first take was", c_.name);
    CHECK(f_stripe_link("", scl, &s, 0, 0) == FR_OK, "%s: freed", c_.name);
    for (uint32_t k = 0; k < s.files; k++) {
        snprintf(path, sizeof path, "T002/S%02u.WAV", k);
        f_unlink(path);  // a chain already freed: nothing to walk
    }
    CHECK(freeNow() == free0, "%s: deleting the files of a freed run frees nothing twice", c_.name);
    CHECK(fsckClean("freed and deleted"), "%s: clean", c_.name);
    if (useFsck) {  // the checker itself: a file sharing another's clusters is found
        FIL a, b;
        bool ok = (f_open(&a, "OLD01.BIN", FA_READ) == FR_OK);
        const DWORD shared = a.obj.sclust;
        f_close(&a);
        ok = ok && (f_open(&b, "CROSS.BIN", FA_CREATE_ALWAYS | FA_WRITE) == FR_OK) && (f_stripe_adopt(&b, shared, cluster) == FR_OK);
        ok = (f_close(&b) == FR_OK) && ok;
        CHECK(ok && !fsckClean("cross-linked, on purpose", true), "%s: fsck.fat finds a cross-linked file", c_.name);
        ok = (f_open(&b, "CROSS.BIN", FA_OPEN_EXISTING | FA_WRITE) == FR_OK) && (f_stripe_adopt(&b, 0, 0) == FR_OK);
        ok = (f_close(&b) == FR_OK) && ok && (f_unlink("CROSS.BIN") == FR_OK);
        CHECK(ok && fsckClean("cross-link undone"), "%s: and nothing once it is undone", c_.name);
    }
    f_unlink("T001");
    f_unlink("T002");
    CHECK(fsckClean("cancelled"), "%s: clean after a cancelled take", c_.name);

    f_mount(nullptr, "", 0);
}

// A run is never found across the end of the card: on a fresh card, the middle filled, free only at the end and
// the start (f_expand's own search would take the two as one run).
static void testWrap(const Card& c_) {
    if (!makeCard(c_.fat, c_.sectors, c_.mb)) return;
    static FATFS fatfs;
    if (f_mount(&fatfs, "", 1) != FR_OK) return;
    const uint32_t cluster = c_.sectors * kSector;
    const DWORD last = fatfs.n_fatent;  // clusters 2 .. last - 1
    DWORD firstFree = 0;
    fatfs.last_clst = 2;
    CHECK(f_stripe_find("", 1, &firstFree) == FR_OK, "%s: the first free cluster", c_.name);
    const DWORD tailFree = 40, headFree = 30;
    const DWORD fill = (last - tailFree) - (firstFree + headFree);
    FIL f;
    bool ok = (f_open(&f, "FILL.BIN", FA_CREATE_ALWAYS | FA_WRITE) == FR_OK);
    fatfs.last_clst = firstFree + headFree;
    ok = ok && (f_expand(&f, static_cast<FSIZE_t>(fill) * cluster, 1) == FR_OK) && (f.obj.sclust == firstFree + headFree);
    ok = (f_close(&f) == FR_OK) && ok;
    CHECK(ok, "%s: the middle of the card filled", c_.name);
    DWORD at = 0;
    fatfs.last_clst = last - tailFree;  // wherever FatFs would start
    CHECK(f_stripe_find("", tailFree + 5, &at) == FR_DENIED, "%s: no run across the end (40 free at the end, 30 at the start)", c_.name);
    CHECK((f_stripe_find("", tailFree, &at) == FR_OK) && (at == last - tailFree), "%s: the run at the end", c_.name);
    CHECK((f_stripe_find("", headFree, &at) == FR_OK) && (at == firstFree), "%s: the first run that fits", c_.name);
    CHECK(fsckClean("filled"), "%s: clean", c_.name);
    f_unlink("FILL.BIN");
    f_mount(nullptr, "", 0);
}

int main() {
    useMkfs = haveTool("mkfs.fat");
    useFsck = haveTool("fsck.fat");
    if (!useMkfs) std::printf("  (mkfs.fat not installed: the cards are made by FatFs, with one FAT)\n");
    if (!useFsck) std::printf("  (fsck.fat not installed: the file systems are checked through FatFs only)\n");
    testGeometry();
    const Card cards[] = {
        {"FAT32 1 KB clusters", 32, 2, 96, 6, 32768, 40},
        {"FAT32 1 KB clusters, 128 KB chunks", 32, 2, 96, 3, 131072, 25},
        {"FAT16 4 KB clusters", 16, 8, 64, 10, 65536, 30},
        {"FAT16 32 KB clusters, 17 streams", 16, 64, 160, 17, 131072, 45},
        {"FAT16 32 KB clusters, one stream", 16, 64, 160, 1, 262144, 12},
    };
    for (const Card& c : cards) testCard(c);
    testWrap(cards[0]);
    testWrap(cards[2]);
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
