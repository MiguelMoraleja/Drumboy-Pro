// The REVERB and DELAY views drawn (V1.25): what FxView.h computes, put on the lane area. Header-only and templated on the LCD like
// the other screens: the firmware draws with its Lcd (through the adapter of Controller.cpp) and a PC test draws the same code on a
// pixel buffer, checks it stays inside the lane area and writes the pictures (02 Software/tests, test_fxview).
//
// Texts use only the characters of the firmware's font (no apostrophe, no '=', no brackets of the round kind).
#ifndef __FXSCREENS_H
#define __FXSCREENS_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "FxView.h"
#include "GeneratorScreens.h"  // the colours, fonts, the lane area and gsDraw

const uint16_t kFvRed = 0xF800;

// The title (10x14) and the line under it (7x9).
template <class G>
FVSMALL inline void fvDrawHeader(G& g, const char* title_, const char* info_, bool active_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(kGsAreaX, kFvTitleY, kGsAreaW, static_cast<uint32_t>(kFvInfoY + 10 - kFvTitleY));
    g.setAlignment(GS_LEFT);
    g.setFont(GS_FONT_10x14);
    g.setForeColor(active_ ? kGsCyan : kGsGray50);
    gsDraw(g, title_, kFvTitleX, kFvTitleY);
    g.setFont(GS_FONT_07x09);
    g.setForeColor(active_ ? kGsWhite : kGsGray50);
    gsDraw(g, info_, kFvInfoX, kFvInfoY);
}

// The plot's frame and its dB labels (0 at the top, -60 at the bottom).
template <class G>
FVSMALL inline void fvDrawPlotFrame(G& g) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsGray25);
    g.drawRect(static_cast<uint16_t>(kFvPlotX - 1), static_cast<uint16_t>(kFvPlotY - 1), kFvPlotW + 2, kFvPlotH + 2);
    g.setFont(GS_FONT_05x07);
    g.setAlignment(GS_RIGHT);
    g.setForeColor(kGsGray75);
    static const char* const kName[4] = {"0", "-20", "-40", "-60"};
    for (uint8_t k = 0; k < 4; k++) {
        const uint16_t y = fvYOfDb(-20.0f * static_cast<float>(k));
        gsDraw(g, kName[k], kFvDbLabelX, static_cast<uint16_t>((k == 0) ? y : ((k == 3) ? y - 6 : y - 3)));
    }
    g.setAlignment(GS_LEFT);
}

// One column of the plot cleared, with the dB grid (-20, -40) and, on a tick column, a dotted line.
template <class G>
inline void fvPlotColumnBase(G& g, uint16_t sx_, bool tick_, uint16_t tickColor_) {
    g.setForeColor(kGsBlack);
    g.fillRect(sx_, kFvPlotY, 1, kFvPlotH);
    if (tick_) {
        g.setForeColor(tickColor_);
        for (uint16_t y = kFvPlotY; y < static_cast<uint16_t>(kFvPlotY + kFvPlotH); y += 4) g.drawPixel(sx_, y);
    }
    if (((sx_ - kFvPlotX) % 4) < 2) {
        g.setForeColor(kGsGray25);
        g.drawPixel(sx_, fvYOfDb(-20.0f));
        g.drawPixel(sx_, fvYOfDb(-40.0f));
    }
}

// The labels under the plot: from_ to to_ every step_, at columns x = value / span * (W - 1). Their row is cleared first.
template <class G>
FVSMALL inline void fvDrawScale(G& g, float span_, float step_, bool seconds_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(kGsAreaX, kFvScaleY, static_cast<uint32_t>(kFvMeterX - 16 - kGsAreaX), 8);
    g.setFont(GS_FONT_05x07);
    g.setAlignment(GS_CENTER);
    g.setForeColor(kGsGray75);
    const uint16_t n = static_cast<uint16_t>(span_ / step_ + 0.5f);
    for (uint16_t k = 0; k <= n; k++) {
        const float v = static_cast<float>(k) * step_;
        char text[8];
        fixedText(text, sizeof text, v, (seconds_ && (step_ < 1.0f)) ? 1 : 0);
        const uint16_t x = static_cast<uint16_t>(kFvPlotX + static_cast<uint16_t>(v / span_ * static_cast<float>(kFvPlotW - 1) + 0.5f));
        gsDraw(g, text, x, kFvScaleY);
    }
    g.setAlignment(GS_LEFT);
}

// The caption: what the plot shows on the left, what the meters show on the right.
template <class G>
FVSMALL inline void fvDrawCaption(G& g, const char* left_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(kGsAreaX, kFvCaptionY, kGsAreaW, 8);
    g.setFont(GS_FONT_05x07);
    g.setAlignment(GS_LEFT);
    g.setForeColor(kGsGray50);
    gsDraw(g, left_, kFvPlotX, kFvCaptionY);
    g.setAlignment(GS_RIGHT);
    gsDraw(g, "LIVE PEAKS, DBFS", static_cast<uint16_t>(kFvMeterX + kFvMeterStep + kFvMeterW), kFvCaptionY);
    g.setAlignment(GS_LEFT);
}

// ---- REVERB -----------------------------------------------------------------------------------------------------------------

inline float fvTailTickStep(float span_) { return (span_ <= 3.0f) ? 0.5f : ((span_ <= 6.0f) ? 1.0f : 2.0f); }

// A line from (column, a_) to the next column's b_ (rows), two pixels thick.
template <class G>
inline void fvColumnLine(G& g, uint16_t sx_, uint16_t a_, uint16_t b_, uint16_t color_) {
    const uint16_t top = (a_ < b_) ? a_ : b_, bottom = (a_ < b_) ? b_ : a_;
    const uint16_t last = static_cast<uint16_t>(kFvPlotY + kFvPlotH - 1);
    const uint16_t h = static_cast<uint16_t>(((bottom + 1 > last) ? last : bottom + 1) - top + 1);
    g.setForeColor(color_);
    g.fillRect(sx_, top, 1, h);
}

// Columns x0_..x1_ (0..kFvPlotW-1) of the tail plot.
template <class G>
FVSMALL inline void fvDrawTailColumns(G& g, const FvTail& t_, float span_, bool active_, uint16_t x0_, uint16_t x1_) {
    if (x1_ >= kFvPlotW) x1_ = static_cast<uint16_t>(kFvPlotW - 1);
    const float perCol = span_ / static_cast<float>(kFvPlotW - 1);
    const float tick = fvTailTickStep(span_);
    const uint16_t bottom = static_cast<uint16_t>(kFvPlotY + kFvPlotH - 1);
    const float start = t_.preSec + t_.firstSec;
    const uint16_t fill = active_ ? kGsCyanDim : kGsGray25;
    const uint16_t lowColor = active_ ? kGsCyan : kGsGray75, highColor = active_ ? kGsMagenta : kGsGray50;
    for (uint16_t x = x0_; x <= x1_; x++) {
        const uint16_t sx = static_cast<uint16_t>(kFvPlotX + x);
        const float t0 = static_cast<float>(x) * perCol, t1 = t0 + perCol;
        const float k = t0 / tick;
        const bool tickCol = (x > 0) && (static_cast<uint16_t>(k) != static_cast<uint16_t>((t0 - perCol) / tick));
        fvPlotColumnBase(g, sx, tickCol, kGsGray25);
        // the pre-delay ends here: a dotted yellow line
        if ((t_.preSec > 0.0f) && (t0 <= t_.preSec) && (t1 > t_.preSec)) {
            g.setForeColor(active_ ? kGsYellow : kGsGray50);
            for (uint16_t y = static_cast<uint16_t>(kFvPlotY + 2); y < bottom; y += 3) g.drawPixel(sx, y);
        }
        if (t1 <= start) continue;
        const float a = (t0 < start) ? start : t0;
        float lo0 = fvTailDb(t_, 0, a), lo1 = fvTailDb(t_, 0, t1);
        float hi0 = fvTailDb(t_, 1, a), hi1 = fvTailDb(t_, 1, t1);
        const bool onset = (t0 < start);  // the column where the tail starts: a line up from the bottom
        if (lo0 > -kFvRangeDb) {
            const uint16_t ya = fvYOfDb(lo0), yb = fvYOfDb(lo1);
            const uint16_t under = static_cast<uint16_t>(((ya > yb) ? ya : yb) + 2);
            if (under <= bottom) {
                g.setForeColor(fill);
                g.fillRect(sx, under, 1, static_cast<uint16_t>(bottom - under + 1));
            }
        }
        if (hi0 > -kFvRangeDb) fvColumnLine(g, sx, onset ? bottom : fvYOfDb(hi0), fvYOfDb(hi1), highColor);
        if (lo0 > -kFvRangeDb) fvColumnLine(g, sx, onset ? bottom : fvYOfDb(lo0), fvYOfDb(lo1), lowColor);
        // the SPRING's round trips: a short tick over the lows line at each one (when they are 3 columns apart or more)
        if ((t_.boingSec > 0.0f) && (t_.boingSec >= 3.0f * perCol) && (lo0 > -kFvRangeDb)) {
            const float n0 = (a - start) / t_.boingSec, n1 = (t1 - start) / t_.boingSec;
            if (static_cast<uint32_t>(n1) != static_cast<uint32_t>(n0)) {
                const uint16_t y = fvYOfDb(lo1);
                if (y >= static_cast<uint16_t>(kFvPlotY + 6)) {
                    g.setForeColor(active_ ? kGsWhite : kGsGray50);
                    g.fillRect(sx, static_cast<uint16_t>(y - 6), 1, 4);
                }
            }
        }
    }
}

// The whole REVERB view but the meters.
template <class G>
FVSMALL inline void fvDrawReverbView(G& g, const FvTail& t_, bool active_, const char* title_, const char* info_, bool spring_) {
    fvDrawHeader(g, title_, info_, active_);
    fvDrawPlotFrame(g);
    const float span = fvTailSpan(t_);
    fvDrawTailColumns(g, t_, span, active_, 0, static_cast<uint16_t>(kFvPlotW - 1));
    fvDrawScale(g, span, fvTailTickStep(span), true);
    fvDrawCaption(g, spring_ ? "SECONDS AFTER A CLICK: LOWS 250 HZ CYAN, HIGHS 4 KHZ MAGENTA, TICKS THE ROUND TRIPS OF THE SPRINGS"
                             : "SECONDS AFTER A CLICK: LOWS 250 HZ CYAN, HIGHS 4 KHZ MAGENTA, PREDELAY YELLOW");
}

// ---- DELAY ------------------------------------------------------------------------------------------------------------------

inline float fvRepeatStepPx(const FvRepeats& r_) { return static_cast<float>(kFvPlotW - 1) * r_.stepBeats / r_.spanBeats; }

inline uint16_t fvRepeatBarW(const FvRepeats& r_) {
    const float w = fvRepeatStepPx(r_) * 0.36f;
    return static_cast<uint16_t>((w < 3.0f) ? 3.0f : ((w > 20.0f) ? 20.0f : w));
}

// Columns x0_..x1_ of the repeats plot: a bar per repeat (lows), a narrower one inside it (highs), the hit at the left edge.
template <class G>
FVSMALL inline void fvDrawRepeatColumns(G& g, const FvRepeats& r_, bool active_, uint16_t x0_, uint16_t x1_) {
    if (x1_ >= kFvPlotW) x1_ = static_cast<uint16_t>(kFvPlotW - 1);
    const float step = fvRepeatStepPx(r_);
    const float perBeat = static_cast<float>(kFvPlotW - 1) / r_.spanBeats;
    const uint16_t bw = fvRepeatBarW(r_);
    const uint16_t bottom = static_cast<uint16_t>(kFvPlotY + kFvPlotH - 1);
    for (uint16_t x = x0_; x <= x1_; x++) {
        const uint16_t sx = static_cast<uint16_t>(kFvPlotX + x);
        const float beat = static_cast<float>(x) / perBeat;
        const float prev = (static_cast<float>(x) - 1.0f) / perBeat;
        const bool tickCol = (x > 0) && (static_cast<uint16_t>(beat + 1.0e-4f) != static_cast<uint16_t>(prev + 1.0e-4f));
        const bool barLine = tickCol && ((static_cast<uint16_t>(beat + 1.0e-4f) % 4) == 0);
        fvPlotColumnBase(g, sx, tickCol, barLine ? kGsGray50 : kGsGray25);
        // which repeat this column is near
        const uint16_t n = static_cast<uint16_t>(static_cast<float>(x) / step + 0.5f);
        const float d = fabsf(static_cast<float>(x) - static_cast<float>(n) * step);
        if (n == 0) {
            if ((d <= static_cast<float>(bw) * 0.5f) && (r_.dryDb > -kFvRangeDb)) {
                const uint16_t y = fvYOfDb(r_.dryDb);
                g.setForeColor(active_ ? kGsWhite : kGsGray50);
                g.fillRect(sx, y, 1, static_cast<uint16_t>(bottom - y + 1));
            }
            continue;
        }
        if ((n > r_.count) || (d > static_cast<float>(bw) * 0.5f)) continue;
        const float lo = r_.db[0][n - 1], hi = r_.db[1][n - 1];
        if (lo > -kFvRangeDb) {
            const uint16_t y = fvYOfDb(lo);
            g.setForeColor(active_ ? kGsCyan : kGsGray75);
            g.fillRect(sx, y, 1, static_cast<uint16_t>(bottom - y + 1));
        }
        if ((hi > -kFvRangeDb) && (d <= static_cast<float>(bw) * 0.25f)) {
            const uint16_t y = fvYOfDb(hi);
            g.setForeColor(active_ ? kGsMagenta : kGsGray50);
            g.fillRect(sx, y, 1, static_cast<uint16_t>(bottom - y + 1));
        }
    }
}

// The whole DELAY view but the meters.
template <class G>
FVSMALL inline void fvDrawDelayView(G& g, const FvRepeats& r_, bool active_, const char* title_, const char* info_) {
    fvDrawHeader(g, title_, info_, active_);
    fvDrawPlotFrame(g);
    fvDrawRepeatColumns(g, r_, active_, 0, static_cast<uint16_t>(kFvPlotW - 1));
    fvDrawScale(g, r_.spanBeats, (r_.spanBeats > 8.0f) ? 2.0f : 1.0f, false);
    fvDrawCaption(g, "BEATS AFTER ONE HIT: THE REPEATS, LOWS 250 HZ CYAN, HIGHS 4 KHZ MAGENTA, THE HIT ITSELF WHITE");
}

// ---- the live meters ---------------------------------------------------------------------------------------------------------

// Meter which_ (0 IN, 1 OUT): its label, the bar (green, yellow over -6 dBFS, a red cap at full scale), the hold mark and its number.
template <class G>
FVSMALL inline void fvDrawMeter(G& g, uint8_t which_, const FvMeter& m_, bool on_) {
    const uint16_t x = static_cast<uint16_t>(kFvMeterX + which_ * kFvMeterStep);
    const uint16_t bottom = static_cast<uint16_t>(kFvPlotY + kFvPlotH - 1);
    const uint16_t cx = static_cast<uint16_t>(x + kFvMeterW / 2);
    g.setBackColor(kGsBlack);
    g.setFont(GS_FONT_05x07);
    g.setAlignment(GS_CENTER);
    g.setForeColor(on_ ? kGsGray75 : kGsGray50);
    gsDraw(g, (which_ == 0) ? "IN" : "OUT", cx, kFvMeterLabelY);
    g.setForeColor(kGsGray25);
    g.drawRect(static_cast<uint16_t>(x - 1), static_cast<uint16_t>(kFvPlotY - 1), static_cast<uint32_t>(kFvMeterW + 2), static_cast<uint32_t>(kFvPlotH + 2));
    const bool lit = on_ && (m_.shownDb > -kFvRangeDb);
    const uint16_t top = lit ? fvYOfDb(m_.shownDb) : static_cast<uint16_t>(bottom + 1);
    const uint16_t y6 = fvYOfDb(-6.0f);
    if (top > kFvPlotY) {
        g.setForeColor(kGsBlack);
        g.fillRect(x, kFvPlotY, kFvMeterW, static_cast<uint16_t>(top - kFvPlotY));
    }
    if (lit) {
        if (top < y6) {
            g.setForeColor(kGsYellow);
            g.fillRect(x, top, kFvMeterW, static_cast<uint16_t>(y6 - top));
        }
        const uint16_t greenTop = (top > y6) ? top : y6;
        g.setForeColor(kGsGreen);
        g.fillRect(x, greenTop, kFvMeterW, static_cast<uint16_t>(bottom - greenTop + 1));
        if (m_.shownDb >= 0.0f) {
            g.setForeColor(kFvRed);
            g.fillRect(x, kFvPlotY, kFvMeterW, 3);
        }
    }
    // the -20 and -40 grid across the meter, as on the plot
    g.setForeColor(kGsGray50);
    g.fillRect(x, fvYOfDb(-20.0f), 3, 1);
    g.fillRect(x, fvYOfDb(-40.0f), 3, 1);
    if (on_ && (m_.holdDb > -kFvRangeDb)) {
        g.setForeColor(kGsWhite);
        g.fillRect(x, fvYOfDb(m_.holdDb), kFvMeterW, 2);
    }
    g.setForeColor(kGsBlack);
    g.fillRect(static_cast<uint16_t>(cx - 24), kFvMeterValueY, 48, 8);
    char text[12];
    if (on_) fvMeterText(m_, text, sizeof text);
    else snprintf(text, sizeof text, "OFF");
    g.setForeColor(on_ ? kGsWhite : kGsGray50);
    gsDraw(g, text, cx, kFvMeterValueY);
    g.setAlignment(GS_LEFT);
}

#endif
