#ifndef __GROOVE_H
#define __GROOVE_H

// Groove (V1.25, backlog 78, sprint 3): the timing that is not in the stored notes.
//
//   SWING, SWING GRID   the whole song swings at play time; the stored notes do not move, so SWING can be changed live,
//                       saved and taken back. Inside every pair of grid steps (8ths or 16ths) the first step is stretched
//                       and the second compressed: the second step lands SWING % of the way through the pair (50 straight,
//                       66 about a triplet, 75 a dotted feel). The warp is monotonic, so the order of the hits is kept and
//                       the pair boundaries stay where they are. Pairs start at every bar line (a pair of 8ths is a beat,
//                       so every pair fits in a bar; the incomplete last pair of a bar that is not a whole number of pairs
//                       would stay straight). Fills' micro-hits swing too. A hit recorded while the song swings is stored straight (the inverse
//                       warp, rounded down so it is never played a second time in the same pass).
//   LOOP START, END     in bars: playback loops over these bars, the rest of the song is kept. LOOP END 0 follows the song
//                       (the default, and what a song from older firmware gets); a value past the song end is its end.
//   due window          a hit is played when its time has come and less than kGrooveCatchUp ticks have passed: the warp
//                       can put two hits on the same tick, or (with NUDGE on compressed steps, or SWING turned while it
//                       plays) put a hit behind the play position. With the exact compare of V1.24 such a hit was never
//                       matched and the layer fell silent until the loop came round; now it plays one tick later.
//   Song Position       a start from the middle sends Song Position Pointer and Continue to MIDI OUT; the position is
//                       the nearest 16th (a quantized STOP leaves the play position one tick before a boundary), and the
//                       Drumboy starts there too, so the slave and the Drumboy agree.
//   HUMANIZE            per layer, 0-100 %: each hit the sequencer plays is delayed by a random 0 to 25 ms (100 %), never
//                       early. The delay is kept shorter than the gap to the layer's next hit, so a hit is never lost
//                       (a delayed note waits in the layer's one pending slot).
//   shown tempo         in slave mode the measured tempo jitters with the source's pulses: it is smoothed (1 s) and the
//                       whole BPM moves only when the smoothed value is 0.075 BPM past the half-way point; a change of more
//                       than 1 BPM (the master's tempo was changed) is taken at once.
//
// Ticks: kGrooveBeatTicks a beat (the sequencer's kMeasureInterval). Hardware-free (02 Software/tests/test_groove.cpp).
//
// File: the GRV block after the RVX block of a song (older firmware stops before it, a song without it plays straight):
// "GRV" | 1 | swing | grid | loop start | loop end | humanize x 10 = 18 bytes.

#include <math.h>
#include <stdint.h>

#include "DspMath.h"

const uint16_t kGrooveBeatTicks = 800;

// ---- SWING -------------------------------------------------------------------------------------------------------------
const uint8_t kGrooveSwingMin = 50;  // %: straight
const uint8_t kGrooveSwingMax = 75;
const uint8_t kGrooveGridCount = 2;
const uint8_t kGrooveGrid8th = 0;
const uint8_t kGrooveGrid16th = 1;
const uint8_t kGrooveGridInit = kGrooveGrid16th;
const uint16_t kGrooveGridTicks[kGrooveGridCount] = {400, 200};  // one step of the grid
const char* const kGrooveGridName[kGrooveGridCount] = {"8TH", "16TH"};

// What the sequencer interrupt reads, published together (an IrqGuard scope): a new grid with an old offset could put
// the offset past the grid.
struct GrooveSwing {
    uint16_t grid = 200;  // ticks of a step
    uint16_t off = 0;     // how far the second step of a pair moves (0 = straight; at most half a step)
    uint16_t bar = 3200;  // ticks of a bar (pairs start at every bar line)
};

inline uint8_t grooveSwingClamp(uint8_t swing_) {
    return (swing_ < kGrooveSwingMin) ? kGrooveSwingMin : ((swing_ > kGrooveSwingMax) ? kGrooveSwingMax : swing_);
}

inline GrooveSwing grooveSwingOf(uint8_t swing_, uint8_t grid_, uint32_t barTicks_) {
    GrooveSwing s;
    s.grid = kGrooveGridTicks[(grid_ < kGrooveGridCount) ? grid_ : kGrooveGridInit];
    s.off = static_cast<uint16_t>((static_cast<uint32_t>(grooveSwingClamp(swing_) - kGrooveSwingMin) * s.grid) / kGrooveSwingMin);
    s.bar = (barTicks_ > 0) ? static_cast<uint16_t>((barTicks_ > 0xFFFFu) ? 0xFFFFu : barTicks_) : 1;
    return s;
}

// When a stored position plays under SWING.
inline uint16_t grooveSwingTick(uint16_t t_, const GrooveSwing& s_) {
    if ((s_.off == 0) || (s_.grid == 0) || (s_.off >= s_.grid)) return t_;
    const uint32_t g = s_.grid, off = s_.off, bar = s_.bar ? s_.bar : 1u;
    const uint32_t inBar = t_ % bar;
    const uint32_t r = inBar % (2u * g);
    if ((inBar - r) + 2u * g > bar) return t_;  // the incomplete last pair of a bar
    const uint32_t base = t_ - r;
    if (r <= g) return static_cast<uint16_t>(base + (r * (g + off)) / g);
    return static_cast<uint16_t>(base + g + off + ((r - g) * (g - off)) / g);
}

// The stored (straight) position of a hit played at t_ under SWING: the inverse, rounded down, so
// grooveSwingTick(grooveUnswingTick(t)) <= t.
inline uint16_t grooveUnswingTick(uint16_t t_, const GrooveSwing& s_) {
    if ((s_.off == 0) || (s_.grid == 0) || (s_.off >= s_.grid)) return t_;
    const uint32_t g = s_.grid, off = s_.off, bar = s_.bar ? s_.bar : 1u;
    const uint32_t inBar = t_ % bar;
    const uint32_t r = inBar % (2u * g);
    if ((inBar - r) + 2u * g > bar) return t_;
    const uint32_t base = t_ - r;
    if (r <= g + off) return static_cast<uint16_t>(base + (r * g) / (g + off));
    return static_cast<uint16_t>(base + g + ((r - g - off) * g) / (g - off));
}

// ---- the due window --------------------------------------------------------------------------------------------------
const uint16_t kGrooveCatchUp = 32;  // ticks: a NUDGE swap on a compressed step is at most 23, a SWING step 8

// Whether a hit due at due_ plays at play_ (both inside the song): its time has come, not long ago.
inline bool grooveDueNow(uint16_t due_, uint16_t play_) {
    return (due_ <= play_) && (static_cast<uint16_t>(play_ - due_) < kGrooveCatchUp);
}

// ---- LOOP ------------------------------------------------------------------------------------------------------------
// The loop in bars, 1-based: end_ 0 (or past the song) is the song's last bar; start_ is at least 1 and at most the end.
inline uint8_t grooveLoopEndBar(uint8_t end_, uint8_t bars_) {
    if (bars_ == 0) return 1;
    return ((end_ == 0) || (end_ > bars_)) ? bars_ : end_;
}

inline uint8_t grooveLoopStartBar(uint8_t start_, uint8_t end_, uint8_t bars_) {
    const uint8_t e = grooveLoopEndBar(end_, bars_);
    if (start_ < 1) return 1;
    return (start_ > e) ? e : start_;
}

// The loop in ticks: [start, end).
struct GrooveLoop {
    uint16_t start = 0;
    uint16_t end = 0;
};

inline GrooveLoop grooveLoopOf(uint8_t start_, uint8_t end_, uint8_t bars_, uint32_t barTicks_) {
    GrooveLoop l;
    const uint32_t s = static_cast<uint32_t>(grooveLoopStartBar(start_, end_, bars_) - 1) * barTicks_;
    const uint32_t e = static_cast<uint32_t>(grooveLoopEndBar(end_, bars_)) * barTicks_;
    l.start = static_cast<uint16_t>((s > 0xFFFFu) ? 0xFFFFu : s);
    l.end = static_cast<uint16_t>((e > 0xFFFFu) ? 0xFFFFu : e);
    return l;
}

inline bool grooveLoopIsWhole(const GrooveLoop& l_, uint32_t songTicks_) { return (l_.start == 0) && (l_.end >= songTicks_); }

// Where play starts from a stopped position: inside the loop as it is, outside it at LOOP START.
inline uint16_t grooveLoopEnter(uint16_t play_, const GrooveLoop& l_) {
    return ((play_ < l_.start) || (play_ >= l_.end)) ? l_.start : play_;
}

// Where a hit recorded at straight_ (the play position without SWING) is stored. snapped_ is its QUANTIZE point
// (quantizeSnap: the song end and past it come back as 0; the snap moves a hit at most half a grid step, and a
// grid step is never longer than the song, so a 0 for a hit in the song's second half was rounded up to its end).
// Rounded up to LOOP END or past it, the hit belongs to LOOP START, and wrapped_ is set: the pad played it just
// now, so the next pass must not play it again a moment later. Outside the loop (not while playing) as snapped_.
inline uint16_t grooveRecordPos(uint16_t straight_, uint16_t snapped_, const GrooveLoop& l_, uint32_t songTicks_, bool& wrapped_) {
    const bool pastSongEnd = (snapped_ == 0) && (straight_ > 0) && (static_cast<uint32_t>(straight_) * 2u >= songTicks_);
    wrapped_ = (straight_ < l_.end) && (pastSongEnd || (snapped_ >= l_.end));
    return wrapped_ ? l_.start : snapped_;
}

// ---- Song Position Pointer -------------------------------------------------------------------------------------------
const uint16_t kGrooveSppTicks = kGrooveBeatTicks / 4;  // MIDI counts the song position in 16ths

// Where a start from play_ begins when the position is sent: the nearest 16th, LOOP START if that is the loop's end.
inline uint16_t grooveStartTick(uint16_t play_, const GrooveLoop& l_) {
    uint32_t s = ((static_cast<uint32_t>(play_) + kGrooveSppTicks / 2) / kGrooveSppTicks) * kGrooveSppTicks;
    if ((s >= l_.end) || (s < l_.start)) s = l_.start;
    return static_cast<uint16_t>(s);
}

// The bytes that start a MIDI slave at start_ (from grooveStartTick): Start at 0, otherwise Song Position Pointer
// (14 bits of 16ths) and Continue. Returns how many.
inline uint8_t grooveStartBytes(uint16_t start_, uint8_t* out_) {
    if (start_ == 0) {
        out_[0] = 0xFA;
        return 1;
    }
    const uint32_t sixteenths = start_ / kGrooveSppTicks;
    out_[0] = 0xF2;
    out_[1] = static_cast<uint8_t>(sixteenths & 0x7F);
    out_[2] = static_cast<uint8_t>((sixteenths >> 7) & 0x7F);
    out_[3] = 0xFB;
    return 4;
}

// ---- HUMANIZE --------------------------------------------------------------------------------------------------------
const uint8_t kGrooveHumanizeMax = 100;  // %
const float kGrooveHumanizeMs = 25.0f;   // the longest delay at 100 %

// The delay of one hit in ticks: random16_ (0..65535) picks it in [0, amount% x 25 ms) at tempo_ BPM; it stays below
// gap_ (the ticks to the layer's next hit, 0 = unknown), so the hit has started before the next one comes.
inline uint16_t grooveHumanizeTicks(uint8_t amount_, uint16_t tempo_, uint16_t random16_, uint16_t gap_) {
    if ((amount_ == 0) || (tempo_ == 0)) return 0;
    if (amount_ > kGrooveHumanizeMax) amount_ = kGrooveHumanizeMax;
    // ticks per ms = tempo x 800 / 60000 = tempo / 75; the range at amount_ % in ticks = amount x tempo x 25 / 7500
    const uint32_t range = (static_cast<uint32_t>(amount_) * tempo_ * 25u) / 7500u;
    uint32_t d = (static_cast<uint32_t>(random16_) * (range + 1u)) >> 16;
    if (d > range) d = range;
    if ((gap_ > 0) && (d >= gap_)) d = gap_ - 1u;
    return static_cast<uint16_t>(d);
}

// The ticks from play_ to the next hit due at next_, in a loop that wraps from loopEnd_ to its start: a hit due before
// play_ comes after the wrap (at the earliest at the loop start).
inline uint16_t grooveGapTicks(uint16_t play_, uint16_t next_, uint16_t loopEnd_) {
    if (next_ > play_) return static_cast<uint16_t>(next_ - play_);
    return (loopEnd_ > play_) ? static_cast<uint16_t>(loopEnd_ - play_) : static_cast<uint16_t>(1);
}

// ---- the shown tempo in slave mode -----------------------------------------------------------------------------------
const float kTempoShownTauS = 1.0f;
const float kTempoShownJump = 1.0f;   // BPM: a bigger change is shown at once
const float kTempoShownHyst = 0.075f; // BPM past the half-way point before the whole BPM moves

struct TempoShown {
    float smooth = 0.0f;  // 0 = no tempo measured yet
    uint32_t lastMs = 0;
    uint8_t whole = 0;
};

inline void tempoShownReset(TempoShown& t_) {
    t_.smooth = 0.0f;
    t_.whole = 0;
}

// A measured tempo bpm_ at nowMs_: returns the whole BPM to show (and to set), within minBpm_..maxBpm_.
inline uint8_t tempoShownFeed(TempoShown& t_, float bpm_, uint32_t nowMs_, uint8_t minBpm_, uint8_t maxBpm_) {
    bpm_ = finiteOrZero(bpm_);
    if (bpm_ <= 0.0f) return t_.whole;
    const bool snap = (t_.smooth <= 0.0f) || (fabsf(bpm_ - t_.smooth) > kTempoShownJump);
    if (snap) {
        t_.smooth = bpm_;
    } else {
        const float dt = static_cast<float>(nowMs_ - t_.lastMs) * 0.001f;
        if (dt > 0.0f) t_.smooth += (bpm_ - t_.smooth) * (dt / (kTempoShownTauS + dt));
    }
    t_.lastMs = nowMs_;
    if (snap || (t_.whole == 0) || (fabsf(t_.smooth - static_cast<float>(t_.whole)) >= 0.5f + kTempoShownHyst)) {
        float r = floorf(t_.smooth + 0.5f);
        if (r < static_cast<float>(minBpm_)) r = static_cast<float>(minBpm_);
        if (r > static_cast<float>(maxBpm_)) r = static_cast<float>(maxBpm_);
        t_.whole = static_cast<uint8_t>(r);
    }
    return t_.whole;
}

// ---- GRV file block --------------------------------------------------------------------------------------------------
const uint8_t kGrooveLayers = 10;
const uint16_t kGrooveFileSize = 18;

struct GrooveSettings {
    uint8_t swing = kGrooveSwingMin;
    uint8_t grid = kGrooveGridInit;
    uint8_t loopStart = 1;
    uint8_t loopEnd = 0;  // 0: the song's last bar
    uint8_t humanize[kGrooveLayers] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
};

inline void grooveWriteBlock(const GrooveSettings& g_, uint8_t* out_) {
    out_[0] = 'G';
    out_[1] = 'R';
    out_[2] = 'V';
    out_[3] = 1;
    out_[4] = grooveSwingClamp(g_.swing);
    out_[5] = (g_.grid < kGrooveGridCount) ? g_.grid : kGrooveGridInit;
    out_[6] = (g_.loopStart >= 1) ? g_.loopStart : 1;
    out_[7] = g_.loopEnd;
    for (uint8_t i = 0; i < kGrooveLayers; i++) out_[8 + i] = (g_.humanize[i] <= kGrooveHumanizeMax) ? g_.humanize[i] : 0;
}

// True when the block is whole, recognised and in range; g_ then holds it. (LOOP START and END are checked against
// the song's length where they are used: the block can come before the song's BAR is known.)
inline bool grooveReadBlock(GrooveSettings& g_, const uint8_t* in_, uint16_t size_) {
    if ((size_ < kGrooveFileSize) || (in_[0] != 'G') || (in_[1] != 'R') || (in_[2] != 'V') || (in_[3] != 1)) return false;
    if ((in_[4] < kGrooveSwingMin) || (in_[4] > kGrooveSwingMax) || (in_[5] >= kGrooveGridCount) || (in_[6] < 1)) return false;
    if ((in_[7] != 0) && (in_[7] < in_[6])) return false;
    for (uint8_t i = 0; i < kGrooveLayers; i++) {
        if (in_[8 + i] > kGrooveHumanizeMax) return false;
    }
    g_.swing = in_[4];
    g_.grid = in_[5];
    g_.loopStart = in_[6];
    g_.loopEnd = in_[7];
    for (uint8_t i = 0; i < kGrooveLayers; i++) g_.humanize[i] = in_[8 + i];
    return true;
}

#endif
