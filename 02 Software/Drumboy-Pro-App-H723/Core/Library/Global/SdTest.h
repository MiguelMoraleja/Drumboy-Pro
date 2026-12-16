// The SD card speed test (backlog 79, step 1): how fast the card in use writes and reads at four card
// clocks, how long its slowest writes take, whether what was written reads back the same, and whether
// the card traffic disturbs the audio. The answer decides the card clock for normal use and whether the
// stems recorder (backlog 79) can write every layer at once.
//
// Hardware-free: the numbers, the data pattern and the texts. The firmware runs the test
// (Controller::sdTest_run: the clock, the file, the timing) and a PC test checks this file
// (02 Software/tests, test_sdtest). Texts use only the characters of the firmware's font.
#ifndef __SDTEST_H
#define __SDTEST_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The four card clocks, as SDMMC clock dividers: card clock = kernel clock / (2 x divider). With the
// 240 MHz kernel clock: 3.75 MHz (the vendor's setting until V1.25), 8, 12 and 24 MHz. 24 MHz is the fastest the
// card's default speed mode allows (25 MHz); faster needs the high speed mode, a later step.
const uint8_t kSdTestClocks = 4;
const uint16_t kSdTestDivider[kSdTestClocks] = {32, 15, 10, 5};
// The clock for normal use: 24 MHz since V1.26 (the owner's card passed every clock, 2026-12-14; backlog 79). A
// transfer that fails steps it down for that card (12, 8, then 3.75 MHz; sd_diskio.c), a card put in again starts
// at 24 MHz (sdmmc.c).
const uint16_t kSdTestNormalDivider = 5;

// At each clock: a 64 MB file written in 32 KB pieces (as the recorder would), then read back.
const uint32_t kSdTestFileBytes = 64u * 1024u * 1024u;
const uint32_t kSdTestPieceBytes = 32u * 1024u;
const uint32_t kSdTestPieces = kSdTestFileBytes / kSdTestPieceBytes;
const uint32_t kSdTestPieceWords = kSdTestPieceBytes / 4u;
const uint32_t kSdTestNeedMiB = 80;  // refused with less free space than this

// Writes slower than these count (the recorder's buffer has to cover them).
const uint8_t kSdTestSlowSteps = 3;
const uint32_t kSdTestSlowUs[kSdTestSlowSteps] = {20000u, 100000u, 250000u};

const char kSdTestFileName[] = "System/SdTest.tmp";
const char kSdTestLogName[] = "System/SdTest.log";

// The card clock in kHz for a divider.
inline uint32_t sdTestClockKhz(uint32_t kernelKhz_, uint16_t divider_) {
    return (divider_ == 0) ? kernelKhz_ : (kernelKhz_ / (2u * divider_));
}

/* The data pattern: a counter, different at each clock ---------------------------------*/

// Word index_ of the file at a clock: every word of the 64 MB differs (the multiplier is odd, so the
// mapping is one to one), so a piece written in the wrong place or not at all is found; the seed
// differs at each clock, so the previous clock's file left on the card does not pass.
inline uint32_t sdTestSeed(uint8_t clock_) { return 0x5D7E5700u + 0x01010101u * static_cast<uint32_t>(clock_ + 1); }
inline uint32_t sdTestWord(uint32_t index_, uint32_t seed_) { return index_ * 0x9E3779B1u + seed_; }

inline void sdTestFill(uint32_t* words_, uint32_t count_, uint32_t firstIndex_, uint32_t seed_) {
    uint32_t v = sdTestWord(firstIndex_, seed_);
    for (uint32_t i = 0; i < count_; i++) {
        words_[i] = v;
        v += 0x9E3779B1u;
    }
}

// How many words differ from the pattern; the first one's word index goes to firstBad_ (unchanged
// when none differs).
inline uint32_t sdTestCheck(const uint32_t* words_, uint32_t count_, uint32_t firstIndex_, uint32_t seed_, uint32_t& firstBad_) {
    uint32_t bad = 0;
    uint32_t v = sdTestWord(firstIndex_, seed_);
    for (uint32_t i = 0; i < count_; i++) {
        if (words_[i] != v) {
            if (bad == 0) firstBad_ = firstIndex_ + i;
            bad++;
        }
        v += 0x9E3779B1u;
    }
    return bad;
}

/* The results ---------------------------------------------------------------------------*/

// One direction (write or read) at one clock: every piece's time.
struct SdTestPhase {
    uint32_t bytes;               // moved so far
    uint32_t us;                  // the pieces' times added up (the card's throughput, with the audio interrupt running)
    uint32_t longestUs;           // the slowest piece
    uint16_t slow[kSdTestSlowSteps];  // pieces over 20, 100 and 250 ms
};

inline void sdTestAdd(SdTestPhase& p_, uint32_t us_, uint32_t bytes_) {
    p_.bytes += bytes_;
    p_.us += us_;
    if (us_ > p_.longestUs) p_.longestUs = us_;
    for (uint8_t k = 0; k < kSdTestSlowSteps; k++) {
        if ((us_ > kSdTestSlowUs[k]) && (p_.slow[k] < 0xFFFFu)) p_.slow[k]++;
    }
}

// MB/s (1 MB = 1,000,000 bytes) in hundredths: bytes per microsecond is MB/s.
inline uint32_t sdTestRate100(const SdTestPhase& p_) {
    if (p_.us == 0) return 0;
    return static_cast<uint32_t>((static_cast<uint64_t>(p_.bytes) * 100u + p_.us / 2) / p_.us);
}

enum SdTestState : uint8_t {
    SDT_WAITING = 0,   // not reached yet
    SDT_WRITING,
    SDT_READING,
    SDT_PASSED,        // written, read back and every word the same, no driver error
    SDT_WRITE_ERROR,   // a write failed or timed out
    SDT_READ_ERROR,    // a read failed or timed out
    SDT_BAD_DATA,      // read back different: silent corruption
    SDT_SKIPPED        // an earlier clock failed: the test ended there
};

inline bool sdTestFailed(SdTestState s_) { return (s_ == SDT_WRITE_ERROR) || (s_ == SDT_READ_ERROR) || (s_ == SDT_BAD_DATA); }

struct SdTestClock {
    SdTestPhase write;
    SdTestPhase read;
    uint32_t badWords;       // words read back different
    uint32_t firstBad;       // the first one's word index
    uint32_t driverErrors;   // transfers the driver gave up on (CRC, timeout), at this clock
    uint16_t audioPeak;      // the worst audio block meanwhile, in tenths of a percent of the block time
    uint16_t underruns;      // audio blocks that came too late meanwhile (I2S underruns)
    uint8_t state;           // SdTestState
};

// The card, from its CID, CSD and SD status registers.
struct SdTestCard {
    uint8_t maker;           // manufacturer ID
    char oem[3];             // OEM / application ID, two characters
    char name[6];            // product name, five characters
    uint8_t revision;        // product revision, n.m in the two nibbles
    uint16_t made;           // manufacturing date: year - 2000 in bits 11-4, month in bits 3-0
    uint32_t blocks;         // capacity in 512-byte blocks
    uint8_t highCapacity;    // SDHC or SDXC
    uint8_t speedClass;      // SD status SPEED_CLASS: 0, 1, 2, 3, 4 = class 0, 2, 4, 6, 10
    uint8_t uhsGrade;        // UHS speed grade: 0, 1, 3
    uint8_t videoClass;      // video speed class: 0, 6, 10, 30, 60, 90
};

enum SdTestStop : uint8_t {
    SDT_STOP_NONE = 0,
    SDT_STOP_NO_CARD,     // no card ready
    SDT_STOP_NO_SPACE,    // less than 80 MB free
    SDT_STOP_NO_FILE,     // the test file could not be made
};

struct SdTestRun {
    SdTestCard card;
    SdTestClock clock[kSdTestClocks];
    uint32_t kernelKhz;      // the SDMMC kernel clock
    uint16_t normalDivider;  // the clock the card goes back to (kSdTestNormalDivider, lower after a card error)
    uint32_t freeMiB;        // free space before the test
    uint16_t audioBefore;    // the worst audio block in the second before the test (tenths of a percent)
    uint8_t current;         // the clock being tested
    uint8_t started;         // a test was started since power-on
    uint8_t running;
    uint8_t playing;         // a song was playing when it started
    uint8_t stop;            // SdTestStop: refused before it began
    uint8_t logWritten;      // the lines are in System/SdTest.log
    uint8_t fileDeleted;     // the test file is gone again
};

inline void sdTestReset(SdTestRun& r_, uint32_t kernelKhz_) {
    memset(&r_, 0, sizeof r_);
    r_.kernelKhz = kernelKhz_;
    r_.normalDivider = kSdTestNormalDivider;
}

// The fastest clock that passed (index), or -1.
inline int8_t sdTestBest(const SdTestRun& r_) {
    int8_t best = -1;
    for (uint8_t c = 0; c < kSdTestClocks; c++) {
        if (r_.clock[c].state == SDT_PASSED) best = static_cast<int8_t>(c);
    }
    return best;
}

// The fraction of the test done, in thousandths (for the progress bar): each clock writes and reads.
inline uint32_t sdTestProgress(const SdTestRun& r_) {
    const uint64_t whole = static_cast<uint64_t>(kSdTestClocks) * 2u * kSdTestFileBytes;
    uint64_t done = 0;
    for (uint8_t c = 0; c < kSdTestClocks; c++) {
        const SdTestClock& k = r_.clock[c];
        if ((k.state == SDT_WAITING) || (k.state == SDT_SKIPPED)) continue;
        if ((k.state == SDT_WRITING) || (k.state == SDT_READING)) {
            done += k.write.bytes + k.read.bytes;
        } else {
            done += 2u * static_cast<uint64_t>(kSdTestFileBytes);  // finished, or ended by an error
        }
    }
    const uint64_t p = (done * 1000u) / whole;
    return (p > 1000u) ? 1000u : static_cast<uint32_t>(p);
}

/* Texts ---------------------------------------------------------------------------------*/

// "3.75 MHZ", "8 MHZ", "12 MHZ", "24 MHZ"
inline void sdTestClockText(uint32_t khz_, char* out_, size_t size_) {
    const unsigned mhz = static_cast<unsigned>(khz_ / 1000u), rest = static_cast<unsigned>(khz_ % 1000u);
    if (rest == 0) {
        snprintf(out_, size_, "%u MHZ", mhz);
    } else if ((rest % 10u) == 0) {
        snprintf(out_, size_, "%u.%02u MHZ", mhz, rest / 10u);
    } else {
        snprintf(out_, size_, "%u.%03u MHZ", mhz, rest);
    }
}

// "12.34" (hundredths)
inline void sdTestRateText(uint32_t rate100_, char* out_, size_t size_) {
    snprintf(out_, size_, "%u.%02u", static_cast<unsigned>(rate100_ / 100u), static_cast<unsigned>(rate100_ % 100u));
}

// "61.2%" (tenths of a percent)
inline void sdTestPermilleText(uint32_t permille_, char* out_, size_t size_) {
    snprintf(out_, size_, "%u.%u%%", static_cast<unsigned>(permille_ / 10u), static_cast<unsigned>(permille_ % 10u));
}

// Milliseconds, rounded up: a 0.4 ms write reads "1 MS", never "0 MS".
inline uint32_t sdTestMs(uint32_t us_) { return (us_ + 999u) / 1000u; }

inline const char* sdTestStateText(uint8_t s_) {
    switch (s_) {
        case SDT_WRITING: return "WRITING";
        case SDT_READING: return "READING";
        case SDT_PASSED: return "OK";
        case SDT_WRITE_ERROR: return "WRITE ERR";
        case SDT_READ_ERROR: return "READ ERR";
        case SDT_BAD_DATA: return "BAD DATA";
        case SDT_SKIPPED: return "SKIPPED";
        default: return "-";
    }
}

// The card makers the firmware knows by name (the SD Association does not publish the list: these are the
// common ones as reported by card readers); others show their number.
inline const char* sdTestMakerName(uint8_t id_) {
    switch (id_) {
        case 0x01: return "PANASONIC";
        case 0x02: return "TOSHIBA";
        case 0x03: return "SANDISK";
        case 0x1B: return "SAMSUNG";
        case 0x1D: return "ADATA";
        case 0x27: return "PHISON";
        case 0x28: return "LEXAR";
        case 0x31: return "SILICON POWER";
        case 0x41: return "KINGSTON";
        case 0x74: return "TRANSCEND";
        case 0x82: return "SONY";
        default: return nullptr;
    }
}

// A card name character as the font can draw it: letters in capitals, anything else unusual as '-'.
inline char sdTestNameChar(char c_) {
    if ((c_ >= 'a') && (c_ <= 'z')) return static_cast<char>(c_ - 'a' + 'A');
    if (((c_ >= 'A') && (c_ <= 'Z')) || ((c_ >= '0') && (c_ <= '9'))) return c_;
    if ((c_ == ' ') || (c_ == '.') || (c_ == '-') || (c_ == '_') || (c_ == '/') || (c_ == '+')) return c_;
    return '-';
}

// The five name characters (CID product name: four in productName1_ from the top byte down, then productName2_).
inline void sdTestSetName(SdTestCard& c_, uint32_t productName1_, uint8_t productName2_) {
    c_.name[0] = sdTestNameChar(static_cast<char>((productName1_ >> 24) & 0xFFu));
    c_.name[1] = sdTestNameChar(static_cast<char>((productName1_ >> 16) & 0xFFu));
    c_.name[2] = sdTestNameChar(static_cast<char>((productName1_ >> 8) & 0xFFu));
    c_.name[3] = sdTestNameChar(static_cast<char>(productName1_ & 0xFFu));
    c_.name[4] = sdTestNameChar(static_cast<char>(productName2_));
    c_.name[5] = 0;
}

inline void sdTestSetOem(SdTestCard& c_, uint16_t oem_) {
    c_.oem[0] = sdTestNameChar(static_cast<char>((oem_ >> 8) & 0xFFu));
    c_.oem[1] = sdTestNameChar(static_cast<char>(oem_ & 0xFFu));
    c_.oem[2] = 0;
}

// The speed marks the card claims: "CLASS 10 U3 V30", "CLASS 4", "NO CLASS".
inline void sdTestSpeedText(const SdTestCard& c_, char* out_, size_t size_) {
    static const uint8_t kClass[5] = {0, 2, 4, 6, 10};
    const unsigned cls = (c_.speedClass < 5) ? kClass[c_.speedClass] : 0u;
    int n = (cls == 0) ? snprintf(out_, size_, "NO CLASS") : snprintf(out_, size_, "CLASS %u", cls);
    if ((n > 0) && (static_cast<size_t>(n) < size_) && (c_.uhsGrade != 0)) n += snprintf(out_ + n, size_ - static_cast<size_t>(n), " U%u", static_cast<unsigned>(c_.uhsGrade));
    if ((n > 0) && (static_cast<size_t>(n) < size_) && (c_.videoClass != 0)) snprintf(out_ + n, size_ - static_cast<size_t>(n), " V%u", static_cast<unsigned>(c_.videoClass));
}

// SDSC up to 2 GB, SDHC up to 32 GB (2^26 blocks), SDXC above.
inline const char* sdTestKindText(const SdTestCard& c_) {
    if (!c_.highCapacity) return "SDSC";
    return (c_.blocks > 67108864u) ? "SDXC" : "SDHC";
}

// The card in one line: "SANDISK SN64G REV 8.0 2021/03 63.8 GB SDXC CLASS 10 U3 V30" (GB = 1,000,000,000 bytes).
inline void sdTestCardText(const SdTestCard& c_, char* out_, size_t size_) {
    char maker[8];
    const char* name = sdTestMakerName(c_.maker);
    if (name == nullptr) {
        snprintf(maker, sizeof maker, "MID %02X", static_cast<unsigned>(c_.maker));
        name = maker;
    }
    char speed[24];
    sdTestSpeedText(c_, speed, sizeof speed);
    const uint64_t gb10 = (static_cast<uint64_t>(c_.blocks) * 512u + 50000000u) / 100000000u;  // tenths of a GB
    const unsigned year = 2000u + ((c_.made >> 4) & 0xFFu), month = c_.made & 0x0Fu;
    snprintf(out_, size_, "%s %s REV %u.%u %u/%02u %u.%u GB %s %s", name, c_.name, static_cast<unsigned>(c_.revision >> 4), static_cast<unsigned>(c_.revision & 0x0Fu), year, month,
             static_cast<unsigned>(gb10 / 10u), static_cast<unsigned>(gb10 % 10u), sdTestKindText(c_), speed);
}

const size_t kSdTestLogLineSize = 400;  // enough for the longest line (test_sdtest)

// One clock's line for System/SdTest.log, with everything needed to read it alone:
// "V1.24 SANDISK ... | MID 03 OEM SD | SONG PLAYING | 8 MHZ | WRITE 3.61 MB/S LONGEST 41 MS >20MS 3 >100MS 0 >250MS 0 |
//  READ 3.90 MB/S LONGEST 9 MS | DRIVER ERRORS 0 BAD WORDS 0 | AUDIO PEAK 63.1% BEFORE 61.0% UNDERRUNS 0 | OK"
inline void sdTestLogLine(const SdTestRun& r_, uint8_t clock_, uint8_t versionMajor_, uint8_t versionMinor_, char* out_, size_t size_) {
    const SdTestClock& k = r_.clock[clock_];
    char card[96], clk[16], wr[12], rd[12], peak[12], before[12];
    sdTestCardText(r_.card, card, sizeof card);
    sdTestClockText(sdTestClockKhz(r_.kernelKhz, kSdTestDivider[clock_]), clk, sizeof clk);
    sdTestRateText(sdTestRate100(k.write), wr, sizeof wr);
    sdTestRateText(sdTestRate100(k.read), rd, sizeof rd);
    sdTestPermilleText(k.audioPeak, peak, sizeof peak);
    sdTestPermilleText(r_.audioBefore, before, sizeof before);
    char bad[40] = "";
    if (k.badWords > 0) snprintf(bad, sizeof bad, " FIRST AT BYTE %lu", static_cast<unsigned long>(k.firstBad) * 4ul);
    snprintf(out_, size_,
             "V%u.%02u %s | MID %02X OEM %s | %s | %s | WRITE %s MB/S LONGEST %lu MS >20MS %u >100MS %u >250MS %u | READ %s MB/S LONGEST %lu MS | "
             "DRIVER ERRORS %lu BAD WORDS %lu%s | AUDIO PEAK %s BEFORE %s UNDERRUNS %u | %s\r\n",
             static_cast<unsigned>(versionMajor_), static_cast<unsigned>(versionMinor_), card, static_cast<unsigned>(r_.card.maker), r_.card.oem, r_.playing ? "SONG PLAYING" : "NO SONG PLAYING", clk, wr,
             static_cast<unsigned long>(sdTestMs(k.write.longestUs)), static_cast<unsigned>(k.write.slow[0]), static_cast<unsigned>(k.write.slow[1]), static_cast<unsigned>(k.write.slow[2]), rd,
             static_cast<unsigned long>(sdTestMs(k.read.longestUs)), static_cast<unsigned long>(k.driverErrors), static_cast<unsigned long>(k.badWords), bad, peak, before,
             static_cast<unsigned>(k.underruns), sdTestStateText(k.state));
}

#endif
