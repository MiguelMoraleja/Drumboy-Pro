// The SD TEST screen (backlog 79, step 1): what SdTest.h holds, put on the lane area of the I/O page while
// its SD TEST field is selected: before a test what it does, during it the progress, after it the results.
// Header-only and templated on the LCD like the other screens (test: 02 Software/tests, test_sdtest).
// Texts use only the characters of the firmware's font.
#ifndef __SDTESTSCREENS_H
#define __SDTESTSCREENS_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "GeneratorScreens.h"  // the colours, fonts, the lane area and gsDraw
#include "SdTest.h"

const uint16_t kSdtRed = 0xF800;

const uint16_t kSdtLeftX = 30;
const uint16_t kSdtTitleY = 138, kSdtCardY = 160, kSdtGroupY = 180, kSdtHeadY = 192;
const uint16_t kSdtRowY0 = 212, kSdtRowH = 26;
const uint16_t kSdtFootY = 316, kSdtFootH = 120;  // the lines under the table
const uint16_t kSdtBarX = 30, kSdtBarW = 870, kSdtBarY = 340, kSdtBarH = 8;

// The table's columns: right edges (the clock is left-aligned at kSdtLeftX).
const uint16_t kSdtColWrite = 230, kSdtColLongest = 320, kSdtColSlow[kSdTestSlowSteps] = {390, 460, 530};
const uint16_t kSdtColRead = 640, kSdtColAudio = 720, kSdtColDrops = 790, kSdtColResult = 900;

inline uint16_t sdtRowY(uint8_t clock_) { return static_cast<uint16_t>(kSdtRowY0 + clock_ * kSdtRowH); }

inline uint16_t sdtStateColor(uint8_t s_) {
    if (s_ == SDT_PASSED) return kGsGreen;
    if (sdTestFailed(static_cast<SdTestState>(s_))) return kSdtRed;
    if ((s_ == SDT_WRITING) || (s_ == SDT_READING)) return kGsYellow;
    return kGsGray50;
}

// The title, the card and the column names.
template <class G>
inline void sdtDrawFrame(G& g, const SdTestRun& r_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(24, kSdtTitleY, 902, static_cast<uint32_t>(kSdtRowY0 - 6 - kSdtTitleY));
    g.setAlignment(GS_LEFT);
    g.setFont(GS_FONT_10x14);
    g.setForeColor(kGsWhite);
    gsDraw(g, "SD CARD SPEED TEST", kSdtLeftX, kSdtTitleY);
    g.setFont(GS_FONT_07x09);
    char t[112];
    if (r_.started && (r_.stop != SDT_STOP_NO_CARD)) {
        sdTestCardText(r_.card, t, sizeof t);
        g.setForeColor(kGsGray75);
        gsDraw(g, t, kSdtLeftX, kSdtCardY);
    }
    g.setAlignment(GS_RIGHT);
    const char* state = "NOT RUN YET";
    uint16_t color = kGsGray50;
    if (r_.running) {
        state = "RUNNING - LEAVE THE CARD IN";
        color = kGsYellow;
    } else if (r_.stop != SDT_STOP_NONE) {
        state = "NOT STARTED";
        color = kSdtRed;
    } else if (r_.started) {
        const bool failed = sdTestBest(r_) < 0;
        state = failed ? "DONE - NO CLOCK PASSED" : "DONE";
        color = failed ? kSdtRed : kGsGreen;
        for (uint8_t c = 0; c < kSdTestClocks; c++) {
            if (!failed && sdTestFailed(static_cast<SdTestState>(r_.clock[c].state))) {
                state = "DONE - ENDED BY AN ERROR";
                color = kGsYellow;
            }
        }
    }
    g.setForeColor(color);
    gsDraw(g, state, kGsRightEdge, static_cast<uint16_t>(kSdtTitleY + 3));

    g.setFont(GS_FONT_05x07);
    g.setForeColor(kGsGray50);
    g.setAlignment(GS_CENTER);
    gsDraw(g, "SLOW WRITES", static_cast<uint16_t>((kSdtColSlow[0] - 42 + kSdtColSlow[2]) / 2), kSdtGroupY);
    g.setAlignment(GS_LEFT);
    g.setForeColor(kGsGray75);
    gsDraw(g, "CLOCK", kSdtLeftX, kSdtHeadY);
    g.setAlignment(GS_RIGHT);
    gsDraw(g, "WRITE MB/S", kSdtColWrite, kSdtHeadY);
    gsDraw(g, "LONGEST", kSdtColLongest, kSdtHeadY);
    gsDraw(g, ">20 MS", kSdtColSlow[0], kSdtHeadY);
    gsDraw(g, ">100 MS", kSdtColSlow[1], kSdtHeadY);
    gsDraw(g, ">250 MS", kSdtColSlow[2], kSdtHeadY);
    gsDraw(g, "READ MB/S", kSdtColRead, kSdtHeadY);
    gsDraw(g, "AUDIO PEAK", kSdtColAudio, kSdtHeadY);
    gsDraw(g, "DROPOUTS", kSdtColDrops, kSdtHeadY);
    gsDraw(g, "RESULT", kSdtColResult, kSdtHeadY);
    g.setForeColor(kGsGray25);
    g.fillRect(24, static_cast<uint16_t>(kSdtHeadY + 11), 902, 1);
    g.setAlignment(GS_LEFT);
}

// One clock's row. clear_ false (the updates during the test, four a second): drawn over the last one
// without clearing first, which would flicker; every value has a fixed width (the font paints its
// background), so a shorter value leaves nothing behind.
template <class G>
inline void sdtDrawRow(G& g, const SdTestRun& r_, uint8_t clock_, bool clear_ = true) {
    const uint16_t y = sdtRowY(clock_);
    const SdTestClock& k = r_.clock[clock_];
    g.setBackColor(kGsBlack);
    if (clear_) {
        g.setForeColor(kGsBlack);
        g.fillRect(24, static_cast<uint16_t>(y - 4), 902, static_cast<uint32_t>(kSdtRowH - 2));
    }
    g.setFont(GS_FONT_07x09);
    char t[24], v[24];
    sdTestClockText(sdTestClockKhz(r_.kernelKhz, kSdTestDivider[clock_]), t, sizeof t);
    const bool current = r_.running && (r_.current == clock_);
    g.setAlignment(GS_LEFT);
    g.setForeColor(current ? kGsCyan : kGsWhite);
    gsDraw(g, t, kSdtLeftX, y);
    g.setAlignment(GS_RIGHT);
    if (k.write.bytes > 0) {
        g.setForeColor(kGsWhite);
        sdTestRateText(sdTestRate100(k.write), v, sizeof v);
        snprintf(t, sizeof t, "%5s", v);
        gsDraw(g, t, kSdtColWrite, y);
        snprintf(t, sizeof t, "%4lu MS", static_cast<unsigned long>(sdTestMs(k.write.longestUs)));
        g.setForeColor((k.write.longestUs > kSdTestSlowUs[2]) ? kSdtRed : ((k.write.longestUs > kSdTestSlowUs[1]) ? kGsYellow : kGsWhite));
        gsDraw(g, t, kSdtColLongest, y);
        for (uint8_t s = 0; s < kSdTestSlowSteps; s++) {
            snprintf(t, sizeof t, "%4u", static_cast<unsigned>(k.write.slow[s]));
            g.setForeColor((k.write.slow[s] == 0) ? kGsGray50 : ((s == 0) ? kGsWhite : ((s == 1) ? kGsYellow : kSdtRed)));
            gsDraw(g, t, kSdtColSlow[s], y);
        }
    }
    if (k.read.bytes > 0) {
        g.setForeColor(kGsWhite);
        sdTestRateText(sdTestRate100(k.read), v, sizeof v);
        snprintf(t, sizeof t, "%5s", v);
        gsDraw(g, t, kSdtColRead, y);
    }
    if ((k.write.bytes > 0) || sdTestFailed(static_cast<SdTestState>(k.state))) {
        sdTestPermilleText(k.audioPeak, v, sizeof v);
        snprintf(t, sizeof t, "%6s", v);
        g.setForeColor((k.audioPeak >= 800) ? kGsMagenta : kGsWhite);
        gsDraw(g, t, kSdtColAudio, y);
        snprintf(t, sizeof t, "%5u", static_cast<unsigned>(k.underruns));
        g.setForeColor((k.underruns == 0) ? kGsGray50 : kSdtRed);
        gsDraw(g, t, kSdtColDrops, y);
    }
    snprintf(t, sizeof t, "%9s", sdTestStateText(k.state));
    g.setForeColor(sdtStateColor(k.state));
    gsDraw(g, t, kSdtColResult, y);
    g.setAlignment(GS_LEFT);
}

// During the test: the progress line and the bar, drawn over the last ones (fixed widths, no clearing).
template <class G>
inline void sdtDrawProgress(G& g, const SdTestRun& r_) {
    if (!r_.running) return;
    char t[80], a[16];
    const uint16_t y0 = static_cast<uint16_t>(kSdtFootY + 6);
    const SdTestClock& k = r_.clock[r_.current];
    sdTestClockText(sdTestClockKhz(r_.kernelKhz, kSdTestDivider[r_.current]), a, sizeof a);
    const bool reading = (k.state == SDT_READING);
    const uint32_t mb = (reading ? k.read.bytes : k.write.bytes) / (1024u * 1024u);
    if (k.state == SDT_WAITING) {
        snprintf(t, sizeof t, "MEASURING THE AUDIO LOAD FOR A SECOND FIRST");  // before the first clock
    } else {
        snprintf(t, sizeof t, "%s: %s %2lu OF %lu MB", a, reading ? "READING AND CHECKING" : "WRITING", static_cast<unsigned long>(mb), static_cast<unsigned long>(kSdTestFileBytes / (1024u * 1024u)));
    }
    g.setBackColor(kGsBlack);
    g.setFont(GS_FONT_07x09);
    g.setForeColor(kGsYellow);
    g.setAlignment(GS_LEFT);
    gsDraw(g, t, kSdtLeftX, y0);
    const uint32_t p = sdTestProgress(r_);
    snprintf(t, sizeof t, "%3lu%%", static_cast<unsigned long>(p / 10u));
    g.setAlignment(GS_RIGHT);
    gsDraw(g, t, kGsRightEdge, y0);
    g.setAlignment(GS_LEFT);
    g.setForeColor(kGsGray50);
    g.drawRect(kSdtBarX, kSdtBarY, kSdtBarW, kSdtBarH);
    const uint32_t inside = static_cast<uint32_t>(kSdtBarW - 2);
    const uint32_t fill = (inside * p) / 1000u;
    if (fill > 0) {
        g.setForeColor(kGsCyan);
        g.fillRect(static_cast<uint16_t>(kSdtBarX + 1), static_cast<uint16_t>(kSdtBarY + 1), fill, static_cast<uint32_t>(kSdtBarH - 2));
    }
    if (fill < inside) {
        g.setForeColor(kGsBlack);
        g.fillRect(static_cast<uint16_t>(kSdtBarX + 1 + fill), static_cast<uint16_t>(kSdtBarY + 1), inside - fill, static_cast<uint32_t>(kSdtBarH - 2));
    }
}

// The lines under the table: what the test does (before), the progress (during), the outcome (after).
template <class G>
inline void sdtDrawFoot(G& g, const SdTestRun& r_) {
    g.setBackColor(kGsBlack);
    g.setForeColor(kGsBlack);
    g.fillRect(24, kSdtFootY, 902, kSdtFootH);
    g.setFont(GS_FONT_07x09);
    g.setAlignment(GS_LEFT);
    char t[144], a[16], b[16];
    const uint16_t y0 = static_cast<uint16_t>(kSdtFootY + 6);
    const uint16_t step = 16;

    if (r_.running) {
        sdtDrawProgress(g, r_);
        g.setForeColor(kGsGray75);
        gsDraw(g, "THE KEYS WAIT UNTIL THE TEST ENDS, ABOUT 3 MINUTES. LEAVE THE CARD IN.", kSdtLeftX, static_cast<uint16_t>(kSdtBarY + 18));
        sdTestPermilleText(r_.audioBefore, a, sizeof a);
        snprintf(t, sizeof t, "AUDIO PEAK IN THE SECOND BEFORE THE TEST: %s. %s", a, r_.playing ? "A SONG IS PLAYING: LISTEN FOR DROPOUTS." : "NO SONG IS PLAYING.");
        g.setForeColor(kGsGray50);
        gsDraw(g, t, kSdtLeftX, static_cast<uint16_t>(kSdtBarY + 18 + step));
        return;
    }

    if (r_.stop != SDT_STOP_NONE) {
        if (r_.stop == SDT_STOP_NO_SPACE) {
            snprintf(t, sizeof t, "ONLY %lu MB ARE FREE ON THE CARD: THE TEST NEEDS %lu MB.", static_cast<unsigned long>(r_.freeMiB), static_cast<unsigned long>(kSdTestNeedMiB));
        } else if (r_.stop == SDT_STOP_NO_FILE) {
            snprintf(t, sizeof t, "THE TEST FILE %s COULD NOT BE MADE.", kSdTestFileName);
        } else {
            snprintf(t, sizeof t, "NO CARD READY.");
        }
        g.setForeColor(kSdtRed);
        gsDraw(g, t, kSdtLeftX, y0);
        g.setForeColor(kGsGray75);
        gsDraw(g, "TURN THE 7TH KNOB TO TRY AGAIN.", kSdtLeftX, static_cast<uint16_t>(y0 + step));
        return;
    }

    if (r_.started) {
        const int8_t best = sdTestBest(r_);
        if (best >= 0) {
            const SdTestClock& k = r_.clock[best];
            sdTestClockText(sdTestClockKhz(r_.kernelKhz, kSdTestDivider[best]), a, sizeof a);
            sdTestRateText(sdTestRate100(k.write), b, sizeof b);
            snprintf(t, sizeof t, "FASTEST CLOCK WITHOUT ERRORS: %s, WRITES %s MB/S, LONGEST WRITE %lu MS.", a, b, static_cast<unsigned long>(sdTestMs(k.write.longestUs)));
            g.setForeColor(kGsGreen);
        } else {
            sdTestClockText(sdTestClockKhz(r_.kernelKhz, kSdTestDivider[0]), a, sizeof a);
            snprintf(t, sizeof t, "NO CLOCK PASSED: THE CARD FAILED ALREADY AT %s.", a);
            g.setForeColor(kSdtRed);
        }
        gsDraw(g, t, kSdtLeftX, y0);
        sdTestClockText(sdTestClockKhz(r_.kernelKhz, r_.normalDivider ? r_.normalDivider : kSdTestNormalDivider), a, sizeof a);
        snprintf(t, sizeof t, "%s THE CARD IS BACK AT %s.", r_.fileDeleted ? "THE TEST FILE IS DELETED AND" : "THE TEST FILE COULD NOT BE DELETED,", a);
        g.setForeColor(kGsGray75);
        gsDraw(g, t, kSdtLeftX, static_cast<uint16_t>(y0 + step));
        gsDraw(g, r_.logWritten ? "THE RESULTS ARE IN SYSTEM/SDTEST.LOG: SEND THAT FILE OR A PHOTO OF THIS SCREEN."
                                : "THE LOG COULD NOT BE WRITTEN: A PHOTO OF THIS SCREEN, PLEASE.",
               kSdtLeftX, static_cast<uint16_t>(y0 + 2 * step));
        sdTestPermilleText(r_.audioBefore, a, sizeof a);
        snprintf(t, sizeof t, "AUDIO PEAK IN THE SECOND BEFORE THE TEST: %s. %s", a, r_.playing ? "A SONG WAS PLAYING." : "NO SONG WAS PLAYING.");
        g.setForeColor(kGsGray50);
        gsDraw(g, t, kSdtLeftX, static_cast<uint16_t>(y0 + 3 * step));
        gsDraw(g, "TURN THE 7TH KNOB TO RUN IT AGAIN.", kSdtLeftX, static_cast<uint16_t>(y0 + 4 * step));
        return;
    }

    static const char* const kAbout[6] = {
        "TO START: TURN THE 7TH KNOB, OR PRESS UP OR DOWN. THEN ADD STARTS IT, CLEAR CANCELS.",
        "IT WRITES 64 MB AT 3.75, 8, 12 AND 24 MHZ, READS EVERY BYTE BACK AND COMPARES.",
        "ABOUT 3 MINUTES. PLAY A SONG MEANWHILE AND LISTEN FOR DROPOUTS.",
        "IT NEEDS 80 MB FREE. THE FILE IS DELETED AT THE END AND THE CARD GOES BACK TO 24 MHZ.",
        "THE RESULTS STAY HERE AND GO INTO SYSTEM/SDTEST.LOG.",
        "THE KEYS DO NOT ANSWER WHILE IT RUNS.",
    };
    for (uint8_t i = 0; i < 6; i++) {
        g.setForeColor((i == 0) ? kGsWhite : kGsGray75);
        gsDraw(g, kAbout[i], kSdtLeftX, static_cast<uint16_t>(y0 + i * step));
    }
}

template <class G>
inline void sdtDraw(G& g, const SdTestRun& r_) {
    sdtDrawFrame(g, r_);
    for (uint8_t c = 0; c < kSdTestClocks; c++) sdtDrawRow(g, r_, c);
    sdtDrawFoot(g, r_);
}

#endif
