#ifndef __STEM_RECORDER_H
#define __STEM_RECORDER_H

// STEMS (V1.26, backlog 79): recording every layer, the line-in, the metronome, each effect's return, the hiss and the
// mix as WAV files (32-bit float, stereo, 44.1 kHz), the take starting and ending on a bar.
//
// What happens where:
//   - the audio interrupt splits each block (StemSplit.h) and appends one block per stream to that stream's ring in the
//     SDRAM (taken from the free part of the sample pool for the take);
//   - the card is written in large pieces (chunks) by DMA, round-robin over the streams, straight into files made at
//     the start of the take at their full length, so a chunk's place on the card is known without FatFs: the files of
//     a take share one run of clusters in stripes of one chunk (StemStripe.h, backlog 85), so the chunks reach the card
//     in order, and several that follow each other go in one write; a writer that never waits starts the next write as
//     soon as the card is ready;
//   - the main loop makes the files at the start, rewrites a small marker file every few seconds (what is safely on
//     the card) and at the end cuts each file to its length and writes its header. A take cut off by a power loss is
//     finished from the marker at the next start.
// The ring of a stream that the card cannot keep up with fills: the take then ends where the data is still whole
// (CARD TOO SLOW), it never writes a gap.
//
// Hardware-free (02 Software/tests/test_stemrecorder.cpp).

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "StemStripe.h"

// The files, the marker and the screen run a few times per take, never in the audio path: kept small (one copy, optimised for size).
#define STEMSMALL __attribute__((noinline, optimize("Os")))

const uint32_t kStemRate = 44100;
const uint32_t kStemFrameBytes = 8;          // stereo 32-bit float
const uint32_t kStemDataOffset = 32768;      // the header and a JUNK chunk: the samples start on a 32 KB boundary of the file
const uint32_t kStemBytesPerSecond = kStemRate * kStemFrameBytes;  // 352,800
const uint32_t kStemSector = 512;

// The streams: ten layers, then the line-in, the metronome, the three returns, the hiss and the mix.
const uint8_t kStemLayers = 10;
enum : uint8_t {
    STEM_LINE = 10,
    STEM_CLICK = 11,
    STEM_FX1 = 12,
    STEM_FX2 = 13,
    STEM_REV = 14,
    STEM_HISS = 15,
    STEM_MIX = 16,
};
const uint8_t kStemStreams = 17;

// WHAT of the page.
enum : uint8_t {
    STEM_WHAT_PLAYED = 0,  // layers with a sample, the line-in in DUB mode, the click if on, returns of effects that are on, the hiss if on, the mix
    STEM_WHAT_ALL = 1,     // every stream
    STEM_WHAT_MIX = 2,     // the mix alone
    STEM_WHAT_CUSTOM = 3,  // the streams chosen on the STEMS page (STREAM and IN, or a pad for its layer)
};
const uint8_t kStemWhatCount = 4;
const char* const kStemWhatName[kStemWhatCount] = {"PLAYED", "ALL", "MIX ONLY", "CUSTOM"};

// The longest take: the files are made this long at the start (or as long as the card's free space allows, at least
// kStemMinMinutes), then cut to what was recorded.
const uint8_t kStemMaxMinutes = 60;
const uint8_t kStemMinMinutes = 5;
// LENGTH of the page: the longest take asked for (less to make at the start, less of the card taken).
const uint8_t kStemLengthCount = 5;
const uint8_t kStemLengthMinutes[kStemLengthCount] = {5, 10, 20, 30, 60};
const uint8_t kStemLengthDefault = 4;

// ---- the WAV header -------------------------------------------------------------------------------------------------
// RIFF, fmt (IEEE float, 2 channels, 32 bits), fact, JUNK up to kStemDataOffset, data. out_ gets the first 512 bytes
// (the rest of the JUNK chunk is whatever the card holds: a reader skips it).
const uint32_t kStemJunkBytes = kStemDataOffset - 12 - 26 - 12 - 8 - 8;  // 32,702
static_assert((kStemJunkBytes & 1u) == 0, "a RIFF chunk is padded to an even size: the JUNK must need none");

inline void stemPut32(uint8_t* p_, uint32_t v_) {
    p_[0] = static_cast<uint8_t>(v_), p_[1] = static_cast<uint8_t>(v_ >> 8), p_[2] = static_cast<uint8_t>(v_ >> 16), p_[3] = static_cast<uint8_t>(v_ >> 24);
}
inline void stemPut16(uint8_t* p_, uint16_t v_) { p_[0] = static_cast<uint8_t>(v_), p_[1] = static_cast<uint8_t>(v_ >> 8); }
inline uint32_t stemGet32(const uint8_t* p_) { return p_[0] | (p_[1] << 8) | (p_[2] << 16) | (static_cast<uint32_t>(p_[3]) << 24); }
inline uint16_t stemGet16(const uint8_t* p_) { return static_cast<uint16_t>(p_[0] | (p_[1] << 8)); }

// The longest stream a FAT32 file holds (4 GB - 1), in whole blocks of 32 frames: 536 million frames, 3 h 22 min.
const uint32_t kStemMaxFrames = ((0xFFFFFFFFu - kStemDataOffset) / kStemFrameBytes) & ~31u;

STEMSMALL inline void stemWavHeader(uint8_t* out_, uint32_t frames_) {
    memset(out_, 0, 512);
    if (frames_ > kStemMaxFrames) frames_ = kStemMaxFrames;
    const uint32_t data = frames_ * kStemFrameBytes;
    memcpy(out_, "RIFF", 4);
    stemPut32(out_ + 4, kStemDataOffset - 8 + data);
    memcpy(out_ + 8, "WAVE", 4);
    memcpy(out_ + 12, "fmt ", 4);
    stemPut32(out_ + 16, 18);
    stemPut16(out_ + 20, 3);  // WAVE_FORMAT_IEEE_FLOAT
    stemPut16(out_ + 22, 2);
    stemPut32(out_ + 24, kStemRate);
    stemPut32(out_ + 28, kStemBytesPerSecond);
    stemPut16(out_ + 32, static_cast<uint16_t>(kStemFrameBytes));
    stemPut16(out_ + 34, 32);
    stemPut16(out_ + 36, 0);  // cbSize
    memcpy(out_ + 38, "fact", 4);
    stemPut32(out_ + 42, 4);
    stemPut32(out_ + 46, frames_);
    memcpy(out_ + 50, "JUNK", 4);
    stemPut32(out_ + 54, kStemJunkBytes);
    // the data chunk's header is the last 8 bytes before kStemDataOffset (stemWavDataHeader)
}

// The 8 bytes "data" + size that end the header region (at kStemDataOffset - 8).
inline void stemWavDataHeader(uint8_t* out8_, uint32_t frames_) {
    if (frames_ > kStemMaxFrames) frames_ = kStemMaxFrames;
    memcpy(out8_, "data", 4);
    stemPut32(out8_ + 4, frames_ * kStemFrameBytes);
}

// Reads a header written by stemWavHeader() + stemWavDataHeader() (first 512 bytes and the last 8 of the header
// region): the frames, or false if it is not one.
STEMSMALL inline bool stemWavParse(const uint8_t* head_, const uint8_t* dataHead_, uint32_t& frames_) {
    if (memcmp(head_, "RIFF", 4) || memcmp(head_ + 8, "WAVE", 4) || memcmp(head_ + 12, "fmt ", 4) || memcmp(head_ + 38, "fact", 4) || memcmp(head_ + 50, "JUNK", 4)) return false;
    if ((stemGet16(head_ + 20) != 3) || (stemGet16(head_ + 22) != 2) || (stemGet32(head_ + 24) != kStemRate) || (stemGet16(head_ + 34) != 32)) return false;
    if ((stemGet32(head_ + 54) != kStemJunkBytes) || memcmp(dataHead_, "data", 4)) return false;
    frames_ = stemGet32(head_ + 46);
    if (stemGet32(dataHead_ + 4) != frames_ * kStemFrameBytes) return false;
    return stemGet32(head_ + 4) == kStemDataOffset - 8 + frames_ * kStemFrameBytes;
}

inline uint32_t stemFileBytes(uint32_t frames_) { return kStemDataOffset + frames_ * kStemFrameBytes; }

// ---- names ----------------------------------------------------------------------------------------------------------
// A name as a file name part: A-Z, 0-9, the rest one '_', none at the ends, at most max_ characters (out_ holds max_ + 1).
STEMSMALL inline void stemCleanName(const char* in_, char* out_, uint8_t max_) {
    uint8_t n = 0;
    bool gap = false;
    for (const char* p = in_; p && *p && (n < max_); p++) {
        char c = *p;
        if ((c >= 'a') && (c <= 'z')) c = static_cast<char>(c - 'a' + 'A');
        const bool ok = ((c >= 'A') && (c <= 'Z')) || ((c >= '0') && (c <= '9'));
        if (!ok) {
            gap = (n > 0);
            continue;
        }
        if (gap && (n + 1 < max_)) out_[n++] = '_';
        gap = false;
        out_[n++] = c;
    }
    out_[n] = 0;
}

// The file of stream s_: L01_KICK.WAV (layerName_ the layer's sample or instrument, may be empty: L01.WAV), LINEIN.WAV,
// CLICK.WAV, ECHO.WAV (FX1 in DUB mode) or FX1.WAV, FX2.WAV, REVERB.WAV, HISS.WAV, MIX.WAV. out_ holds 24 characters.
STEMSMALL inline void stemFileName(uint8_t s_, const char* layerName_, bool dub_, char* out_) {
    if (s_ < kStemLayers) {
        char clean[13];
        stemCleanName(layerName_, clean, 12);
        out_[0] = 'L', out_[1] = static_cast<char>('0' + (s_ + 1) / 10), out_[2] = static_cast<char>('0' + (s_ + 1) % 10), out_[3] = 0;
        if (clean[0]) {
            strcat(out_, "_");
            strcat(out_, clean);
        }
        strcat(out_, ".WAV");
        return;
    }
    static const char* const names[] = {"LINEIN.WAV", "CLICK.WAV", "FX1.WAV", "FX2.WAV", "REVERB.WAV", "HISS.WAV", "MIX.WAV"};
    strcpy(out_, ((s_ == STEM_FX1) && dub_) ? "ECHO.WAV" : names[(s_ - kStemLayers) % 7]);
}

// The take's folder in Stems: T001_120BPM (number_ 1 to 999, the tempo rounded).
STEMSMALL inline void stemTakeDir(uint16_t number_, uint16_t bpm_, char* out_) {
    if (number_ > 999) number_ = 999;
    if (bpm_ > 999) bpm_ = 999;
    out_[0] = 'T';
    out_[1] = static_cast<char>('0' + number_ / 100), out_[2] = static_cast<char>('0' + (number_ / 10) % 10), out_[3] = static_cast<char>('0' + number_ % 10);
    out_[4] = '_';
    uint8_t n = 5;
    if (bpm_ >= 100) out_[n++] = static_cast<char>('0' + bpm_ / 100);
    if (bpm_ >= 10) out_[n++] = static_cast<char>('0' + (bpm_ / 10) % 10);
    out_[n++] = static_cast<char>('0' + bpm_ % 10);
    memcpy(out_ + n, "BPM", 4);
}

// The number of a take folder (T001_...), 0 if the name is not one.
inline uint16_t stemTakeNumber(const char* name_) {
    if (!name_ || ((name_[0] != 'T') && (name_[0] != 't'))) return 0;
    uint16_t v = 0;
    for (uint8_t i = 1; i <= 3; i++) {
        if ((name_[i] < '0') || (name_[i] > '9')) return 0;
        v = static_cast<uint16_t>(v * 10 + (name_[i] - '0'));
    }
    return (name_[4] == '_') ? v : 0;
}

// ---- which streams ----------------------------------------------------------------------------------------------------
struct StemSources {
    uint16_t layerLoaded;  // bit per layer: a sample or an instrument
    bool lineIn;           // the line-in is in the mix (DUB: its fader up and not muted; CHAIN: its volume up)
    bool click;            // the metronome sounds
    bool fx1, fx2, rev;    // the effect is on
    bool hiss;             // the hiss bed is on
};

// The streams a take records (bit per stream), for WHAT what_ (custom_: the streams chosen for CUSTOM).
inline uint32_t stemStreamsFor(uint8_t what_, const StemSources& s_, uint32_t custom_ = 0) {
    if (what_ == STEM_WHAT_MIX) return 1u << STEM_MIX;
    if (what_ == STEM_WHAT_ALL) return (1u << kStemStreams) - 1u;
    if (what_ == STEM_WHAT_CUSTOM) return custom_ & ((1u << kStemStreams) - 1u);
    uint32_t m = (s_.layerLoaded & ((1u << kStemLayers) - 1u)) | (1u << STEM_MIX);
    if (s_.lineIn) m |= 1u << STEM_LINE;
    if (s_.click) m |= 1u << STEM_CLICK;
    if (s_.fx1) m |= 1u << STEM_FX1;
    if (s_.fx2) m |= 1u << STEM_FX2;
    if (s_.rev) m |= 1u << STEM_REV;
    if (s_.hiss) m |= 1u << STEM_HISS;
    return m;
}

inline uint8_t stemCount(uint32_t mask_) {
    uint8_t n = 0;
    for (uint8_t s = 0; s < kStemStreams; s++) n = static_cast<uint8_t>(n + ((mask_ >> s) & 1u));
    return n;
}

// ---- memory and card plan -------------------------------------------------------------------------------------------
// Each stream gets a ring of whole chunks in the SDRAM; a chunk is what one card write takes. Large chunks keep the
// card's own work per write small; at least four per ring let the card fall behind for a while (its write pauses).
const uint32_t kStemRingMax = 1024u * 1024u;  // 3 s of one stream
const uint8_t kStemChunkSizes = 4;
const uint32_t kStemChunkBytes[kStemChunkSizes] = {262144u, 131072u, 65536u, 32768u};
const uint32_t kStemRingMinChunks = 4;

struct StemPlan {
    uint8_t streams = 0;
    uint32_t chunkBytes = 0;
    uint32_t ringBytes = 0;   // per stream (slots of one chunk)
    uint32_t jobChunks = 1;   // chunks one card write may take (striped files: chunks that follow each other on the card)
};

// The rings are interleaved: slot (round % slots) holds every stream's chunk of that round, stream after stream, so chunk
// j of the take (stream j % streams, round j / streams) sits at (j % (slots x streams)) x chunk, in the order the
// striped files have them on the card. The byte of the ring memory where data byte pos_ of stream slot_ goes:
inline uint32_t stemRingAt(const StemPlan& p_, uint8_t slot_, uint32_t pos_) {
    const uint32_t round = pos_ / p_.chunkBytes, slots = p_.ringBytes / p_.chunkBytes;
    return ((round % slots) * p_.streams + slot_) * p_.chunkBytes + pos_ % p_.chunkBytes;
}

// A card write may take up to 512 KB (an eighth of a second at 4 MB/s: well inside SD_TIMEOUT's 0.8 s with a pause of
// the card, and the main loop never waits long for the card) and a quarter of the rings (a write frees its chunks when
// it ends).
const uint32_t kStemJobMaxBytes = 512u * 1024u;
inline uint32_t stemJobChunksFor(const StemPlan& p_) {
    uint32_t bytes = p_.streams * p_.ringBytes / 4u;
    if (bytes > kStemJobMaxBytes) bytes = kStemJobMaxBytes;
    const uint32_t n = p_.chunkBytes ? (bytes / p_.chunkBytes) : 0;
    return (n > 1u) ? n : 1u;
}

// The plan for streams_ streams in freeBytes_ of memory, false if even the smallest does not fit.
STEMSMALL inline bool stemPlanMake(uint32_t freeBytes_, uint8_t streams_, StemPlan& p_) {
    p_ = StemPlan();
    if (streams_ == 0) return false;
    uint32_t per = freeBytes_ / streams_;
    if (per > kStemRingMax) per = kStemRingMax;
    for (uint8_t c = 0; c < kStemChunkSizes; c++) {
        const uint32_t chunk = kStemChunkBytes[c];
        if (per >= kStemRingMinChunks * chunk) {
            p_.streams = streams_;
            p_.chunkBytes = chunk;
            p_.ringBytes = (per / chunk) * chunk;
            return true;
        }
    }
    return false;
}

// The longest take (frames, whole blocks) the card's free space holds for streams_ streams: each file is
// kStemDataOffset + frames x 8 bytes, rounded to clusters of clusterBytes_.
STEMSMALL inline uint32_t stemFramesForSpace(uint64_t freeBytes_, uint8_t streams_, uint32_t clusterBytes_) {
    if ((streams_ == 0) || (clusterBytes_ == 0)) return 0;
    const uint64_t per = freeBytes_ / streams_;
    const uint64_t clusters = per / clusterBytes_;
    const uint64_t bytes = clusters * clusterBytes_;
    if (bytes <= kStemDataOffset) return 0;
    uint64_t frames = (bytes - kStemDataOffset) / kStemFrameBytes;
    if (frames > kStemMaxFrames) frames = kStemMaxFrames;
    return static_cast<uint32_t>(frames) & ~31u;
}

// ---- the striped files (StemStripe.h) ----------------------------------------------------------------------------------
// They need heads and chunks of whole clusters: clusters of up to kStemDataOffset (cards to 2 TB as formatted, 32 KB).
// A card with larger clusters gets the files one run each (f_expand), its chunks one per write.
inline bool stemStripeFits(uint32_t clusterBytes_, uint32_t chunkBytes_) {
    return (clusterBytes_ >= kStemSector) && (clusterBytes_ <= kStemDataOffset) && ((kStemDataOffset % clusterBytes_) == 0) &&
           (chunkBytes_ >= clusterBytes_) && ((chunkBytes_ % clusterBytes_) == 0);
}

// The stripes of a take for files_ streams: what spaceFrames_ (stemFramesForSpace) holds in whole chunks, no more than
// LENGTH (longestFrames_) rounded up to a chunk. The frames the files then hold: stripes x chunk / 8.
STEMSMALL inline StemStripe stemStripePlan(uint32_t clusterBytes_, uint32_t chunkBytes_, uint8_t files_, uint32_t spaceFrames_, uint32_t longestFrames_) {
    StemStripe s;
    s.files = files_;
    s.head = kStemDataOffset / clusterBytes_;
    s.stripe = chunkBytes_ / clusterBytes_;
    const uint32_t room = static_cast<uint32_t>(static_cast<uint64_t>(spaceFrames_) * kStemFrameBytes / chunkBytes_);
    const uint32_t want = static_cast<uint32_t>((static_cast<uint64_t>(longestFrames_) * kStemFrameBytes + chunkBytes_ - 1u) / chunkBytes_);
    s.stripes = (want < room) ? want : room;
    return s;
}
inline uint32_t stemStripeFrames(const StemStripe& s_, uint32_t chunkBytes_) {
    return static_cast<uint32_t>(static_cast<uint64_t>(s_.stripes) * chunkBytes_ / kStemFrameBytes);
}
// The clusters each file keeps when frames_ were recorded (its head and its data, whole clusters).
inline uint32_t stemStripeKeep(const StemStripe& s_, uint32_t frames_) {
    if (frames_ == 0) return 0;
    const uint32_t cluster = kStemDataOffset / s_.head;
    return s_.head + static_cast<uint32_t>((static_cast<uint64_t>(frames_) * kStemFrameBytes + cluster - 1u) / cluster);
}

// ---- the writer's queue -------------------------------------------------------------------------------------------------
// Chunk j of the take is stream j % streams, round j / streams: data bytes [round x chunk, + chunk) of that stream.
// produced_ is how many data bytes each stream has in its ring (all the same: the audio appends a block to every stream
// at once). jobsDone_ counts chunks on the card.
struct StemJob {
    uint8_t stream;       // the first chunk's stream (0 .. streams - 1)
    uint32_t ringOffset;  // where in the ring memory (the chunks of a write follow each other there)
    uint32_t dataOffset;  // where in that stream's data (the file offset is kStemDataOffset more)
    uint32_t bytes;       // whole sectors
    uint32_t chunks;      // chunks the write takes (1, or up to jobChunks whole ones)
};

// The next write, if there is one: whole chunks (as many as follow each other in the ring, up to jobChunks), or the last
// part of a stream once the take ended (final_).
inline bool stemNextJob(const StemPlan& p_, uint32_t jobsDone_, uint32_t produced_, bool final_, StemJob& job_) {
    if ((p_.streams == 0) || (p_.chunkBytes == 0)) return false;
    const uint32_t start = (jobsDone_ / p_.streams) * p_.chunkBytes;
    if (start >= produced_) return false;
    uint32_t bytes = produced_ - start, chunks = 1;
    if (bytes >= p_.chunkBytes) {
        const uint32_t wrap = (p_.ringBytes / p_.chunkBytes) * p_.streams;  // chunks in the ring
        while ((chunks < p_.jobChunks) && ((jobsDone_ + chunks) % wrap != 0) &&
               (((jobsDone_ + chunks) / p_.streams + 1u) * p_.chunkBytes <= produced_))
            chunks++;
        bytes = chunks * p_.chunkBytes;
    } else if (!final_) {
        return false;
    }
    job_.stream = static_cast<uint8_t>(jobsDone_ % p_.streams);
    job_.ringOffset = stemRingAt(p_, job_.stream, start);
    job_.dataOffset = start;
    job_.bytes = (bytes + kStemSector - 1u) & ~(kStemSector - 1u);
    job_.chunks = chunks;
    return true;
}

// Everything produced is on the card (after the last stemNextJob(final) chunk).
inline bool stemFlushed(const StemPlan& p_, uint32_t jobsDone_, uint32_t produced_) {
    if (p_.streams == 0) return true;
    const uint32_t chunks = (produced_ + p_.chunkBytes - 1u) / p_.chunkBytes;
    return jobsDone_ >= chunks * p_.streams;
}

// The data bytes every stream has safely on the card (the slowest stream's whole chunks written).
inline uint32_t stemOnCard(const StemPlan& p_, uint32_t jobsDone_, uint32_t produced_) {
    if (p_.streams == 0) return 0;
    const uint32_t bytes = (jobsDone_ / p_.streams) * p_.chunkBytes;
    return (bytes < produced_) ? bytes : produced_;
}

// Whether the audio may append blockBytes_ more to every ring without writing over a chunk not yet on the card (the
// chunk being written counts as not yet on the card).
inline bool stemRoomFor(const StemPlan& p_, uint32_t jobsDone_, uint32_t produced_, uint32_t blockBytes_) {
    if (p_.streams == 0) return false;
    const uint32_t slowest = (jobsDone_ / p_.streams) * p_.chunkBytes;
    return (produced_ + blockBytes_) <= (slowest + p_.ringBytes);
}

// How full the rings are, 0 to 100 % (the page shows it as BUF).
inline uint8_t stemRingFill(const StemPlan& p_, uint32_t jobsDone_, uint32_t produced_) {
    if ((p_.streams == 0) || (p_.ringBytes == 0)) return 0;
    const uint32_t slowest = (jobsDone_ / p_.streams) * p_.chunkBytes;
    const uint32_t pending = (produced_ > slowest) ? (produced_ - slowest) : 0;
    const uint32_t pct = static_cast<uint32_t>((static_cast<uint64_t>(pending) * 100u) / p_.ringBytes);
    return static_cast<uint8_t>((pct > 100u) ? 100u : pct);
}

// ---- the take, block by block (in the audio interrupt) -----------------------------------------------------------------
enum : uint8_t {
    STEM_OFF = 0,
    STEM_PREPARE,  // the main loop makes the files
    STEM_ARMED,    // waiting for a bar while the song plays
    STEM_REC,      // recording; stopAsked: until the next bar
    STEM_TAIL,     // the song stopped: the echoes and the reverb ring out
    STEM_FLUSH,    // the take ended: the rest goes to the card
    STEM_FINISH,   // the main loop cuts the files and writes their headers
    STEM_DONE,     // finished (result tells how)
};

enum : uint8_t {
    STEM_END_STOP = 0,     // asked, on a bar, or the song stopped and the tail ended
    STEM_END_FULL,         // the take reached its LENGTH
    STEM_END_SLOW,         // a ring filled: the card did not keep up
    STEM_END_CARD,         // the card failed
    STEM_END_CANCEL,       // stopped before it started
    STEM_END_RESTART,      // cut off by a power loss or a restart: finished at the next start from the marker
    STEM_END_CPU,          // the audio kept using nearly all of the processor: stopped before a stall (backlog 84)
};

// The safety stop (backlog 84): a take whose audio blocks keep using nearly all of their time ends (STEM_END_CPU),
// saved up to there, before the main loop starves (CRASH 7 LOV): over 95 % for 64 blocks in a row (46 ms; the stall
// watch waits 4 s).
const uint32_t kStemCpuPermille = 950;
const uint16_t kStemCpuBlocks = 64;

// The cycles a block may take before it counts as full (budget_: the cycles a block lasts, loadBlockBudget).
inline uint32_t stemCpuLimitOf(uint32_t budget_) { return static_cast<uint32_t>((static_cast<uint64_t>(budget_) * kStemCpuPermille) / 1000u); }

// Each block, with the cycles the last one took: true once kStemCpuBlocks blocks in a row were full. over_: the count.
inline bool stemCpuFull(uint16_t& over_, uint32_t lastCycles_, uint32_t limit_) {
    if (lastCycles_ <= limit_) {
        over_ = 0;
        return false;
    }
    if (over_ < kStemCpuBlocks) over_++;
    return over_ >= kStemCpuBlocks;
}

const float kStemTailSilence = 1.0e-4f;   // -80 dBFS
const uint32_t kStemTailQuietBlocks = 690;   // 0.5 s of 32 frames
const uint32_t kStemTailMaxBlocks = 13782;   // 10 s

struct StemTake {
    volatile uint8_t state = STEM_OFF;
    volatile bool stopAsked = false;
    volatile uint8_t result = STEM_END_STOP;
    uint32_t maxFrames = 0;      // LENGTH (whole blocks)
    volatile uint32_t frames = 0;  // recorded
    uint32_t quietBlocks = 0, tailBlocks = 0;
};

// One audio block: whether it is recorded. barStart_: a bar begins with this block; playing_: the song plays;
// roomFor_: the rings have room for it; mixPeak_: the loudest sample of the mix this block (for the tail).
inline bool stemTakeBlock(StemTake& t_, bool barStart_, bool playing_, bool roomFor_, float mixPeak_, uint16_t blockFrames_) {
    switch (t_.state) {
        case STEM_ARMED:
            if (t_.stopAsked) {
                t_.result = STEM_END_CANCEL;
                t_.state = STEM_FLUSH;
                return false;
            }
            if (!(barStart_ && playing_)) return false;
            t_.state = STEM_REC;
            t_.frames = 0;
            break;
        case STEM_REC:
            if (t_.stopAsked && barStart_) {
                t_.result = STEM_END_STOP;
                t_.state = STEM_FLUSH;
                return false;
            }
            if (!playing_) {
                t_.state = STEM_TAIL;
                t_.quietBlocks = t_.tailBlocks = 0;
            }
            break;
        case STEM_TAIL:
            if (playing_ || t_.stopAsked || (t_.quietBlocks >= kStemTailQuietBlocks) || (t_.tailBlocks >= kStemTailMaxBlocks)) {
                t_.result = STEM_END_STOP;
                t_.state = STEM_FLUSH;
                return false;
            }
            t_.tailBlocks++;
            t_.quietBlocks = (mixPeak_ < kStemTailSilence) ? (t_.quietBlocks + 1) : 0;
            break;
        default:
            return false;
    }
    if (t_.frames + blockFrames_ > t_.maxFrames) {
        t_.result = STEM_END_FULL;
        t_.state = STEM_FLUSH;
        return false;
    }
    if (!roomFor_) {
        t_.result = STEM_END_SLOW;
        t_.state = STEM_FLUSH;
        return false;
    }
    t_.frames = t_.frames + blockFrames_;
    return true;
}

// ---- the marker file (Stems/REC.TXT) -------------------------------------------------------------------------------------
// Rewritten every few seconds while a take runs, always 512 bytes (one card sector, so the write is whole or not at
// all), with a checksum line. At start-up a marker left behind means a take was cut off: its files are cut to FRAMES
// and get their headers.
const uint16_t kStemMarkerBytes = 512;

struct StemMarker {
    char dir[24];
    uint32_t frames;
    uint8_t count;
    char name[kStemStreams][24];
    uint32_t sclust, head, stripe, stripes;  // the striped files' run (its first cluster, StemStripe), sclust 0: none
};

inline StemStripe stemStripeOf(const StemMarker& m_) {
    StemStripe s;
    s.files = m_.count, s.head = m_.head, s.stripe = m_.stripe, s.stripes = m_.stripes;
    return s;
}

inline uint32_t stemMarkerSum(const char* p_, uint16_t n_) {
    uint32_t h = 2166136261u;  // FNV-1a
    for (uint16_t i = 0; i < n_; i++) h = (h ^ static_cast<uint8_t>(p_[i])) * 16777619u;
    return h;
}

inline uint16_t stemAppend(char* out_, uint16_t at_, uint16_t size_, const char* s_) {
    while (*s_ && (at_ + 1 < size_)) out_[at_++] = *s_++;
    out_[at_] = 0;
    return at_;
}

inline uint16_t stemAppendU32(char* out_, uint16_t at_, uint16_t size_, uint32_t v_, bool hex_) {
    char d[12];
    uint8_t n = 0;
    const uint32_t base = hex_ ? 16u : 10u;
    do {
        const uint32_t r = v_ % base;
        d[n++] = static_cast<char>((r < 10) ? ('0' + r) : ('A' + r - 10));
        v_ /= base;
    } while (v_ && (n < 11));
    if (hex_)
        while (n < 8) d[n++] = '0';
    char s[12];
    for (uint8_t i = 0; i < n; i++) s[i] = d[n - 1 - i];
    s[n] = 0;
    return stemAppend(out_, at_, size_, s);
}

// out_ gets exactly kStemMarkerBytes bytes (padded with newlines). False if the names do not fit.
STEMSMALL inline bool stemMarkerWrite(const StemMarker& m_, char* out_) {
    char body[kStemMarkerBytes];
    uint16_t at = 0;
    at = stemAppend(body, at, sizeof(body), "DRUMBOY STEMS 1\nDIR ");
    at = stemAppend(body, at, sizeof(body), m_.dir);
    at = stemAppend(body, at, sizeof(body), "\nFRAMES ");
    at = stemAppendU32(body, at, sizeof(body), m_.frames, false);
    at = stemAppend(body, at, sizeof(body), "\n");
    if (m_.sclust) {
        const uint32_t v[4] = {m_.sclust, m_.head, m_.stripe, m_.stripes};
        at = stemAppend(body, at, sizeof(body), "STRIPE");
        for (uint8_t i = 0; i < 4; i++) {
            at = stemAppend(body, at, sizeof(body), " ");
            at = stemAppendU32(body, at, sizeof(body), v[i], false);
        }
        at = stemAppend(body, at, sizeof(body), "\n");
    }
    for (uint8_t i = 0; (i < m_.count) && (i < kStemStreams); i++) {
        at = stemAppend(body, at, sizeof(body), "FILE ");
        at = stemAppend(body, at, sizeof(body), m_.name[i]);
        at = stemAppend(body, at, sizeof(body), "\n");
    }
    at = stemAppend(body, at, sizeof(body), "SUM ");
    const uint32_t sum = stemMarkerSum(body, static_cast<uint16_t>(at - 4));
    at = stemAppendU32(body, at, sizeof(body), sum, true);
    at = stemAppend(body, at, sizeof(body), "\n");
    if (at + 1 >= kStemMarkerBytes) return false;
    memset(out_, '\n', kStemMarkerBytes);
    memcpy(out_, body, at);
    return true;
}

// The decimal number at p_ (up to a space or end_), p_ then after it; false if there is none or it holds anything else.
inline bool stemReadU32(const char*& p_, const char* end_, uint32_t& v_) {
    v_ = 0;
    const char* q = p_;
    while ((q < end_) && (*q != ' ')) {
        if ((*q < '0') || (*q > '9') || (q - p_ >= 10)) return false;
        v_ = v_ * 10u + static_cast<uint32_t>(*q++ - '0');
    }
    if (q == p_) return false;
    p_ = (q < end_) ? (q + 1) : q;
    return true;
}

STEMSMALL inline bool stemMarkerRead(const char* in_, uint16_t len_, StemMarker& m_) {
    memset(&m_, 0, sizeof(m_));
    // the checksum covers everything before "SUM "
    const char* sumAt = nullptr;
    for (uint16_t i = 0; i + 4 <= len_; i++) {
        if ((in_[i] == 'S') && !memcmp(in_ + i, "SUM ", 4) && ((i == 0) || (in_[i - 1] == '\n'))) {
            sumAt = in_ + i;
            break;
        }
    }
    if (!sumAt || (sumAt + 12 > in_ + len_)) return false;
    uint32_t sum = 0;
    for (uint8_t i = 4; i < 12; i++) {
        const char c = sumAt[i];
        const uint32_t v = ((c >= '0') && (c <= '9')) ? static_cast<uint32_t>(c - '0') : (((c >= 'A') && (c <= 'F')) ? static_cast<uint32_t>(c - 'A' + 10) : 99u);
        if (v > 15) return false;
        sum = (sum << 4) | v;
    }
    if (sum != stemMarkerSum(in_, static_cast<uint16_t>(sumAt - in_))) return false;
    if (memcmp(in_, "DRUMBOY STEMS 1\n", 16)) return false;
    const char* p = in_ + 16;
    bool haveDir = false, haveFrames = false;
    while (p < sumAt) {
        const char* end = p;
        while ((end < sumAt) && (*end != '\n')) end++;
        const uint16_t n = static_cast<uint16_t>(end - p);
        if ((n > 4) && !memcmp(p, "DIR ", 4) && (n - 4 < 24)) {
            memcpy(m_.dir, p + 4, n - 4);
            haveDir = true;
        } else if ((n > 7) && !memcmp(p, "FRAMES ", 7)) {
            const char* q = p + 7;
            if (!stemReadU32(q, end, m_.frames) || (q != end)) return false;
            haveFrames = true;
        } else if ((n > 7) && !memcmp(p, "STRIPE ", 7)) {
            const char* q = p + 7;
            uint32_t* v[4] = {&m_.sclust, &m_.head, &m_.stripe, &m_.stripes};
            for (uint8_t i = 0; i < 4; i++)
                if (!stemReadU32(q, end, *v[i])) return false;
            if ((q != end) || (m_.sclust < 2) || (m_.head == 0) || (m_.stripe == 0) || (kStemDataOffset % m_.head)) return false;
        } else if ((n > 5) && !memcmp(p, "FILE ", 5) && (n - 5 < 24) && (m_.count < kStemStreams)) {
            memcpy(m_.name[m_.count++], p + 5, n - 5);
        } else {
            return false;
        }
        p = end + 1;
    }
    return haveDir && haveFrames && (m_.count > 0);
}

// ---- the page ---------------------------------------------------------------------------------------------------------
// What the STEMS screen shows (StemScreens.h), filled by the firmware.
struct StemView {
    uint8_t state = STEM_OFF;     // the take
    uint8_t result = STEM_END_STOP;
    uint8_t what = STEM_WHAT_PLAYED;
    bool dub = false;             // FX1 is the echo
    uint32_t mask = 0;            // the streams of the take (or the ones the next take would record)
    uint32_t frames = 0;          // recorded
    uint8_t fill = 0;             // the rings, %
    uint32_t cardRate100 = 0;     // the card's write speed at its clock from the SD TEST (MB/s x 100), 0 not known
    uint32_t takeRate100 = 0;     // what it wrote in the take (now or the last one) while it had data (MB/s x 100), 0 none
    uint32_t takeLongestMs = 0;   // and its longest write
    uint32_t maxMinutes = 0;      // how long the take may run (the files' length), 0 not known yet
    char dir[24] = {0};           // the take's folder (or the last one's)
    const char* note = nullptr;   // a problem to show (NO CARD, NOT ENOUGH MEMORY ...), or null
    bool hasLast = false;         // a take ended since start-up: its result
    uint32_t lastFrames = 0;
    uint8_t lastFiles = 0;
    uint8_t length = kStemLengthDefault;  // LENGTH (index of kStemLengthMinutes)
    bool page = false;            // shown on the STEMS page (the cursor and its help), not under the I/O page's field
    uint8_t cursor = 0;           // STREAM: the stream IN sets
    char names[kStemLayers][9] = {{0}};  // the layers' sounds, short
    float meterDb[kStemStreams];  // each stream's level now (dBFS, falling), while a take runs
    float topDb[kStemStreams];    // and the loudest of the take (or the last take)
    StemView() {
        for (uint8_t s = 0; s < kStemStreams; s++) meterDb[s] = topDb[s] = -99.0f;
    }
};

// ---- the meters -------------------------------------------------------------------------------------------------------
const float kStemMeterFloorDb = -60.0f, kStemMeterTopDb = 6.0f;
inline float stemDb(float peak_) { return (peak_ > 1.0e-6f) ? 20.0f * log10f(peak_) : -99.0f; }
// A meter drawn four times a second: rises to a new peak at once, falls 6 dB per drawing (24 dB a second) otherwise.
inline float stemMeterFall(float shownDb_, float peak_) {
    const float db = stemDb(peak_), fallen = shownDb_ - 6.0f;
    float v = (db > fallen) ? db : fallen;
    if (v < -99.0f) v = -99.0f;
    if (v > 24.0f) v = 24.0f;
    return v;
}
// The lit width of a meter w_ pixels wide: -60 dBFS to +6 dBFS.
inline uint16_t stemMeterWidth(float db_, uint16_t w_) {
    if (!(db_ > kStemMeterFloorDb)) return 0;
    if (db_ >= kStemMeterTopDb) return w_;
    return static_cast<uint16_t>((db_ - kStemMeterFloorDb) / (kStemMeterTopDb - kStemMeterFloorDb) * static_cast<float>(w_));
}

// The data rate a set of streams needs, MB/s x 100 (as the SD TEST measures: 10^6 bytes).
inline uint32_t stemRate100(uint32_t mask_) { return (stemCount(mask_) * kStemBytesPerSecond + 5000u) / 10000u; }

// 03:21, or 1:02:03 past an hour.
STEMSMALL inline void stemTimeText(uint32_t frames_, char* out_, size_t size_) {
    const uint32_t s = frames_ / kStemRate;
    if (s >= 3600u)
        snprintf(out_, size_, "%u:%02u:%02u", static_cast<unsigned>(s / 3600u), static_cast<unsigned>((s / 60u) % 60u), static_cast<unsigned>(s % 60u));
    else
        snprintf(out_, size_, "%02u:%02u", static_cast<unsigned>(s / 60u), static_cast<unsigned>(s % 60u));
}

// The short label of stream s_ on the screen.
inline const char* stemLabel(uint8_t s_, bool dub_) {
    static const char* const l[kStemStreams] = {"L01", "L02", "L03", "L04", "L05", "L06", "L07", "L08", "L09", "L10", "LINE", "CLICK", "FX1", "FX2", "REVERB", "HISS", "MIX"};
    if ((s_ == STEM_FX1) && dub_) return "ECHO";
    return (s_ < kStemStreams) ? l[s_] : "";
}

// The I/O page's STEMS field: 10 characters, right-aligned.
STEMSMALL inline const char* stemFieldText(const StemView& v_, char* buf_) {
    switch (v_.state) {
        case STEM_PREPARE: return " PREPARING";
        case STEM_ARMED: return "     ARMED";
        case STEM_REC:
        case STEM_TAIL: {
            char t[12];
            stemTimeText(v_.frames, t, sizeof t);
            snprintf(buf_, 11, "%10.10s", t);
            return buf_;
        }
        case STEM_FLUSH:
        case STEM_FINISH: return "    SAVING";
        default: break;
    }
    static const char* const what[kStemWhatCount] = {"    PLAYED", "       ALL", "  MIX ONLY", "    CUSTOM"};
    return what[v_.what % kStemWhatCount];
}

// The STEMS page's REC field: OFF, or the take's state and time (10 characters).
STEMSMALL inline const char* stemRecText(const StemView& v_, char* buf_) {
    if ((v_.state == STEM_OFF) || (v_.state == STEM_DONE)) return "       OFF";
    return stemFieldText(v_, buf_);
}

// How a take ended, for the screen and the message.
inline const char* stemResultText(uint8_t r_) {
    switch (r_) {
        case STEM_END_FULL: return "SAVED - REACHED ITS LENGTH";
        case STEM_END_SLOW: return "SAVED UP TO WHERE THE CARD FELL BEHIND";
        case STEM_END_CARD: return "THE CARD FAILED - FILES MAY BE INCOMPLETE";
        case STEM_END_CANCEL: return "CANCELLED - NOTHING RECORDED";
        case STEM_END_RESTART: return "CUT OFF BY A RESTART - SAVED UP TO THE LAST MARK";
        case STEM_END_CPU: return "STOPPED - THE PROCESSOR WAS FULL";
        default: return "SAVED";
    }
}

#endif
