// The STEMS screen (V1.26, backlog 79): what StemRecorder.h holds, put on the lane area of the STEMS page (the I/O key
// tapped again) and under the I/O page's STEMS field: what the next take records and needs, every stream with its level
// meter while a take runs, the take's time and buffer, how the last one ended.
// Header-only and templated on the LCD like the other screens (test: 02 Software/tests, test_stemrecorder).
// Texts use only the characters of the firmware's font.
#ifndef __STEMSCREENS_H
#define __STEMSCREENS_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "GeneratorScreens.h"  // the colours, fonts, the lane area and gsDraw
#include "StemRecorder.h"

const uint16_t kStemRed = 0xF800;
const uint16_t kStemLeftX = 30;
const uint16_t kStemTitleY = 138, kStemLine1Y = 162, kStemLine2Y = 180;
// the streams: two columns, L01 to L09 on the left, L10 to MIX on the right
const uint16_t kStemGridY = 204, kStemRowH = 19, kStemRows = 9;
const uint16_t kStemColX[2] = {30, 485};
const uint16_t kStemMeterDx = 116, kStemMeterW = 260, kStemMeterH = 7, kStemNumDx = 384;
const uint16_t kStemTakeY = 376, kStemBarX = 30, kStemBarY = 390, kStemBarW = 870, kStemBarH = 6;
const uint16_t kStemLastY = 401, kStemHelpY = 418, kStemHelp2Y = 429;

inline bool stemRunning(uint8_t s_) { return (s_ != STEM_OFF) && (s_ != STEM_DONE); }

// The title and the state (right).
template <class G>
STEMSMALL inline void stemDrawTitle(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(24, kStemTitleY, 902, 20);
    g.setAlignment(GS_LEFT);
    g.setFont(GS_FONT_10x14);
    g.setForeColor(kGsWhite);
    gsDraw(g, "STEMS", kStemLeftX, kStemTitleY);
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_RIGHT);
    const char* state = v_.page ? "READY - TURN REC TO RECORD" : "READY - TAP I/O AGAIN FOR THE STEMS PAGE";
    uint16_t color = kGsGray50;
    switch (v_.state) {
        case STEM_PREPARE: state = v_.note ? v_.note : "MAKING THE FILES", color = kGsYellow; break;
        case STEM_ARMED: state = "ARMED - STARTS ON THE NEXT BAR WITH THE SONG PLAYING", color = kGsYellow; break;
        case STEM_REC: state = "RECORDING - LEAVE THE CARD IN", color = kStemRed; break;
        case STEM_TAIL: state = "RECORDING THE TAIL", color = kStemRed; break;
        case STEM_FLUSH:
        case STEM_FINISH: state = "SAVING - LEAVE THE CARD IN", color = kGsYellow; break;
        default: break;
    }
    if (v_.note && !stemRunning(v_.state)) state = v_.note, color = kStemRed;
    g.setForeColor(color);
    gsDraw(g, state, kGsRightEdge, static_cast<uint16_t>(kStemTitleY + 3));
    g.setAlignment(GS_LEFT);
}

// What the take records and what it needs from the card.
template <class G>
STEMSMALL inline void stemDrawPlan(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(24, kStemLine1Y, 902, static_cast<uint32_t>(kStemLine2Y + 12 - kStemLine1Y));
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[112], a[16], b[16];
    const uint8_t n = stemCount(v_.mask);
    const unsigned minutes = (v_.maxMinutes > 0) ? static_cast<unsigned>(v_.maxMinutes) : kStemLengthMinutes[v_.length % kStemLengthCount];
    snprintf(t, sizeof t, "WHAT: %s   %u FILES   UP TO %u MIN   32-BIT FLOAT WAV, STEREO, 44.1 KHZ", kStemWhatName[v_.what % kStemWhatCount], static_cast<unsigned>(n),
             minutes);
    g.setForeColor(kGsWhite);
    gsDraw(g, t, kStemLeftX, kStemLine1Y);
    const uint32_t need = stemRate100(v_.mask);
    snprintf(a, sizeof a, "%u.%u", static_cast<unsigned>(need / 100u), static_cast<unsigned>((need % 100u) / 10u));
    // what the card wrote in the take (while it had data) once it wrote some, else what it wrote in the SD TEST
    const uint32_t rate = v_.takeRate100 ? v_.takeRate100 : v_.cardRate100;
    if (rate > 0) {
        snprintf(b, sizeof b, "%u.%u", static_cast<unsigned>(rate / 100u), static_cast<unsigned>((rate % 100u) / 10u));
        if (v_.takeRate100)
            snprintf(t, sizeof t, "NEEDS %s MB/S - THE CARD WROTE %s MB/S IN THE TAKE, ITS LONGEST WRITE %u MS", a, b, static_cast<unsigned>(v_.takeLongestMs));
        else
            snprintf(t, sizeof t, "NEEDS %s MB/S - THE CARD WROTE %s MB/S IN THE SD TEST", a, b);
        g.setForeColor((rate * 4u >= need * 5u) ? kGsGreen : ((rate >= need) ? kGsYellow : kStemRed));
    } else {
        snprintf(t, sizeof t, "NEEDS %s MB/S - RUN THE SD TEST TO SEE WHAT THE CARD WRITES", a);
        g.setForeColor(kGsGray75);
    }
    gsDraw(g, t, kStemLeftX, kStemLine2Y);
}

// Where stream s_ sits: its column's left edge and its row's top.
inline uint16_t stemCellX(uint8_t s_) { return kStemColX[(s_ < kStemRows) ? 0 : 1]; }
inline uint16_t stemCellY(uint8_t s_) { return static_cast<uint16_t>(kStemGridY + ((s_ < kStemRows) ? s_ : (s_ - kStemRows)) * kStemRowH); }

// A stream's meter and the loudest of its take: the bar green, yellow over -6 dBFS, red from 0 dBFS (the float file keeps
// it, the number turns red so a layer to turn down shows). Drawn over itself four times a second.
template <class G>
STEMSMALL inline void stemDrawMeter(G& g, const StemView& v_, uint8_t s_) {
    const uint16_t x = static_cast<uint16_t>(stemCellX(s_) + kStemMeterDx), y = static_cast<uint16_t>(stemCellY(s_) + 1);
    const bool on = (v_.mask >> s_) & 1u;
    const uint16_t w = on ? stemMeterWidth(v_.meterDb[s_], kStemMeterW) : 0;
    const float db = v_.meterDb[s_];
    if (w > 0) {
        g.setForeColor((db >= 0.0f) ? kStemRed : ((db >= -6.0f) ? kGsYellow : kGsGreen));
        g.fillRect(x, y, w, kStemMeterH);
    }
    if (w < kStemMeterW) {
        g.setForeColor(on ? kGsGray25 : kGsBlack);
        g.fillRect(static_cast<uint16_t>(x + w), y, static_cast<uint32_t>(kStemMeterW - w), kStemMeterH);
    }
    char t[8] = "    ";
    const float top = v_.topDb[s_];
    if (on) {
        if (top < kStemMeterFloorDb) {
            snprintf(t, sizeof t, " ---");
        } else {
            const int r = static_cast<int>((top >= 0.0f) ? (top + 0.5f) : (top - 0.5f));
            snprintf(t, sizeof t, "%+4d", (r < -99) ? -99 : ((r > 99) ? 99 : r));
        }
    }
    g.setBackColor(kGsBlack);
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    g.setForeColor((on && (top > 0.0f)) ? kStemRed : kGsGray75);
    gsDraw(g, t, static_cast<uint16_t>(stemCellX(s_) + kStemNumDx), stemCellY(s_));
}

// A stream's row: its name (white if the take records it, dim if not), the frame of the STREAM field's cursor, its meter.
template <class G>
STEMSMALL inline void stemDrawCell(G& g, const StemView& v_, uint8_t s_) {
    const uint16_t x = stemCellX(s_), y = stemCellY(s_);
    const bool on = (v_.mask >> s_) & 1u;
    g.setForeColor((v_.page && (v_.cursor == s_)) ? kGsGray75 : kGsBlack);
    g.drawRect(static_cast<uint16_t>(x - 6), static_cast<uint16_t>(y - 4), 434, 17);
    char t[16];
    if (s_ < kStemLayers)
        snprintf(t, sizeof t, "%-3s %-8.8s", stemLabel(s_, v_.dub), v_.names[s_]);
    else
        snprintf(t, sizeof t, "%-12s", stemLabel(s_, v_.dub));
    g.setBackColor(kGsBlack);
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    g.setForeColor(on ? kGsWhite : kGsGray25);
    gsDraw(g, t, x, y);
    stemDrawMeter(g, v_, s_);
}

template <class G>
STEMSMALL inline void stemDrawGrid(G& g, const StemView& v_) {
    for (uint8_t s = 0; s < kStemStreams; s++) stemDrawCell(g, v_, s);
}

template <class G>
STEMSMALL inline void stemDrawMeters(G& g, const StemView& v_) {
    for (uint8_t s = 0; s < kStemStreams; s++) stemDrawMeter(g, v_, s);
}

// The take: folder, time, buffer. Drawn over itself (fixed widths), four times a second while it runs.
template <class G>
STEMSMALL inline void stemDrawTake(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[96], time[16];
    stemTimeText(v_.frames, time, sizeof time);
    if (stemRunning(v_.state) && v_.dir[0]) {
        snprintf(t, sizeof t, "TAKE %-16s %9s    BUFFER %3u%%", v_.dir, time, static_cast<unsigned>(v_.fill));
        g.setForeColor((v_.state == STEM_REC) || (v_.state == STEM_TAIL) ? kGsWhite : kGsGray75);
    } else {
        snprintf(t, sizeof t, "%-50s", "NO TAKE RUNNING");
        g.setForeColor(kGsGray50);
    }
    gsDraw(g, t, kStemLeftX, kStemTakeY);
    // the buffer: how far the card is behind (green, yellow from 50 %, red from 80 %)
    const uint32_t w = (stemRunning(v_.state) ? v_.fill : 0u) * kStemBarW / 100u;
    g.setForeColor(kGsGray25);
    g.fillRect(kStemBarX, kStemBarY, kStemBarW, kStemBarH);
    if (w > 0) {
        g.setForeColor((v_.fill >= 80) ? kStemRed : ((v_.fill >= 50) ? kGsYellow : kGsGreen));
        g.fillRect(kStemBarX, kStemBarY, w, kStemBarH);
    }
}

// The last take, and how to use the page.
template <class G>
STEMSMALL inline void stemDrawFoot(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(24, kStemLastY, 902, static_cast<uint32_t>(kStemHelp2Y + 8 - kStemLastY));
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[112], time[16];
    if (v_.hasLast) {
        stemTimeText(v_.lastFrames, time, sizeof time);
        snprintf(t, sizeof t, "LAST: STEMS/%s - %u FILES, %s", v_.dir, static_cast<unsigned>(v_.lastFiles), time);
        g.setForeColor(kGsWhite);
        gsDraw(g, t, kStemLeftX, kStemLastY);
        g.setAlignment(GS_RIGHT);
        g.setForeColor(((v_.result == STEM_END_STOP) || (v_.result == STEM_END_FULL)) ? kGsGreen : ((v_.result == STEM_END_CANCEL) ? kGsGray75 : kStemRed));
        gsDraw(g, stemResultText(v_.result), kGsRightEdge, kStemLastY);
        g.setAlignment(GS_LEFT);
    }
    g.setFont(GS_FONT_05x07);
    g.setForeColor(kGsGray75);
    if (v_.page) {
        gsDraw(g, "REC: RECORD, ADD CONFIRMS, OR STOP - A TAKE STARTS AND ENDS ON A BAR, A STOPPED SONG RECORDS ITS TAIL.", kStemLeftX, kStemHelpY);
        gsDraw(g, "CUSTOM: STREAM AND IN CHOOSE, OR A PAD PUTS ITS LAYER IN OR OUT. LAYERS + RETURNS MAKE THE MIX BEFORE THE LIMITER.", kStemLeftX, kStemHelp2Y);
    } else {
        gsDraw(g, "TURN STEMS OR TAP THE I/O KEY AGAIN: THE STEMS PAGE - REC, WHAT, LENGTH, THE STREAMS OF CUSTOM.", kStemLeftX, kStemHelpY);
        gsDraw(g, "EACH LAYER WITH ITS EQ AND FILTERS, EACH EFFECT RETURN: TOGETHER THE MIX BEFORE VOLUME, OUT TONE AND LIMITER.", kStemLeftX, kStemHelp2Y);
    }
}

template <class G>
STEMSMALL inline void stemDraw(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.clearRect(kGsAreaX, kGsAreaY, kGsAreaW, kGsAreaH);
    stemDrawTitle(g, v_);
    stemDrawPlan(g, v_);
    stemDrawGrid(g, v_);
    stemDrawTake(g, v_);
    stemDrawFoot(g, v_);
}

#endif
