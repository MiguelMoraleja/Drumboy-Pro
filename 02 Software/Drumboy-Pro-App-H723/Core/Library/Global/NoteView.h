// The step edit screen (NOTE page): the lane area shows one layer's beats across the full width,
// with a velocity lane and a chance lane under them, so a whole bar can be read and edited at once.
// Geometry only, hardware-free so it can be tested on a PC (see 02 Software/tests).
//
// Rows from the top: title, ruler (a tick per beat, the bar number at each bar), the beats as blocks
// (a fill is as long as it lasts), condition dots, the VELOCITY lane (bars up from a baseline) and
// the CHANCE lane. The selected beat is magenta.
#ifndef __NOTEVIEW_H
#define __NOTEVIEW_H

#include <stdint.h>

#include "Automation.h"

const uint16_t kNoteViewX = 78, kNoteViewWidth = 852;
const uint16_t kNoteViewTitleY = 137, kNoteViewRulerY = 156, kNoteViewTickY = 166, kNoteViewTickHeight = 4;
const uint16_t kNoteViewBlockY = 174, kNoteViewBlockHeight = 20, kNoteViewDotY = 198;
const uint16_t kNoteViewVelBase = 322, kNoteViewVelHeight = 100;      // bars rise from the baseline
const uint16_t kNoteViewChanceBase = 425, kNoteViewChanceHeight = 60;
const uint16_t kNoteViewBlockWidth = 8, kNoteViewBarWidth = 6;         // plain beats

// The edit cursor and the play position (V1.22): a band of their own between the condition dots (they end at 201) and the tallest velocity bar
// (222), so drawing them never touches a beat's rows. The cursor is a triangle pointing up at its grid position, the play position a thin
// yellow line over the band.
const uint16_t kNoteViewBandY = 204, kNoteViewBandHeight = 16;
const uint16_t kNoteViewCursorHeight = 10;  // the triangle's rows, from the tip down
// Half the width of the triangle's row r (0 at the tip): 1, 1, 3, 3, 5, 5, 7, 7, 9, 9 pixels wide.
inline uint16_t noteViewCursorHalfWidth(uint16_t row_) { return static_cast<uint16_t>(row_ / 2); }

// The automation lanes (V1.22, Automation.h): three thin rows, DROP, ECHO and REVERB, in the strip between the velocity lane's baseline (322)
// and the top of the chance lane (365). Each is a frame with the events of that lane for the selected layer and bank drawn as blocks.
const uint16_t kNoteViewAutoY = 327, kNoteViewAutoRowHeight = 9, kNoteViewAutoRowStep = 12;
inline uint16_t noteViewX(uint32_t interval_, uint32_t songInterval_);  // (below)
inline uint16_t noteViewAutoRowY(uint8_t lane_) { return static_cast<uint16_t>(kNoteViewAutoY + lane_ * kNoteViewAutoRowStep); }

// Draws the three rows from nothing: clears their strip, then the frames (selLane_ in selFrame_, -1 for none; the others in frame_) and the events
// in colors_[lane]. An event is at least 3 pixels wide so a short one can be seen. G has setBackColor, setForeColor, clearRect, fillRect, drawRect.
template <class G>
inline void noteViewDrawAuto(G& g, uint16_t backColor_, const AutoLaneData* lanes_, uint16_t song_, int8_t selLane_, uint16_t frame_, uint16_t selFrame_, const uint16_t* colors_) {
    g.setBackColor(backColor_);
    g.clearRect(static_cast<uint16_t>(kNoteViewX - 4), static_cast<uint16_t>(kNoteViewAutoY - 2), static_cast<uint32_t>(kNoteViewWidth + 8), static_cast<uint32_t>(3 * kNoteViewAutoRowStep));
    for (uint8_t k = 0; k < kAutoLanes; k++) {
        const uint16_t y = noteViewAutoRowY(k);
        g.setForeColor((static_cast<int8_t>(k) == selLane_) ? selFrame_ : frame_);
        g.drawRect(static_cast<uint16_t>(kNoteViewX - 1), static_cast<uint16_t>(y - 1), static_cast<uint32_t>(kNoteViewWidth + 2), static_cast<uint32_t>(kNoteViewAutoRowHeight + 2));
        g.setForeColor(colors_[k]);
        for (uint8_t i = 0; i < lanes_[k].count; i++) {
            const uint16_t x0 = noteViewX(lanes_[k].ev[i].start, song_);
            uint16_t x1 = noteViewX(lanes_[k].ev[i].end, song_);
            if (lanes_[k].ev[i].end >= song_) x1 = static_cast<uint16_t>(kNoteViewX + kNoteViewWidth);  // up to the song end
            const uint16_t w = (x1 > x0 + 3) ? static_cast<uint16_t>(x1 - x0) : static_cast<uint16_t>(3);
            g.fillRect(x0, y, w, kNoteViewAutoRowHeight);
        }
    }
}

// Draws the band: clears it, then the play position line (when playX_ >= 0) and the edit cursor's triangle (when cursorX_ >= 0), centred on
// the x of their grid point. G is the LCD (setBackColor, setForeColor, clearRect, fillRect); nothing is drawn outside the band.
template <class G>
inline void noteViewDrawBand(G& g, uint16_t backColor_, int32_t cursorX_, uint16_t cursorColor_, int32_t playX_, uint16_t playColor_) {
    g.setBackColor(backColor_);
    g.clearRect(static_cast<uint16_t>(kNoteViewX - 8), kNoteViewBandY, static_cast<uint32_t>(kNoteViewWidth + 16), kNoteViewBandHeight);
    if (playX_ >= 0) {
        g.setForeColor(playColor_);
        g.fillRect(static_cast<uint16_t>(playX_), kNoteViewBandY, 2, kNoteViewBandHeight);
    }
    if (cursorX_ >= 0) {
        g.setForeColor(cursorColor_);
        g.fillRect(static_cast<uint16_t>(cursorX_), kNoteViewBandY, 1, 4);  // a stem up from the tip to the dots' row
        for (uint16_t r = 0; r < kNoteViewCursorHeight; r++) {
            const uint16_t hw = noteViewCursorHalfWidth(r);
            g.fillRect(static_cast<uint16_t>(cursorX_ - hw), static_cast<uint16_t>(kNoteViewBandY + 4 + r), static_cast<uint32_t>(2 * hw + 1), 1);
        }
    }
}

// x of an interval (0 .. songInterval_) on the plot.
inline uint16_t noteViewX(uint32_t interval_, uint32_t songInterval_) {
    if (songInterval_ == 0) return kNoteViewX;
    if (interval_ >= songInterval_) interval_ = songInterval_ - 1;
    return static_cast<uint16_t>(kNoteViewX + (interval_ * (kNoteViewWidth - 1)) / songInterval_);
}

// Width of a beat's block: a plain beat has a fixed width, a fill lasts from start to end.
inline uint16_t noteViewBlockWidth(bool fill_, uint32_t start_, uint32_t end_, uint32_t songInterval_) {
    if (!fill_ || (songInterval_ == 0) || (end_ <= start_)) return kNoteViewBlockWidth;
    const uint32_t w = noteViewX(end_, songInterval_) - noteViewX(start_, songInterval_);
    return static_cast<uint16_t>((w < kNoteViewBlockWidth) ? kNoteViewBlockWidth : w);
}

// The x range a beat occupies in all rows (for clearing it): from its left edge to its block's end.
inline void noteViewSpan(uint16_t x_, uint16_t blockWidth_, uint16_t& from_, uint16_t& to_) {
    const uint16_t left = static_cast<uint16_t>(x_ - 2);  // the bars are centred on the block
    from_ = (left < kNoteViewX - 4) ? static_cast<uint16_t>(kNoteViewX - 4) : left;
    const uint16_t right = static_cast<uint16_t>(x_ + blockWidth_ + 1);
    to_ = (right > kNoteViewX + kNoteViewWidth + 3) ? static_cast<uint16_t>(kNoteViewX + kNoteViewWidth + 3) : right;
}

// Height of the velocity bar (1..127 -> 1..100 px) and of the chance bar (0..100 % -> 0..60 px).
inline uint16_t noteViewVelHeight(uint8_t velocity_) {
    if (velocity_ > 127) velocity_ = 127;
    if (velocity_ == 0) return 0;
    const uint16_t h = static_cast<uint16_t>((static_cast<uint32_t>(velocity_) * kNoteViewVelHeight + 63) / 127u);
    return (h == 0) ? 1 : h;
}

inline uint16_t noteViewChanceHeight(uint8_t percent_) {
    if (percent_ > 100) percent_ = 100;
    return static_cast<uint16_t>((static_cast<uint32_t>(percent_) * kNoteViewChanceHeight + 50) / 100u);
}

// The ruler: a tick at every measure (beat), longer at every bar, the bar number when there is room.
// Calls place_(x, isBar, barNumber) for each tick. Returns the number of ticks.
template <typename Place>
inline uint16_t noteViewRuler(uint32_t songInterval_, uint32_t barInterval_, uint32_t measureInterval_, Place place_) {
    if ((songInterval_ == 0) || (measureInterval_ == 0)) return 0;
    uint16_t n = 0;
    for (uint32_t at = 0; at < songInterval_; at += measureInterval_) {
        const bool bar = (barInterval_ > 0) && ((at % barInterval_) == 0);
        place_(noteViewX(at, songInterval_), bar, static_cast<uint16_t>(barInterval_ > 0 ? at / barInterval_ + 1 : 1));
        n++;
    }
    return n;
}

#endif
