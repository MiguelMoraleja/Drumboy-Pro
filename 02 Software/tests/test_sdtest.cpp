// Host-side test of the SD card speed test (backlog 79, step 1): the clocks, the data pattern, the
// statistics, the texts (SdTest.h) and the screen (SdTestScreens.h) on a pixel buffer with the
// firmware's font tables.

#include <cstdio>
#include <cstring>
#include <string>

#include "SdTestScreens.h"
#include "fakelcd.h"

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

static void checkScreen(const FakeLcd& lcd, const char* what) {
    CHECK(lcd.offscreen == 0, "%s: %d pixels off the screen", what, lcd.offscreen);
    CHECK(lcd.outsideArea == 0, "%s: %d pixels outside the lane area", what, lcd.outsideArea);
    CHECK(lcd.unsupported == 0, "%s: %d characters the font has no glyph for: %s", what, lcd.unsupported, lcd.badChars.c_str());
    for (size_t i = 0; i < lcd.texts.size(); i++) {
        const TextBox& t = lcd.texts[i];
        CHECK((t.x >= kGsAreaX) && (t.x + t.w <= kGsAreaX + kGsAreaW) && (t.y >= kGsAreaY) && (t.y + t.h <= kGsAreaY + kGsAreaH), "%s: text '%s' leaves the area", what, t.text.c_str());
        for (size_t j = i + 1; j < lcd.texts.size(); j++) CHECK(!fakeLcdOverlap(t, lcd.texts[j]), "%s: texts '%s' and '%s' overlap", what, t.text.c_str(), lcd.texts[j].text.c_str());
    }
}

static bool hasText(const FakeLcd& lcd, const char* text) {
    for (size_t i = 0; i < lcd.texts.size(); i++)
        if (lcd.texts[i].text.find(text) != std::string::npos) return true;
    return false;
}

static SdTestCard sanDisk() {
    SdTestCard c;
    memset(&c, 0, sizeof c);
    c.maker = 0x03;
    sdTestSetOem(c, 0x5344);                       // "SD"
    sdTestSetName(c, 0x534E3634u, 'G');            // "SN64" + "G"
    c.revision = 0x80;
    c.made = static_cast<uint16_t>((21u << 4) | 3u);  // 2021/03
    c.blocks = 124735488u;                         // 63,864,569,856 bytes
    c.highCapacity = 1;
    c.speedClass = 4;
    c.uhsGrade = 3;
    c.videoClass = 30;
    return c;
}

// A phase as a card at about rate100_ hundredths of MB/s would leave it after bytes_, with a few slow pieces.
static void fillPhase(SdTestPhase& p_, uint32_t bytes_, uint32_t rate100_, uint32_t longestUs_, uint16_t s20_, uint16_t s100_, uint16_t s250_) {
    memset(&p_, 0, sizeof p_);
    p_.bytes = bytes_;
    p_.us = static_cast<uint32_t>((static_cast<uint64_t>(bytes_) * 100u) / rate100_);
    p_.longestUs = longestUs_;
    p_.slow[0] = s20_;
    p_.slow[1] = s100_;
    p_.slow[2] = s250_;
}

static void passed(SdTestClock& k_, uint32_t wr_, uint32_t rd_, uint32_t longest_) {
    fillPhase(k_.write, kSdTestFileBytes, wr_, longest_, 4, 1, 0);
    fillPhase(k_.read, kSdTestFileBytes, rd_, 9000, 0, 0, 0);
    k_.audioPeak = 612;
    k_.state = SDT_PASSED;
}

int main() {
    // The clocks: 3.75, 8, 12 and 24 MHz from the 240 MHz kernel clock, all within the default speed mode.
    {
        const uint32_t want[kSdTestClocks] = {3750, 8000, 12000, 24000};
        for (uint8_t c = 0; c < kSdTestClocks; c++) {
            const uint32_t k = sdTestClockKhz(240000, kSdTestDivider[c]);
            CHECK(k == want[c], "clock %u: %u kHz", c, static_cast<unsigned>(k));
            CHECK(k <= 25000, "clock %u within 25 MHz", c);
            if (c > 0) CHECK(k > sdTestClockKhz(240000, kSdTestDivider[c - 1]), "clocks rise");
        }
        CHECK(kSdTestDivider[kSdTestClocks - 1] == kSdTestNormalDivider, "the clock in use is the fastest tested (24 MHz)");
        CHECK(kSdTestPieces * kSdTestPieceBytes == kSdTestFileBytes && kSdTestPieceWords * 4 == kSdTestPieceBytes, "pieces fill the file");
        CHECK(kSdTestNeedMiB * 1024u * 1024u > kSdTestFileBytes, "the free space asked covers the file");
        char t[16];
        const char* const name[kSdTestClocks] = {"3.75 MHZ", "8 MHZ", "12 MHZ", "24 MHZ"};
        for (uint8_t c = 0; c < kSdTestClocks; c++) {
            sdTestClockText(sdTestClockKhz(240000, kSdTestDivider[c]), t, sizeof t);
            CHECK(strcmp(t, name[c]) == 0, "clock text %s", t);
        }
        sdTestClockText(3125, t, sizeof t);
        CHECK(strcmp(t, "3.125 MHZ") == 0, "%s", t);
    }

    // The pattern: a piece checks against itself, one changed word is found where it is, another clock's
    // file or a piece in the wrong place fails every word.
    {
        static uint32_t buf[kSdTestPieceWords];
        const uint32_t first = 37u * kSdTestPieceWords, seed = sdTestSeed(1);
        sdTestFill(buf, kSdTestPieceWords, first, seed);
        bool same = true;
        for (uint32_t i = 0; i < kSdTestPieceWords; i++) same = same && (buf[i] == sdTestWord(first + i, seed));
        CHECK(same, "the fill is the word function");
        uint32_t firstBad = 0xFFFFFFFFu;
        CHECK(sdTestCheck(buf, kSdTestPieceWords, first, seed, firstBad) == 0 && firstBad == 0xFFFFFFFFu, "a good piece passes");
        buf[1234] ^= 0x00010000u;
        CHECK(sdTestCheck(buf, kSdTestPieceWords, first, seed, firstBad) == 1 && firstBad == first + 1234, "one changed bit is found: %u", static_cast<unsigned>(firstBad));
        sdTestFill(buf, kSdTestPieceWords, first, sdTestSeed(0));
        CHECK(sdTestCheck(buf, kSdTestPieceWords, first, seed, firstBad) == kSdTestPieceWords, "the previous clock's data fails everywhere");
        sdTestFill(buf, kSdTestPieceWords, first + kSdTestPieceWords, seed);
        CHECK(sdTestCheck(buf, kSdTestPieceWords, first, seed, firstBad) == kSdTestPieceWords, "a piece in the wrong place fails everywhere");
        memset(buf, 0, sizeof buf);
        CHECK(sdTestCheck(buf, kSdTestPieceWords, first, seed, firstBad) == kSdTestPieceWords, "zeros fail");
        CHECK((0x9E3779B1u & 1u) == 1u, "the multiplier is odd: every word of the file differs");
        for (uint8_t a = 0; a < kSdTestClocks; a++)
            for (uint8_t b = static_cast<uint8_t>(a + 1); b < kSdTestClocks; b++) CHECK(sdTestSeed(a) != sdTestSeed(b), "seeds differ");
    }

    // The statistics of a phase.
    {
        SdTestPhase p;
        memset(&p, 0, sizeof p);
        sdTestAdd(p, 1000, kSdTestPieceBytes);
        sdTestAdd(p, 25000, kSdTestPieceBytes);
        sdTestAdd(p, 150000, kSdTestPieceBytes);
        sdTestAdd(p, 300000, kSdTestPieceBytes);
        sdTestAdd(p, 20000, kSdTestPieceBytes);  // exactly 20 ms is not over
        CHECK(p.bytes == 5 * kSdTestPieceBytes && p.us == 496000 && p.longestUs == 300000, "totals");
        CHECK(p.slow[0] == 3 && p.slow[1] == 2 && p.slow[2] == 1, "slow writes %u %u %u", p.slow[0], p.slow[1], p.slow[2]);
        CHECK(sdTestRate100(p) == 33, "rate %u", static_cast<unsigned>(sdTestRate100(p)));  // 163,840 bytes in 0.496 s = 0.33 MB/s
        SdTestPhase q;
        memset(&q, 0, sizeof q);
        CHECK(sdTestRate100(q) == 0, "no time, no rate");
        q.bytes = kSdTestFileBytes;
        q.us = 35000000;  // 64 MiB in 35 s
        CHECK(sdTestRate100(q) == 192, "64 MiB in 35 s: %u", static_cast<unsigned>(sdTestRate100(q)));
        q.us = 1;
        CHECK(sdTestRate100(q) > 0, "no overflow on a tiny time");
        char t[16];
        sdTestRateText(192, t, sizeof t);
        CHECK(strcmp(t, "1.92") == 0, "%s", t);
        sdTestRateText(1205, t, sizeof t);
        CHECK(strcmp(t, "12.05") == 0, "%s", t);
        sdTestPermilleText(612, t, sizeof t);
        CHECK(strcmp(t, "61.2%") == 0, "%s", t);
        CHECK(sdTestMs(400) == 1 && sdTestMs(20000) == 20 && sdTestMs(20001) == 21 && sdTestMs(0) == 0, "milliseconds round up");
    }

    // Progress and the best clock.
    {
        SdTestRun r;
        sdTestReset(r, 240000);
        CHECK(sdTestProgress(r) == 0 && sdTestBest(r) == -1, "nothing yet");
        r.clock[0].state = SDT_WRITING;
        r.clock[0].write.bytes = kSdTestFileBytes / 2;
        CHECK(sdTestProgress(r) == 62, "half of the first write: %u", static_cast<unsigned>(sdTestProgress(r)));
        passed(r.clock[0], 190, 195, 30000);
        passed(r.clock[1], 400, 410, 30000);
        r.clock[2].state = SDT_WRITE_ERROR;
        r.clock[3].state = SDT_SKIPPED;
        CHECK(sdTestProgress(r) == 750, "three clocks finished: %u", static_cast<unsigned>(sdTestProgress(r)));
        CHECK(sdTestBest(r) == 1, "the fastest that passed");
        passed(r.clock[2], 600, 610, 30000);
        passed(r.clock[3], 900, 950, 30000);
        CHECK(sdTestProgress(r) == 1000 && sdTestBest(r) == 3, "all done");
    }

    // The card and the log line.
    {
        SdTestCard c = sanDisk();
        char t[128];
        sdTestCardText(c, t, sizeof t);
        CHECK(strcmp(t, "SANDISK SN64G REV 8.0 2021/03 63.9 GB SDXC CLASS 10 U3 V30") == 0, "card: %s", t);
        CHECK(strcmp(c.oem, "SD") == 0, "oem %s", c.oem);
        c.maker = 0x9A;
        sdTestSetName(c, 0x61622A00u, 'z');  // "ab*" then a NUL and 'z'
        c.speedClass = 0;
        c.uhsGrade = 0;
        c.videoClass = 0;
        c.blocks = 15523840;  // 8 GB
        sdTestCardText(c, t, sizeof t);
        CHECK(strcmp(t, "MID 9A AB--Z REV 8.0 2021/03 7.9 GB SDHC NO CLASS") == 0, "unknown card: %s", t);
        c.highCapacity = 0;
        sdTestCardText(c, t, sizeof t);
        CHECK(strstr(t, " SDSC ") != nullptr, "%s", t);

        SdTestRun r;
        sdTestReset(r, 240000);
        r.card = sanDisk();
        r.playing = 1;
        r.audioBefore = 598;
        passed(r.clock[1], 361, 390, 41000);
        r.clock[1].underruns = 0;
        char line[kSdTestLogLineSize];
        sdTestLogLine(r, 1, 1, 24, line, sizeof line);
        CHECK(strncmp(line, "V1.24 SANDISK SN64G", 19) == 0, "%s", line);
        CHECK(strstr(line, "| MID 03 OEM SD | SONG PLAYING | 8 MHZ | WRITE 3.61 MB/S LONGEST 41 MS >20MS 4 >100MS 1 >250MS 0 | READ 3.90 MB/S LONGEST 9 MS |") != nullptr, "%s", line);
        CHECK(strstr(line, "AUDIO PEAK 61.2% BEFORE 59.8% UNDERRUNS 0 | OK\r\n") != nullptr, "%s", line);
        // The longest line fits the firmware's buffer.
        sdTestSetName(r.card, 0x57575757u, 'W');
        r.card.maker = 0x31;
        r.card.revision = 0xFF;
        r.card.made = 0xFFF;
        r.card.blocks = 0xFFFFFFFFu;
        r.clock[3].state = SDT_BAD_DATA;
        fillPhase(r.clock[3].write, kSdTestFileBytes, 1, 4000000000u, 65535, 65535, 65535);
        fillPhase(r.clock[3].read, kSdTestFileBytes, 1, 4000000000u, 0, 0, 0);
        r.clock[3].badWords = 0xFFFFFFFFu;
        r.clock[3].firstBad = 0x3FFFFFFFu;
        r.clock[3].driverErrors = 0xFFFFFFFFu;
        r.clock[3].audioPeak = 9999;
        r.clock[3].underruns = 65535;
        sdTestLogLine(r, 3, 1, 24, line, sizeof line);
        CHECK(strlen(line) < sizeof line - 1 && line[strlen(line) - 1] == '\n', "the longest line fits: %u", static_cast<unsigned>(strlen(line)));
        CHECK(strstr(line, "BAD WORDS 4294967295 FIRST AT BYTE 4294967292") != nullptr, "%s", line);
        bool plain = true;
        for (const char* p = line; *p; p++) plain = plain && ((*p == '\r') || (*p == '\n') || ((*p >= ' ') && (*p < 127)));
        CHECK(plain, "plain ASCII");
    }

    // The screens: inside the area, characters the font has, no overlaps; before, during and after.
    {
        struct Case {
            const char* name;
            int kind;
        };
        const Case cases[] = {{"idle", 0}, {"writing", 1}, {"reading", 2}, {"passed", 3}, {"error", 4}, {"nonepassed", 5}, {"nospace", 6}, {"nocard", 7}, {"nofile", 8}, {"extreme", 9}, {"measuring", 10}};
        for (const Case& cs : cases) {
            SdTestRun r;
            sdTestReset(r, 240000);
            if (cs.kind > 0) {
                r.started = 1;
                r.card = sanDisk();
                r.playing = 1;
                r.audioBefore = 598;
            }
            if ((cs.kind == 1) || (cs.kind == 2)) {
                r.running = 1;
                passed(r.clock[0], 186, 190, 43000);
                r.current = 1;
                r.clock[1].state = (cs.kind == 1) ? SDT_WRITING : SDT_READING;
                fillPhase(r.clock[1].write, (cs.kind == 1) ? 23u * 1024u * 1024u : kSdTestFileBytes, 382, 61000, 2, 0, 0);
                if (cs.kind == 2) fillPhase(r.clock[1].read, 12u * 1024u * 1024u, 405, 8000, 0, 0, 0);
                r.clock[1].audioPeak = 640;
            }
            if (cs.kind == 3) {
                passed(r.clock[0], 186, 190, 43000);
                passed(r.clock[1], 382, 405, 61000);
                passed(r.clock[2], 551, 602, 120000);
                passed(r.clock[3], 912, 1180, 260000);
                r.clock[3].write.slow[2] = 2;
                r.logWritten = 1;
                r.fileDeleted = 1;
            }
            if (cs.kind == 4) {
                passed(r.clock[0], 186, 190, 43000);
                passed(r.clock[1], 382, 405, 61000);
                fillPhase(r.clock[2].write, 7u * 1024u * 1024u, 540, 800000, 3, 2, 1);
                r.clock[2].state = SDT_WRITE_ERROR;
                r.clock[2].driverErrors = 1;
                r.clock[2].audioPeak = 655;
                r.clock[2].underruns = 3;
                r.clock[3].state = SDT_SKIPPED;
                r.logWritten = 1;
                r.fileDeleted = 1;
            }
            if (cs.kind == 5) {
                fillPhase(r.clock[0].write, kSdTestFileBytes, 186, 43000, 0, 0, 0);
                fillPhase(r.clock[0].read, kSdTestFileBytes, 190, 9000, 0, 0, 0);
                r.clock[0].state = SDT_BAD_DATA;
                r.clock[0].badWords = 128;
                for (uint8_t c = 1; c < kSdTestClocks; c++) r.clock[c].state = SDT_SKIPPED;
                r.fileDeleted = 0;
            }
            if (cs.kind == 6) {
                r.stop = SDT_STOP_NO_SPACE;
                r.freeMiB = 52;
            }
            if (cs.kind == 10) r.running = 1;  // the second of audio load before the first clock
            if (cs.kind == 7) r.stop = SDT_STOP_NO_CARD;
            if (cs.kind == 8) r.stop = SDT_STOP_NO_FILE;
            if (cs.kind == 9) {
                sdTestSetName(r.card, 0x57575757u, 'W');
                r.card.maker = 0x31;
                r.card.revision = 0xFF;
                r.card.made = 0xFFF;
                r.card.blocks = 0xFFFFFFFFu;
                r.card.highCapacity = 1;
                r.card.speedClass = 4;
                r.card.uhsGrade = 3;
                r.card.videoClass = 90;
                for (uint8_t c = 0; c < kSdTestClocks; c++) {
                    fillPhase(r.clock[c].write, kSdTestFileBytes, 9999, 9999000, 9999, 9999, 9999);
                    fillPhase(r.clock[c].read, kSdTestFileBytes, 9999, 9999000, 0, 0, 0);
                    r.clock[c].audioPeak = 9999;
                    r.clock[c].underruns = 9999;
                    r.clock[c].state = (c == 3) ? SDT_WRITE_ERROR : SDT_PASSED;
                }
                r.audioBefore = 9999;
            }
            FakeLcd lcd;
            lcd.dirtyArea();
            sdtDraw(lcd, r);
            checkScreen(lcd, cs.name);
            CHECK(lcd.ops > 20, "%s: drawn", cs.name);
            std::string file = std::string("sdtest_") + cs.name;
            lcd.dump(file.c_str());

            if (cs.kind == 0) CHECK(hasText(lcd, "NOT RUN YET") && hasText(lcd, "TO START: TURN THE 7TH KNOB"), "idle says what to do");
            if (cs.kind == 1) CHECK(hasText(lcd, "8 MHZ: WRITING 23 OF 64 MB") && hasText(lcd, "RUNNING"), "the progress");
            if (cs.kind == 2) CHECK(hasText(lcd, "READING AND CHECKING 12 OF 64 MB"), "the read progress");
            if (cs.kind == 3) CHECK(hasText(lcd, "FASTEST CLOCK WITHOUT ERRORS: 24 MHZ, WRITES 9.12 MB/S, LONGEST WRITE 260 MS"), "the outcome");
            if (cs.kind == 4) CHECK(hasText(lcd, "WRITE ERR") && hasText(lcd, "SKIPPED") && hasText(lcd, "ENDED BY AN ERROR") && hasText(lcd, "8 MHZ, WRITES 3.82"), "an error ends it");
            if (cs.kind == 5) CHECK(hasText(lcd, "BAD DATA") && hasText(lcd, "NO CLOCK PASSED") && hasText(lcd, "COULD NOT BE DELETED"), "bad data");
            if (cs.kind == 6) CHECK(hasText(lcd, "ONLY 52 MB ARE FREE"), "no space");
            if (cs.kind == 8) CHECK(hasText(lcd, "SYSTEM/SDTEST.TMP COULD NOT BE MADE") || hasText(lcd, "System/SdTest.tmp COULD NOT BE MADE"), "no file");
            if (cs.kind == 10) CHECK(hasText(lcd, "MEASURING THE AUDIO LOAD FOR A SECOND FIRST"), "the second before");
        }
        // Redrawing one row and the foot alone stays inside the area too (as the firmware does during the test).
        SdTestRun r;
        sdTestReset(r, 240000);
        r.started = r.running = 1;
        r.current = 2;
        r.clock[2].state = SDT_WRITING;
        fillPhase(r.clock[2].write, 40u * 1024u * 1024u, 551, 99000, 7, 0, 0);
        FakeLcd lcd;
        lcd.dirtyArea();
        sdtDrawRow(lcd, r, 2);
        sdtDrawFoot(lcd, r);
        checkScreen(lcd, "row and foot");
        const uint16_t y = sdtRowY(2);
        CHECK(lcd.pixels[(y - 4) * FakeLcd::W + 24] == kGsBlack && lcd.pixels[(y - 4 + kSdtRowH - 3) * FakeLcd::W + 925] == kGsBlack, "the row is cleared first");
        CHECK(sdtRowY(kSdTestClocks - 1) + kSdtRowH - 6 < kSdtFootY, "the rows end above the foot");
        CHECK(kSdtFootY + kSdtFootH <= kGsAreaY + kGsAreaH, "the foot ends in the area");
    }

    // The updates during the test draw over the last values without clearing (no flicker): a value that
    // got shorter leaves nothing behind, and the picture is the same as one drawn from nothing.
    {
        auto runAt = [](uint32_t mb_, uint32_t rate_, uint32_t longest_, uint16_t slow_, uint16_t peak_, uint16_t drops_) {
            SdTestRun r;
            sdTestReset(r, 240000);
            r.started = r.running = 1;
            r.card = sanDisk();
            r.current = 1;
            passed(r.clock[0], 186, 190, 43000);
            r.clock[1].state = SDT_WRITING;
            fillPhase(r.clock[1].write, mb_ * 1024u * 1024u, rate_, longest_, slow_, slow_, slow_);
            r.clock[1].audioPeak = peak_;
            r.clock[1].underruns = drops_;
            return r;
        };
        const SdTestRun before = runAt(63, 1234, 1234000, 1234, 1000, 12345);
        const SdTestRun after = runAt(64, 987, 9000, 0, 55, 0);
        FakeLcd over, fresh;
        over.dirtyArea();
        fresh.dirtyArea();
        sdtDraw(over, before);
        sdtDrawRow(over, after, 1, false);
        sdtDrawProgress(over, after);
        sdtDraw(fresh, after);
        int differ = 0;
        for (int y = kGsAreaY; y < kGsAreaY + kGsAreaH; y++)
            for (int x = kGsAreaX; x < kGsAreaX + kGsAreaW; x++) differ += (over.pixels[y * FakeLcd::W + x] != fresh.pixels[y * FakeLcd::W + x]) ? 1 : 0;
        CHECK(differ == 0, "drawn over: %d pixels differ from a fresh picture", differ);
        FakeLcd alone;
        alone.dirtyArea();
        sdtDrawRow(alone, before, 1, false);
        sdtDrawProgress(alone, before);
        checkScreen(alone, "the updates alone");
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
