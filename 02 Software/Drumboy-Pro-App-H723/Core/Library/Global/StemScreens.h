// The STEMS screen (V1.26, backlog 79): what StemRecorder.h holds, put on the lane area of the I/O page while its STEMS
// field is selected: what the next take records and needs, the take while it runs, how the last one ended.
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
const uint16_t kStemTitleY = 138, kStemLine1Y = 164, kStemLine2Y = 182, kStemLine3Y = 200;
const uint16_t kStemChipsY = 226, kStemChipW = 52, kStemChipH = 18;
const uint16_t kStemTakeY = 262, kStemBarX = 30, kStemBarY = 284, kStemBarW = 870, kStemBarH = 8;
const uint16_t kStemLastY = 306, kStemHelpY = 386, kStemHelp2Y = 400, kStemHelp3Y = 414;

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
    const char* state = "READY - HOLD ADD AND TURN STEMS TO RECORD";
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
    g.fillRect(24, kStemLine1Y, 902, static_cast<uint32_t>(kStemChipsY + kStemChipH + 4 - kStemLine1Y));
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[96], a[16], b[16];
    const uint8_t n = stemCount(v_.mask);
    if (v_.maxMinutes > 0)
        snprintf(t, sizeof t, "WHAT: %s   %u FILES   UP TO %u MIN", kStemWhatName[v_.what % kStemWhatCount], static_cast<unsigned>(n), static_cast<unsigned>(v_.maxMinutes));
    else
        snprintf(t, sizeof t, "WHAT: %s   %u FILES", kStemWhatName[v_.what % kStemWhatCount], static_cast<unsigned>(n));
    g.setForeColor(kGsWhite);
    gsDraw(g, t, kStemLeftX, kStemLine1Y);
    const uint32_t need = stemRate100(v_.mask);
    snprintf(a, sizeof a, "%u.%u", static_cast<unsigned>(need / 100u), static_cast<unsigned>((need % 100u) / 10u));
    if (v_.cardRate100 > 0) {
        snprintf(b, sizeof b, "%u.%u", static_cast<unsigned>(v_.cardRate100 / 100u), static_cast<unsigned>((v_.cardRate100 % 100u) / 10u));
        snprintf(t, sizeof t, "NEEDS %s MB/S - THE CARD WROTE %s MB/S IN THE SD TEST", a, b);
        g.setForeColor((v_.cardRate100 * 4u >= need * 5u) ? kGsGreen : ((v_.cardRate100 >= need) ? kGsYellow : kStemRed));
    } else {
        snprintf(t, sizeof t, "NEEDS %s MB/S - RUN THE SD TEST TO SEE WHAT THE CARD WRITES", a);
        g.setForeColor(kGsGray75);
    }
    gsDraw(g, t, kStemLeftX, kStemLine2Y);
    g.setForeColor(kGsGray75);
    gsDraw(g, "32-BIT FLOAT WAV, STEREO, 44.1 KHZ, IN STEMS/ ON THE CARD", kStemLeftX, kStemLine3Y);
    // a chip per stream: recorded white on gray, left out dark
    g.setAlignment(GS_CENTER);
    for (uint8_t s = 0; s < kStemStreams; s++) {
        const uint16_t x = static_cast<uint16_t>(kStemLeftX + s * kStemChipW);
        const bool on = (v_.mask >> s) & 1u;
        g.setForeColor(on ? kGsGray50 : kGsGray25);
        g.drawRect(x, kStemChipsY, kStemChipW - 4, kStemChipH);
        g.setForeColor(on ? kGsWhite : kGsGray50);
        g.setFont(GS_FONT_05x07);
        gsDraw(g, stemLabel(s, v_.dub), static_cast<uint16_t>(x + (kStemChipW - 4) / 2), static_cast<uint16_t>(kStemChipsY + 6));
    }
    g.setAlignment(GS_LEFT);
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
        snprintf(t, sizeof t, "%-58s", "NO TAKE RUNNING");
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
    g.fillRect(24, kStemLastY, 902, static_cast<uint32_t>(kStemHelp3Y + 12 - kStemLastY));
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[112], time[16];
    if (v_.hasLast) {
        stemTimeText(v_.lastFrames, time, sizeof time);
        snprintf(t, sizeof t, "LAST TAKE: STEMS/%s - %u FILES, %s", v_.dir, static_cast<unsigned>(v_.lastFiles), time);
        g.setForeColor(kGsWhite);
        gsDraw(g, t, kStemLeftX, kStemLastY);
        g.setForeColor(((v_.result == STEM_END_STOP) || (v_.result == STEM_END_FULL)) ? kGsGreen : ((v_.result == STEM_END_CANCEL) ? kGsGray75 : kStemRed));
        gsDraw(g, stemResultText(v_.result), kStemLeftX, static_cast<uint16_t>(kStemLastY + 18));
    }
    g.setFont(GS_FONT_05x07);
    g.setForeColor(kGsGray75);
    gsDraw(g, "TURN STEMS: WHAT. HOLD ADD AND TURN IT: RECORD, ADD CONFIRMS - THE TAKE STARTS ON A BAR WITH THE SONG PLAYING.", kStemLeftX, kStemHelpY);
    gsDraw(g, "TURN IT WHILE RECORDING: STOP AT THE NEXT BAR. A STOPPED SONG KEEPS RECORDING UNTIL THE ECHOES AND REVERB END.", kStemLeftX, kStemHelp2Y);
    gsDraw(g, "EACH LAYER WITH ITS EQ AND FILTERS, EACH EFFECT RETURN: TOGETHER THE MIX BEFORE VOLUME, OUT TONE AND LIMITER.", kStemLeftX, kStemHelp3Y);
}

template <class G>
STEMSMALL inline void stemDraw(G& g, const StemView& v_) {
    g.setBackColor(kGsBlack);
    g.clearRect(kGsAreaX, kGsAreaY, kGsAreaW, kGsAreaH);
    stemDrawTitle(g, v_);
    stemDrawPlan(g, v_);
    stemDrawTake(g, v_);
    stemDrawFoot(g, v_);
}

#endif
