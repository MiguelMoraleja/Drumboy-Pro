// Beat list editing for one bank of a layer: rebuild, move, rotate and insert beats while
// keeping each beat's fill. Kept free of hardware headers so it can be compiled and tested
// on a PC (see 02 Software/tests).
//
// A bank's active beats sit at the front of beatLibrary, sorted by start interval, with
// unique starts. Each beat ends where the next one starts; the last one ends at the song
// end. A beat with a complex fill owns one beatFillLibrary slot (fillTarget) whose micro
// hits lie between its start and end, so whenever a beat's length changes its fill is
// recomputed from its stored setting (type, pattern, time, level) instead of being cleared.
//
// Callers own concurrency: the sequencer reads the bank from an interrupt, so the firmware
// runs these functions with interrupts held off and then recomputes the play position.
#ifndef __BEATLIST_H
#define __BEATLIST_H

#include <stdint.h>
#include <stdio.h>

#include "Fill.h"
#include "Quantize.h"

const uint8_t kFillLevelRandom = 4;  // kFillLevelDataLibrary: RANDOM

// Index of the active beat starting at start_, or -1.
inline int16_t beatListFind(const Bank& bank_, uint16_t start_) {
    for (int16_t i = 0; i <= bank_.lastActiveBeatNum; i++) {
        if (bank_.beatLibrary[i].getActive() && (bank_.beatLibrary[i].getStartInterval() == start_)) return i;
    }
    return -1;
}

// Restores the bank's invariants after starts were changed or beats were added: compacts the
// active beats, sorts them by start, sets end intervals and recomputes every fill (the last
// beat's too). Beats that share a start are merged, keeping the first one found.
inline void beatListRebuild(Bank& bank_, uint16_t songInterval_) {
    // 1. Compact: active beats to the front, in their current order.
    uint8_t count = 0;
    for (uint8_t i = 0; i < kBeatLibrarySize; i++) {
        if (bank_.beatLibrary[i].getActive()) {
            if (i != count) bank_.beatLibrary[count] = bank_.beatLibrary[i];
            count++;
        }
    }
    for (uint8_t i = count; i < kBeatLibrarySize; i++) bank_.beatLibrary[i].reset();

    // 2. Stable insertion sort by start interval.
    for (uint8_t i = 1; i < count; i++) {
        Beat beat = bank_.beatLibrary[i];
        int16_t j = i - 1;
        while ((j >= 0) && (bank_.beatLibrary[j].getStartInterval() > beat.getStartInterval())) {
            bank_.beatLibrary[j + 1] = bank_.beatLibrary[j];
            j--;
        }
        bank_.beatLibrary[j + 1] = beat;
    }

    // 3. Merge duplicates: drop later beats with the same start (and free their fill slot).
    uint8_t unique = 0;
    for (uint8_t i = 0; i < count; i++) {
        if ((unique > 0) && (bank_.beatLibrary[i].getStartInterval() == bank_.beatLibrary[unique - 1].getStartInterval())) {
            uint8_t target = bank_.beatLibrary[i].getFillTarget();
            if (target != NULL_FILL_TARGET) bank_.beatFillLibrary[target].reset();
            continue;
        }
        if (i != unique) bank_.beatLibrary[unique] = bank_.beatLibrary[i];
        unique++;
    }
    for (uint8_t i = unique; i < count; i++) bank_.beatLibrary[i].reset();
    bank_.lastActiveBeatNum = static_cast<int8_t>(unique) - 1;

    // 4. End intervals and fills. The RANDOM level setting draws new levels on every
    //    recompute; keep the ones already drawn so a move or rotation only changes timing
    //    (and rotating back gives the identical bank).
    for (uint8_t i = 0; i < unique; i++) {
        Beat& beat = bank_.beatLibrary[i];
        beat.setEndInterval((i + 1 < unique) ? bank_.beatLibrary[i + 1].getStartInterval() : songInterval_);
        const uint8_t oldTarget = beat.getFillTarget();
        uint8_t levels[kBeatMicroLibrarySize];
        uint8_t oldSteps = 0;
        if ((oldTarget != NULL_FILL_TARGET) && (beat.getFillLevel() == kFillLevelRandom) && bank_.beatFillLibrary[oldTarget].getActive()) {
            oldSteps = bank_.beatFillLibrary[oldTarget].getStepSize();
            for (uint8_t k = 0; k < kBeatMicroLibrarySize; k++) levels[k] = bank_.beatFillLibrary[oldTarget].beatMicroLibrary[k].getLevel();
        }
        const uint8_t target = bank_.setBeatFill(i, beat.getFillType(), beat.getFillPattern(), beat.getFillTime(), beat.getFillLevel());
        if (oldSteps && (target == oldTarget) && (bank_.beatFillLibrary[target].getStepSize() == oldSteps)) {
            for (uint8_t k = 0; k < oldSteps && k < kBeatMicroLibrarySize; k++) bank_.beatFillLibrary[target].beatMicroLibrary[k].setLevel(levels[k]);
        }
    }
}

// Removes every beat and fill.
inline void beatListClear(Bank& bank_) {
    for (uint8_t i = 0; i < kBeatLibrarySize; i++) bank_.beatLibrary[i].reset();
    for (uint8_t i = 0; i < kBeatFillLibrarySize; i++) bank_.beatFillLibrary[i].reset();
    bank_.lastActiveBeatNum = -1;
    bank_.playBeatNum = -1;
    bank_.playBeatMicroNum = -1;
    bank_.playPassDone = false;
}

// The play pointer moves on to the next beat, on its first fill hit if it has a fill; from the last beat back
// to the first, and this pass is done (Fill.h playPassDone: the first beat waits for the loop to come round).
inline void beatListStepPlay(Bank& bank_) {
    if (bank_.lastActiveBeatNum < 0) {
        bank_.playBeatNum = -1;
        bank_.playBeatMicroNum = -1;
        return;
    }
    if ((bank_.playBeatNum >= 0) && (bank_.playBeatNum < bank_.lastActiveBeatNum)) {
        bank_.playBeatNum = static_cast<int8_t>(bank_.playBeatNum + 1);
    } else {
        bank_.playBeatNum = 0;
        bank_.playPassDone = true;
    }
    const Beat& next = bank_.beatLibrary[bank_.playBeatNum];
    bank_.playBeatMicroNum = ((next.getFillType() == 0) && (next.getFillPattern() <= 2)) ? -1 : 0;
}

// Adds a plain beat at start_ without rebuilding (call beatListRebuild afterwards; several
// beats can be added first). Returns false when start_ is outside the song, already taken,
// or the bank is full.
inline bool beatListAdd(Bank& bank_, uint16_t start_, uint16_t songInterval_) {
    if (start_ >= songInterval_) return false;
    int16_t freeSlot = -1;
    for (uint8_t i = 0; i < kBeatLibrarySize; i++) {
        const Beat& beat = bank_.beatLibrary[i];
        if (beat.getActive()) {
            if (beat.getStartInterval() == start_) return false;
        } else if (freeSlot == -1) {
            freeSlot = i;
        }
    }
    if (freeSlot == -1) return false;
    Beat& beat = bank_.beatLibrary[freeSlot];
    beat.reset();
    beat.setActive(true);
    beat.setStartInterval(start_);
    beat.setEndInterval(start_);
    if (freeSlot > bank_.lastActiveBeatNum) bank_.lastActiveBeatNum = static_cast<int8_t>(freeSlot);
    return true;
}

// Places a plain beat at start_ and rebuilds the bank (the step edit screen's cursor places notes). Returns the index of the beat that is at
// start_ afterwards: the new one (added_ is true) or the one that was already there (added_ false); -1 when start_ is outside the song or
// the bank is full. The beat before it now ends where it starts, with its fill recomputed.
inline int16_t beatListPlace(Bank& bank_, uint16_t start_, uint16_t songInterval_, bool& added_) {
    added_ = false;
    if (start_ >= songInterval_) return -1;
    const int16_t existing = beatListFind(bank_, start_);
    if (existing != -1) return existing;
    if (!beatListAdd(bank_, start_, songInterval_)) return -1;
    added_ = true;
    beatListRebuild(bank_, songInterval_);
    return beatListFind(bank_, start_);
}

// Removes beat beatNum_ (its fill slot is freed, the beat before it now lasts until the one after, with its fill recomputed). Returns the
// index to select afterwards, the beat before the removed one or else the first; -1 for an empty bank or an index that is not a beat.
inline int16_t beatListRemove(Bank& bank_, uint8_t beatNum_, uint16_t songInterval_) {
    if (static_cast<int16_t>(beatNum_) > bank_.lastActiveBeatNum) return -1;
    bank_.resetBeat(beatNum_);
    beatListRebuild(bank_, songInterval_);
    if (bank_.lastActiveBeatNum < 0) return -1;
    return (beatNum_ > 0) ? static_cast<int16_t>(beatNum_ - 1) : static_cast<int16_t>(0);
}

// Next grid position after (forward_) or before an interval, wrapping around the song.
// An interval off the grid moves to the nearest grid line in that direction.
// The grid starts at 0; when the song length isn't a multiple of the step, the last cell is
// shorter and the grid restarts at 0 after it.
// The grid is a QuantizeSpec (Quantize.h: a straight, triplet or mixed grid); a step in intervals makes the
// spec of a straight grid, which steps exactly as the plain arithmetic did.
inline uint16_t beatListStep(uint16_t interval_, bool forward_, const QuantizeSpec& grid_, uint16_t songInterval_) {
    if (forward_) {
        const uint32_t target = quantizeSpecNext(interval_, grid_);
        return (target < songInterval_) ? static_cast<uint16_t>(target) : 0;
    }
    if (interval_ == 0) return static_cast<uint16_t>(quantizeSpecPrev(songInterval_, grid_));  // the last point before the song end
    return static_cast<uint16_t>(quantizeSpecPrev(interval_, grid_));
}
inline uint16_t beatListStep(uint16_t interval_, bool forward_, uint16_t step_, uint16_t songInterval_) {
    return beatListStep(interval_, forward_, quantizeSpecOfStep(step_), songInterval_);
}

// Moves beat beatNum_ one grid step forward or back, jumping over positions taken by other
// beats and wrapping around the song end. Its fill setting is kept. Returns the beat's new
// index, or -1 if there is nowhere to go.
inline int16_t beatListMove(Bank& bank_, uint8_t beatNum_, bool forward_, const QuantizeSpec& grid_, uint16_t songInterval_) {
    if ((grid_.p3 == 0) || (static_cast<int16_t>(beatNum_) > bank_.lastActiveBeatNum)) return -1;
    Beat& beat = bank_.beatLibrary[beatNum_];
    const uint16_t start = beat.getStartInterval();
    uint16_t target = start;
    for (uint32_t tries = 0; tries <= quantizeSpecCount(grid_, songInterval_) + 1; tries++) {
        target = beatListStep(target, forward_, grid_, songInterval_);
        if (target == start) return -1;
        if (beatListFind(bank_, target) == -1) {
            beat.setStartInterval(target);
            beatListRebuild(bank_, songInterval_);
            return beatListFind(bank_, target);
        }
    }
    return -1;
}
inline int16_t beatListMove(Bank& bank_, uint8_t beatNum_, bool forward_, uint16_t step_, uint16_t songInterval_) {
    return beatListMove(bank_, beatNum_, forward_, quantizeSpecOfStep(step_), songInterval_);
}

// Shifts every beat by delta_ (positive = later), wrapping around the song end. Fills follow
// their beats. Rotating by -delta_ afterwards restores the bank exactly.
inline void beatListRotate(Bank& bank_, int32_t delta_, uint16_t songInterval_) {
    if (bank_.lastActiveBeatNum < 0) return;
    int32_t shift = delta_ % songInterval_;
    if (shift < 0) shift += songInterval_;
    for (int16_t i = 0; i <= bank_.lastActiveBeatNum; i++) {
        Beat& beat = bank_.beatLibrary[i];
        beat.setStartInterval(static_cast<uint16_t>((beat.getStartInterval() + shift) % songInterval_));
    }
    beatListRebuild(bank_, songInterval_);
}

// Inserts a plain beat on the grid in the middle of the gap after beat beatNum_ (the gap after
// the last beat runs to the first beat of the next loop). In an empty bank the beat goes at the
// song start. Returns the new beat's index, or -1 if the bank is full or the gap has no free
// grid position.
inline int16_t beatListInsertAfter(Bank& bank_, int16_t beatNum_, const QuantizeSpec& grid_, uint16_t songInterval_) {
    if ((grid_.p3 == 0) || (bank_.lastActiveBeatNum >= static_cast<int16_t>(kBeatLibrarySize) - 1)) return -1;
    uint16_t target = 0;
    if (bank_.lastActiveBeatNum >= 0) {
        if ((beatNum_ < 0) || (beatNum_ > bank_.lastActiveBeatNum)) return -1;
        const uint32_t start = bank_.beatLibrary[beatNum_].getStartInterval();
        const uint32_t end = (beatNum_ < bank_.lastActiveBeatNum) ? bank_.beatLibrary[beatNum_ + 1].getStartInterval()
                                                                  : bank_.beatLibrary[0].getStartInterval() + static_cast<uint32_t>(songInterval_);
        uint32_t mid = quantizeSpecFloor(start + (end - start) / 2, grid_);
        if (mid <= start) mid = quantizeSpecNext(start, grid_);
        if (mid >= end) return -1;
        target = static_cast<uint16_t>(mid % songInterval_);
    }
    if (!beatListAdd(bank_, target, songInterval_)) return -1;
    beatListRebuild(bank_, songInterval_);
    return beatListFind(bank_, target);
}
inline int16_t beatListInsertAfter(Bank& bank_, int16_t beatNum_, uint16_t step_, uint16_t songInterval_) {
    return beatListInsertAfter(bank_, beatNum_, quantizeSpecOfStep(step_), songInterval_);
}

// SHIFT ALL one grid step. A straight grid (a whole step in intervals) rotates every beat by that step, as
// always: shifting back restores the bank exactly, whatever the beats' positions. A triplet or a mixed grid has
// no whole step, so a rotation would drift off the grid (three steps of 1:8T of 267 are 801, not 800): when
// every beat sits on a grid point each one moves to the next (or previous) point instead, and the result is
// still reversible; a bank with a beat between the points rotates by the grid's step rounded to a whole interval.
inline int32_t beatListShift(Bank& bank_, bool forward_, const QuantizeSpec& grid_, uint16_t songInterval_, int16_t trackBeat_ = -1) {
    if ((grid_.p3 == 0) || (bank_.lastActiveBeatNum < 0)) return -1;
    const bool track = (trackBeat_ >= 0) && (trackBeat_ <= bank_.lastActiveBeatNum);
    const int32_t trackStart = track ? static_cast<int32_t>(bank_.beatLibrary[trackBeat_].getStartInterval()) : 0;
    const uint16_t whole = quantizeSpecWholeStep(grid_);
    bool onGrid = (whole == 0);
    for (int16_t i = 0; onGrid && (i <= bank_.lastActiveBeatNum); i++) {
        if (!quantizeSpecIsPoint(bank_.beatLibrary[i].getStartInterval(), grid_)) onGrid = false;
    }
    if (onGrid) {
        for (int16_t i = 0; i <= bank_.lastActiveBeatNum; i++) {
            Beat& beat = bank_.beatLibrary[i];
            beat.setStartInterval(beatListStep(beat.getStartInterval(), forward_, grid_, songInterval_));
        }
        const int32_t moved = track ? static_cast<int32_t>(beatListStep(static_cast<uint16_t>(trackStart), forward_, grid_, songInterval_)) : -1;
        beatListRebuild(bank_, songInterval_);
        return moved;
    }
    const uint16_t step = (whole != 0) ? whole : static_cast<uint16_t>((grid_.p3 + 1u) / 3u);  // the grid's step; rounded for a triplet or mixed grid
    const int32_t delta = forward_ ? static_cast<int32_t>(step) : -static_cast<int32_t>(step);
    beatListRotate(bank_, delta, songInterval_);
    return track ? (((trackStart + delta) % songInterval_) + songInterval_) % songInterval_ : -1;
}

// Writes an interval as bar.beat.16th, 1-based (e.g. "2.3.4"). Positions between 16ths add
// the remaining 64ths ("2.3.4+1"). quarter_ is the interval of one beat (kMeasureInterval).
inline void beatListPosition(uint16_t interval_, uint16_t barInterval_, uint16_t quarter_, char* out_, size_t size_) {
    const uint16_t sixteenth = quarter_ / 4;
    const uint16_t sixtyFourth = quarter_ / 16;
    const unsigned bar = interval_ / barInterval_ + 1;
    const unsigned beat = (interval_ % barInterval_) / quarter_ + 1;
    const unsigned step = (interval_ % quarter_) / sixteenth + 1;
    const unsigned rest = (interval_ % sixteenth) / sixtyFourth;
    if (rest) {
        snprintf(out_, size_, "%u.%u.%u+%u", bar, beat, step, rest);
    } else {
        snprintf(out_, size_, "%u.%u.%u", bar, beat, step);
    }
}

// Writes a signed distance as bars.beats.16ths, 0-based ("+0.1.2" = one beat and two 16ths
// later, "0.0.0" = none). Distances between 16ths add the remaining 64ths ("-0.0.1+2").
inline void beatListOffset(int32_t delta_, uint16_t barInterval_, uint16_t quarter_, char* out_, size_t size_) {
    const uint32_t d = static_cast<uint32_t>((delta_ < 0) ? -delta_ : delta_);
    const uint16_t sixteenth = quarter_ / 4;
    const uint16_t sixtyFourth = quarter_ / 16;
    const char* sign = (delta_ > 0) ? "+" : ((delta_ < 0) ? "-" : "");
    const unsigned bars = d / barInterval_;
    const unsigned beats = (d % barInterval_) / quarter_;
    const unsigned steps = (d % quarter_) / sixteenth;
    const unsigned rest = (d % sixteenth) / sixtyFourth;
    if (rest) {
        snprintf(out_, size_, "%s%u.%u.%u+%u", sign, bars, beats, steps, rest);
    } else {
        snprintf(out_, size_, "%s%u.%u.%u", sign, bars, beats, steps);
    }
}

// Wraps a shift around the song into the range -song/2 < shift <= song/2, so the shown
// distance is the short way round.
inline int32_t beatListWrapShift(int32_t shift_, uint16_t songInterval_) {
    int32_t s = shift_ % songInterval_;
    if (s < 0) s += songInterval_;
    if (s > songInterval_ / 2) s -= songInterval_;
    return s;
}

#endif
