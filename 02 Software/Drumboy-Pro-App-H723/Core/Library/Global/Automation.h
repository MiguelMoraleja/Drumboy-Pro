// Automation of the DUB gestures (V1.22, backlog 75 step 2): DROP (the layer's own notes are held back, the sounds already ringing and
// the tails in the echo and the reverb run on: what MUTE does), ECHO THROW and REVERB THROW (the layer's echo or reverb send is opened
// fully: what the S and R buttons of the controller do while held). Each lane of each layer in each song part (bank) holds a few events,
// [start, end) in intervals of the song, drawn on the step edit screen, recorded live while REC runs and played by the sequencer's tick.
//
// Hardware-free so it can be tested on a PC (02 Software/tests, test_automation). Nothing here knows the LCD, the sequencer or the SD
// card: the Controller owns an AutoSet, applies autoActive() at each tick, feeds the recorder and writes the file block.
#ifndef __AUTOMATION_H
#define __AUTOMATION_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "Quantize.h"

// The functions that loop over events or over every lane are kept out of line: the firmware build (-Ofast) unrolled and inlined them into every
// caller, 19 KB of flash for what is a few hundred bytes of code.
#if defined(__GNUC__)
#define AUTO_NOINLINE __attribute__((noinline))
#define AUTO_ROLLED _Pragma("GCC unroll 1")  // the next loop stays a loop
#else
#define AUTO_NOINLINE
#define AUTO_ROLLED
#endif

enum AutoLane : uint8_t { AUTO_DROP = 0, AUTO_ECHO = 1, AUTO_VERB = 2 };
const uint8_t kAutoLanes = 3;
const uint8_t kAutoLayers = 10;
const uint8_t kAutoBanks = 5;
const uint8_t kAutoMaxEvents = 8;  // per lane, layer and bank

// One event: from start_ (included) to end_ (not included). start_ < end_ <= the song's length; an event never runs over the song end (a take
// that does is cut there and goes on at the start, see the recorder).
struct AutoEvent {
    uint16_t start;
    uint16_t end;
};

// The events of one lane, sorted by start, none touching another (touching events are one).
struct AutoLaneData {
    uint8_t count;
    AutoEvent ev[kAutoMaxEvents];
};

// Every lane of every layer in every bank (about 5 KB).
struct AutoSet {
    AutoLaneData lane[kAutoLayers][kAutoBanks][kAutoLanes];
};

inline void autoClearLane(AutoLaneData& l_) { l_.count = 0; }

AUTO_NOINLINE inline void autoClearAll(AutoSet& s_) {
    memset(&s_, 0, sizeof s_);
}

// The index of the event that covers the point at_, or -1.
AUTO_NOINLINE inline int8_t autoFind(const AutoLaneData& l_, uint16_t at_) {
    if (l_.count == 0) return -1;  // (nearly every lane, at every tick)
    for (uint8_t i = 0; i < l_.count; i++) {
        if ((at_ >= l_.ev[i].start) && (at_ < l_.ev[i].end)) return static_cast<int8_t>(i);
    }
    return -1;
}

// True while the point is inside an event: what the sequencer asks at every tick.
inline bool autoActive(const AutoLaneData& l_, uint16_t at_) { return autoFind(l_, at_) >= 0; }

// Adds [start_, end_) (end cut at song_). Events it overlaps or touches become one with it. False, with the lane untouched, when the span is
// empty or outside the song or when the lane would hold more than kAutoMaxEvents events.
AUTO_NOINLINE inline bool autoAdd(AutoLaneData& l_, uint16_t start_, uint16_t end_, uint16_t song_) {
    if (end_ > song_) end_ = song_;
    if ((start_ >= end_) || (start_ >= song_)) return false;
    AutoEvent merged[kAutoMaxEvents + 1];
    uint8_t n = 0;
    bool placed = false;
    AutoEvent now = {start_, end_};
    for (uint8_t i = 0; i < l_.count; i++) {
        const AutoEvent e = l_.ev[i];
        if (e.end < now.start) {  // wholly before, with a gap
            merged[n++] = e;
        } else if (e.start > now.end) {  // wholly after, with a gap
            if (!placed) {
                merged[n++] = now;
                placed = true;
            }
            merged[n++] = e;
        } else {  // overlaps or touches: one event
            if (e.start < now.start) now.start = e.start;
            if (e.end > now.end) now.end = e.end;
        }
    }
    if (!placed) merged[n++] = now;
    if (n > kAutoMaxEvents) return false;
    l_.count = n;
    for (uint8_t i = 0; i < n; i++) l_.ev[i] = merged[i];
    return true;
}

// Removes the event that covers at_. False when there is none.
AUTO_NOINLINE inline bool autoRemoveAt(AutoLaneData& l_, uint16_t at_) {
    const int8_t i = autoFind(l_, at_);
    if (i < 0) return false;
    for (uint8_t k = static_cast<uint8_t>(i); k + 1 < l_.count; k++) l_.ev[k] = l_.ev[k + 1];
    l_.count--;
    return true;
}

// Moves the end of event i_ to newEnd_ (cut at song_): a longer event takes over those that it now reaches. False when i_ is not an event or
// newEnd_ would leave it empty.
AUTO_NOINLINE inline bool autoSetEnd(AutoLaneData& l_, int8_t i_, uint16_t newEnd_, uint16_t song_) {
    if ((i_ < 0) || (i_ >= l_.count)) return false;
    if (newEnd_ > song_) newEnd_ = song_;
    const uint16_t start = l_.ev[i_].start;
    if (newEnd_ <= start) return false;
    AutoLaneData copy = l_;
    copy.count = static_cast<uint8_t>(l_.count - 1);  // the event out of the list, then put back with its new end
    for (uint8_t k = static_cast<uint8_t>(i_); k < copy.count; k++) copy.ev[k] = l_.ev[k + 1];
    if (!autoAdd(copy, start, newEnd_, song_)) return false;
    l_ = copy;
    return true;
}

AUTO_NOINLINE inline uint16_t autoCountAll(const AutoSet& s_) {
    uint16_t n = 0;
    AUTO_ROLLED
    for (uint8_t l = 0; l < kAutoLayers; l++) {
        AUTO_ROLLED
        for (uint8_t b = 0; b < kAutoBanks; b++) {
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) n = static_cast<uint16_t>(n + s_.lane[l][b][k].count);
        }
    }
    return n;
}

// --- The file block "AUT" (songs, after the LPW block) ---------------------------------------------------------
// "AUT", a version byte (1); then for every layer and bank a mask byte (bit k: lane k has events) and for each lane in the mask a count (1 to
// 8) and the events, start and end as two bytes each, little endian. Empty lanes cost nothing, so a song without automation has a block of
// 54 bytes. It is written and read through a callback, so neither side needs a buffer for all of it.
const uint8_t kAutoBlockVersion = 1;
const uint16_t kAutoBlockHeader = 4;

inline uint32_t autoBlockBytes(const AutoSet& s_) {
    uint32_t n = kAutoBlockHeader;
    AUTO_ROLLED
    for (uint8_t l = 0; l < kAutoLayers; l++) {
        AUTO_ROLLED
        for (uint8_t b = 0; b < kAutoBanks; b++) {
            n++;
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                if (s_.lane[l][b][k].count) n += 1u + 4u * s_.lane[l][b][k].count;
            }
        }
    }
    return n;
}

// Writes the block in small pieces through sink_(ctx_, data, size).
typedef void (*AutoSink)(void* ctx_, const uint8_t* data_, size_t size_);
AUTO_NOINLINE inline void autoWriteBlock(const AutoSet& s_, AutoSink sink_, void* ctx_) {
    const uint8_t head[kAutoBlockHeader] = {'A', 'U', 'T', kAutoBlockVersion};
    sink_(ctx_, head, sizeof head);
    AUTO_ROLLED
    for (uint8_t l = 0; l < kAutoLayers; l++) {
        AUTO_ROLLED
        for (uint8_t b = 0; b < kAutoBanks; b++) {
            uint8_t mask = 0;
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                if (s_.lane[l][b][k].count) mask = static_cast<uint8_t>(mask | (1u << k));
            }
            sink_(ctx_, &mask, 1);
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                const AutoLaneData& lane = s_.lane[l][b][k];
                if (!lane.count) continue;
                uint8_t piece[1 + 4 * kAutoMaxEvents];
                uint8_t n = 0;
                piece[n++] = lane.count;
                AUTO_ROLLED
                for (uint8_t i = 0; i < lane.count; i++) {
                    piece[n++] = static_cast<uint8_t>(lane.ev[i].start & 0xFF);
                    piece[n++] = static_cast<uint8_t>(lane.ev[i].start >> 8);
                    piece[n++] = static_cast<uint8_t>(lane.ev[i].end & 0xFF);
                    piece[n++] = static_cast<uint8_t>(lane.ev[i].end >> 8);
                }
                sink_(ctx_, piece, n);
            }
        }
    }
}

// Reads the block through source_(ctx_, data, size), which returns false when it cannot give that many bytes. True when the block was whole and
// valid: then s_ holds it. On any fault (wrong marker or version, a mask or count out of range, events out of order, touching or empty, a short
// read) s_ is left empty: a song with a damaged block plays without automation. s_ is filled as the bytes come (a second copy would take 5 KB of
// the stack), so the caller must keep the sequencer's tick away from it meanwhile.
typedef bool (*AutoSource)(void* ctx_, uint8_t* data_, size_t size_);
AUTO_NOINLINE inline bool autoReadBlock(AutoSet& s_, AutoSource source_, void* ctx_) {
    autoClearAll(s_);
    uint8_t head[kAutoBlockHeader];
    bool ok = source_(ctx_, head, sizeof head) && (head[0] == 'A') && (head[1] == 'U') && (head[2] == 'T') && (head[3] == kAutoBlockVersion);
    AUTO_ROLLED
    for (uint8_t l = 0; ok && (l < kAutoLayers); l++) {
        AUTO_ROLLED
        for (uint8_t b = 0; ok && (b < kAutoBanks); b++) {
            uint8_t mask = 0;
            if (!source_(ctx_, &mask, 1) || (mask > ((1u << kAutoLanes) - 1u))) {
                ok = false;
                break;
            }
            AUTO_ROLLED
            for (uint8_t k = 0; ok && (k < kAutoLanes); k++) {
                if (!(mask & (1u << k))) continue;
                uint8_t count = 0;
                if (!source_(ctx_, &count, 1) || (count < 1) || (count > kAutoMaxEvents)) {
                    ok = false;
                    break;
                }
                uint8_t raw[4 * kAutoMaxEvents];
                if (!source_(ctx_, raw, static_cast<size_t>(4u * count))) {
                    ok = false;
                    break;
                }
                AutoLaneData& lane = s_.lane[l][b][k];
                lane.count = count;
                AUTO_ROLLED
                for (uint8_t i = 0; i < count; i++) {
                    lane.ev[i].start = static_cast<uint16_t>(raw[4 * i] | (raw[4 * i + 1] << 8));
                    lane.ev[i].end = static_cast<uint16_t>(raw[4 * i + 2] | (raw[4 * i + 3] << 8));
                    if (lane.ev[i].start >= lane.ev[i].end) ok = false;
                    if ((i > 0) && (lane.ev[i].start <= lane.ev[i - 1].end)) ok = false;  // sorted, with a gap between events
                }
            }
        }
    }
    if (!ok) autoClearAll(s_);
    return ok;
}

// The span a recorded gesture becomes: both ends snapped to the QUANTIZE grid (at the grid's strength) and kept inside the song. Unlike a
// recorded note, an end never wraps to the start (quantizeSnap does): a gesture released just before the song end ends AT it, and one pressed
// just before it is the last point of the grid, so [3150, 3200) of a song of 3200 is [3000, 3200) at 1:16 and not the whole song. A take shorter
// than a point lasts one point. Always start < end <= song_ afterwards. False only for a song of length 0.
AUTO_NOINLINE inline bool autoSnapSpan(uint16_t start_, uint16_t end_, uint16_t song_, uint8_t grid_, uint8_t strength_, uint16_t& outStart_, uint16_t& outEnd_) {
    if (song_ == 0) return false;
    const QuantizeSpec spec = quantizeSpec(grid_);
    const struct {
        uint8_t grid, strength;
        uint16_t song;
        uint32_t snap(uint16_t x_) const {
            int32_t v = static_cast<int32_t>(quantizeNearest(x_, grid));
            if (strength < 100) {
                const int32_t delta = v - static_cast<int32_t>(x_);
                v = static_cast<int32_t>(x_) + (delta * static_cast<int32_t>(strength) + ((delta >= 0) ? 50 : -50)) / 100;
            }
            return (v < 0) ? 0u : ((static_cast<uint32_t>(v) > song) ? song : static_cast<uint32_t>(v));
        }
    } snapper = {grid_, strength_, song_};
    uint32_t s = snapper.snap(start_);
    uint32_t e = (end_ >= song_) ? song_ : snapper.snap(end_);
    if (s >= song_) s = quantizeSpecPrev(song_, spec);  // pressed after the last point: that point
    if (e <= s) {
        e = quantizeSpecNext(s, spec);
        if ((e <= s) || (e > song_)) e = song_;
    }
    if (s >= e) return false;
    outStart_ = static_cast<uint16_t>(s);
    outEnd_ = static_cast<uint16_t>(e);
    return true;
}

// --- Recording: the gestures of a performance become events ----------------------------------------------------
// press(layer, lane, at, bank) opens an event, release(layer, lane, at) closes it. Whatever the performer holds when the song loops is cut at
// the song end and goes on from its start in the bank then playing; when the song stops, what is held ends at the last point seen. An event
// is handed to emit_(layer, bank, lane, start, end) with start < end; the Controller snaps it to the grid and adds it.
struct AutoRecorder {
    bool open[kAutoLayers][kAutoLanes];
    uint16_t start[kAutoLayers][kAutoLanes];
    uint8_t bank[kAutoLayers][kAutoLanes];
    uint16_t last;  // the last point of the song that was seen
};

inline void autoRecReset(AutoRecorder& r_) { memset(&r_, 0, sizeof r_); }

inline void autoRecPress(AutoRecorder& r_, uint8_t layer_, uint8_t lane_, uint16_t at_, uint8_t bank_) {
    if ((layer_ >= kAutoLayers) || (lane_ >= kAutoLanes) || r_.open[layer_][lane_]) return;
    r_.open[layer_][lane_] = true;
    r_.start[layer_][lane_] = at_;
    r_.bank[layer_][lane_] = bank_;
    if (at_ > r_.last) r_.last = at_;
}

template <class Emit>
inline void autoRecRelease(AutoRecorder& r_, uint8_t layer_, uint8_t lane_, uint16_t at_, Emit&& emit_) {
    if ((layer_ >= kAutoLayers) || (lane_ >= kAutoLanes) || !r_.open[layer_][lane_]) return;
    r_.open[layer_][lane_] = false;
    if (at_ > r_.start[layer_][lane_]) emit_(layer_, r_.bank[layer_][lane_], lane_, r_.start[layer_][lane_], at_);
    r_.last = at_;
}

// Called regularly with the song position. When the position went back (the song looped) every open event is cut at song_ and opened again at 0
// in bankNow; when the song is not playing every open event is closed at the last point seen.
template <class Emit>
inline void autoRecTick(AutoRecorder& r_, uint16_t at_, uint16_t song_, uint8_t bankNow_, bool playing_, Emit&& emit_) {
    if (!playing_) {
        AUTO_ROLLED
        for (uint8_t l = 0; l < kAutoLayers; l++) {
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                if (r_.open[l][k]) autoRecRelease(r_, l, k, r_.last, emit_);
            }
        }
        r_.last = 0;
        return;
    }
    if (at_ < r_.last) {  // looped
        AUTO_ROLLED
        for (uint8_t l = 0; l < kAutoLayers; l++) {
            AUTO_ROLLED
            for (uint8_t k = 0; k < kAutoLanes; k++) {
                if (!r_.open[l][k]) continue;
                if (song_ > r_.start[l][k]) emit_(l, r_.bank[l][k], k, r_.start[l][k], song_);
                r_.start[l][k] = 0;
                r_.bank[l][k] = bankNow_;
            }
        }
    }
    r_.last = at_;
}

#endif
