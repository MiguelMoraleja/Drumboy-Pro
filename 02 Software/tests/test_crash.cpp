// Host-side tests for the crash record (CrashRecord.h).

#include <cstdio>
#include <string>
#include <cstring>
#include <random>

#include "CrashRecord.h"

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                                    \
    do {                                                                    \
        ++checks;                                                           \
        if (!(cond)) {                                                      \
            ++failures;                                                     \
            std::printf("FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond);     \
            std::printf(__VA_ARGS__);                                       \
            std::printf("\n");                                              \
        }                                                                   \
    } while (0)

int main() {
    CrashRecord r;
    memset(&r, 0, sizeof r);
    CHECK(!crashValid(&r), "zeros are not a record");
    r.kind = CRASH_HARDFAULT;
    r.pc = 0x0801A2B4;
    r.lr = 0x0801C0DF;
    r.psr = 0x61000000;
    r.sp = 0x2404F000;
    r.cfsr = 0x00008200;
    r.hfsr = 0x40000000;
    r.bfar = 0xC1000000;
    r.version = (1 << 8) | 14;
    CHECK(!crashValid(&r), "not sealed yet");
    crashSeal(&r);
    CHECK(crashValid(&r), "sealed record");

    char text[32];
    crashAlertText(&r, text, sizeof text);
    CHECK(!strcmp(text, "CRASH 1 AT 0801A2B4") && strlen(text) == 19, "[%s]", text);
    char line[200];
    const int len = crashLogLine(&r, line, sizeof line);
    CHECK(len > 0 && len < static_cast<int>(sizeof line) && strstr(line, "V1.14 kind=1 pc=0801A2B4 lr=0801C0DF") && strstr(line, "bfar=C1000000") && line[len - 1] == '\n', "[%s]", line);

    // Any changed field breaks the seal.
    for (size_t w = 1; w < sizeof(CrashRecord) / 4 - 1; w++) {
        CrashRecord c = r;
        reinterpret_cast<uint32_t*>(&c)[w] ^= 0x10;
        CHECK(!crashValid(&c), "field %zu changed", w);
    }
    CrashRecord c = r;
    c.kind = 9;
    c.check = crashCheck(&c);
    CHECK(!crashValid(&c), "unknown kind");
    crashClear(&r);
    CHECK(!crashValid(&r), "cleared");

    // Power-on noise: random RAM is never taken for a record, even with the magic in place.
    std::mt19937 rng(21);
    int taken = 0;
    for (int i = 0; i < 200000; i++) {
        CrashRecord n;
        for (size_t w = 0; w < sizeof n / 4; w++) reinterpret_cast<uint32_t*>(&n)[w] = rng();
        n.magic = CRASH_MAGIC;
        n.kind = 1 + rng() % 6;
        taken += crashValid(&n);
    }
    CHECK(taken == 0, "%d noise records accepted", taken);
    CHECK(sizeof(CrashRecord) <= 64, "fits the reserved 64 bytes: %zu", sizeof(CrashRecord));

    // Watchdog restart: the record carries the stage and the page, and is valid.
    {
        CrashRecord w;
        WdStage st = {WD_STAGE_SD, 0x16, 123456u, 0};
        crashFromWatchdog(&w, &st, NULL, (1u << 8) | 14u);
        CHECK(crashValid(&w) && w.kind == CRASH_WATCHDOG, "watchdog record valid");
        CHECK(w.pc == ((4u << 8) | 0x16u) && w.lr == 123456u, "stage and page: %08X", w.pc);
        char text[32];
        crashAlertText(&w, text, sizeof text);
        CHECK(std::string(text) == "CRASH 7 S04 P16 L00", "alert %s", text);
        st.spare = 995;
        crashFromWatchdog(&w, &st, NULL, (1u << 8) | 14u);
        crashAlertText(&w, text, sizeof text);
        CHECK(std::string(text) == "CRASH 7 S04 P16 LOV" && strlen(text) <= 19, "overload alert %s", text);
        st.spare = 412;
        crashFromWatchdog(&w, &st, NULL, (1u << 8) | 14u);
        crashAlertText(&w, text, sizeof text);
        CHECK(std::string(text) == "CRASH 7 S04 P16 L41", "load alert %s", text);
        st.spare = 0;
        crashFromWatchdog(&w, &st, NULL, (1u << 8) | 14u);
        st.spare = 987;
        crashFromWatchdog(&w, &st, NULL, (1u << 8) | 15u);
        CHECK(w.sp == 987 && crashValid(&w), "the audio load goes into the record");
        CHECK(watchdogReload(6) == 750 && watchdogReload(1000) == 4095, "reload %u", watchdogReload(6));
        CHECK(sizeof(WdStage) == 16 && WATCHDOG_STAGE_ADDRESS + sizeof(WdStage) <= CRASH_RECORD_ADDRESS, "stage block sits below the record");
        // The stall watch's block sits above the DTCM work memory (the linker stops it at 0x2001FF00) and below the stage block,
        // and a watchdog record carries what it saw.
        CHECK(sizeof(StallRecord) == 32 && STALL_ADDRESS >= 0x2001FF00u && STALL_ADDRESS + sizeof(StallRecord) <= WATCHDOG_STAGE_ADDRESS, "stall block between the work memory and the stage block");
        StallRecord sr = {STALL_MAGIC, 0x0802AB1Cu, 0x08011234u, 0x24001000u, 0, STALL_BY_TICK, 0, 0};
        st.spare = 241;
        crashFromWatchdog(&w, &st, &sr, (1u << 8) | 21u);
        char text2[40];
        crashAlertText(&w, text2, sizeof text2);
        CHECK(crashValid(&w) && w.psr == 0x0802AB1Cu && w.bfar == 0x08011234u && w.mmfar == 0x24001000u && w.sp == 241, "stall pc, lr and sp in the record");
        CHECK(std::string(text2) == "CRASH 7 S04 P16 #2AB1C" && strlen(text2) <= 22, "alert with the stall address: %s", text2);
        sr.magic = 0;
        crashFromWatchdog(&w, &st, &sr, (1u << 8) | 21u);
        crashAlertText(&w, text2, sizeof text2);
        CHECK(w.psr == 0 && std::string(text2) == "CRASH 7 S04 P16 L24", "an invalid stall block is ignored: %s", text2);
        sr.magic = STALL_MAGIC;
        sr.pc = 0;
        crashFromWatchdog(&w, &st, &sr, (1u << 8) | 21u);
        CHECK(w.psr == 0, "a stall block without a pc is ignored");
        char line[200];
        crashFromWatchdog(&w, &st, &(sr = StallRecord{STALL_MAGIC, 0x0802AB1Cu, 0x08011234u, 0x24001000u, 0, STALL_BY_TICK, 0, 0}), (1u << 8) | 21u);
        crashLogLine(&w, line, sizeof line);
        CHECK(strstr(line, "psr=0802AB1C") && strstr(line, "bfar=08011234"), "the log line has the stall pc and lr: %s", line);
        CHECK(strstr(line, "cfsr=00010000") && strstr(line, "hfsr=00000000"), "main loop, seen by the SysTick: %s", line);

        // Seen in an interrupt (TIM15 = IRQ 116, exception 132) by the audio interrupt, the audio at 23.4 %: "I" on the screen.
        sr = StallRecord{STALL_MAGIC, 0x0809EE86u, 0x0809EE00u, 0x2401FF00u, 132, STALL_BY_AUDIO, 234, 97};
        crashFromWatchdog(&w, &st, &sr, (1u << 8) | 25u);
        crashAlertText(&w, text2, sizeof text2);
        CHECK(std::string(text2) == "CRASH 7 S04 P16 I9EE86" && strlen(text2) <= 22, "alert for an interrupt: %s", text2);
        crashLogLine(&w, line, sizeof line);
        CHECK(strstr(line, "cfsr=61020084") && strstr(line, "hfsr=000000EA"), "the interrupt, the sampler, the share and the load in the log: %s", line);
        // The audio took the whole processor while the loop stood still: that is what the screen says.
        sr.load = 1004;
        crashFromWatchdog(&w, &st, &sr, (1u << 8) | 25u);
        crashAlertText(&w, text2, sizeof text2);
        CHECK(std::string(text2) == "CRASH 7 S04 P16 LOV" && w.psr == 0x0809EE86u, "audio overload during the stall: %s", text2);
    }

    // The stall watch (one sampler): it waits for 4 s of a pass count standing still, then captures every 50 ms; the loop
    // running again (or a count of 0: not started) clears it; an interrupt is only named when most looks found one.
    {
        StallWatch sw;
        memset(&sw, 0, sizeof sw);
        int ran = 0, captures = 0, waits = 0;
        // The loop runs: every look says so.
        for (uint32_t i = 1; i <= 100; i++) ran += (stallWatchLook(&sw, i, 1, 0, 4000, 50) == STALL_LOOK_RAN);
        CHECK(ran == 100, "a running loop clears: %d", ran);
        CHECK(stallWatchLook(&sw, 0, 1, 0, 4000, 50) == STALL_LOOK_RAN, "a pass count of 0 is not watched");
        // Stuck in the main loop at 1 ms a look: the first capture at 4 s, then one every 50 ms.
        stallWatchLook(&sw, 777, 1, 0, 4000, 50);
        int first = -1;
        for (int ms = 1; ms <= 6000; ms++) {
            const int r = stallWatchLook(&sw, 777, 1, 0, 4000, 50);
            if (r == STALL_LOOK_CAPTURE) {
                if (first < 0) first = ms;
                captures++;
            } else if (r == STALL_LOOK_WAIT) {
                waits++;
            }
        }
        CHECK(first == 4000 && captures == 41 && waits == 6000 - 41, "first %d, %d captures", first, captures);
        CHECK(stallWatchLook(&sw, 778, 1, 0, 4000, 50) == STALL_LOOK_RAN, "the loop runs again: cleared");
        // Stuck in the main loop while a short interrupt runs now and then: the looks that land in it are not captures.
        captures = 0;
        int inIrq = 0;
        for (int ms = 1; ms <= 6000; ms++) {
            const uint32_t exc = (ms % 7 == 0) ? 132u : 0u;
            const int r = stallWatchLook(&sw, 778, 1, exc, 4000, 50);
            if (r == STALL_LOOK_CAPTURE) {
                captures++;
                inIrq += (exc != 0);
            }
        }
        CHECK(captures >= 35 && inIrq == 0, "a passing interrupt is never named: %d captures, %d in it", captures, inIrq);
        // Stuck in an interrupt: named.
        stallWatchLook(&sw, 779, 1, 0, 4000, 50);
        captures = 0;
        inIrq = 0;
        for (int ms = 1; ms <= 6000; ms++) {
            const int r = stallWatchLook(&sw, 779, 1, 132u, 4000, 50);
            if (r == STALL_LOOK_CAPTURE) {
                captures++;
                inIrq++;
            }
        }
        CHECK(captures == 41 && inIrq == 41 && stallIrqShare(&sw) == 100, "a stuck interrupt is named: %d", captures);
        // An interrupt firing without end, the looks now and then finding the main loop between two runs (where it was
        // left): the interrupt is named, never the main loop's place.
        stallWatchLook(&sw, 781, 1, 0, 4000, 50);
        captures = 0;
        int inLoop = 0;
        for (int ms = 1; ms <= 6000; ms++) {
            const uint32_t exc = (ms % 4 == 0) ? 0u : 39u;
            if (stallWatchLook(&sw, 781, 1, exc, 4000, 50) == STALL_LOOK_CAPTURE) {
                captures++;
                inLoop += (exc == 0);
            }
        }
        CHECK(captures >= 35 && inLoop == 0 && stallIrqShare(&sw) == 75, "a storm is named: %d captures, %d of the loop, share %u", captures, inLoop, stallIrqShare(&sw));
        // The SysTick leaves the audio interrupt's record alone.
        StallRecord rec;
        memset(&rec, 0, sizeof rec);
        CHECK(stallTickMayWrite(&rec), "an empty record: the SysTick writes");
        rec.magic = STALL_MAGIC;
        rec.source = STALL_BY_TICK;
        CHECK(stallTickMayWrite(&rec), "its own: the SysTick writes");
        rec.source = STALL_BY_AUDIO;
        CHECK(!stallTickMayWrite(&rec), "the audio interrupt's: the SysTick leaves it");
        // In processor cycles (the audio sampler): 550 MHz, a block of 32 samples every 0.73 ms; 4 s is 2.2e9 cycles and no
        // sum wraps.
        const uint32_t perMs = 550000000u / 1000u, block = 399093u;
        stallWatchLook(&sw, 780, block, 0, 4000u * perMs, 50u * perMs);
        first = -1;
        captures = 0;
        for (int b = 1; b <= 8300; b++) {
            if (stallWatchLook(&sw, 780, block, 0, 4000u * perMs, 50u * perMs) == STALL_LOOK_CAPTURE) {
                if (first < 0) first = b;
                captures++;
            }
        }
        CHECK(first >= 5512 && first <= 5514 && captures >= 40 && captures <= 42, "cycles: first at block %d, %d captures", first, captures);
        // The time it stood still saturates instead of wrapping.
        for (int b = 0; b < 20000; b++) stallWatchLook(&sw, 780, block, 0, 4000u * perMs, 50u * perMs);
        CHECK(sw.still == 0xFFFFFFFFu, "saturates: %u", sw.still);
    }

    // The capture from a stack frame: pc and lr of the code interrupted, or HAL_Delay's caller in the main loop.
    {
        uint32_t frame[8] = {0, 0, 0, 0, 0, 0x08031235u, 0x0803ABCDu, 0x01000000u};  // thread mode
        StallRecord sr;
        memset(&sr, 0, sizeof sr);
        stallFill(&sr, frame, 0x24001F00u, 0, STALL_BY_TICK, 120, 3);
        CHECK(sr.magic == STALL_MAGIC && sr.pc == 0x0803ABCDu && sr.lr == 0x08031235u && sr.sp == 0x24001F00u && sr.exc == 0 && sr.load == 120 && sr.irqShare == 3, "main loop capture");
        stallFill(&sr, frame, 0x24001F00u, 0x0809EE87u, STALL_BY_TICK, 120, 3);
        CHECK(sr.pc == 0x0809EE86u && sr.lr == 0x0803ABCDu, "in HAL_Delay: the caller, then the wait loop");
        frame[7] = 0x01000084u;  // in IRQ 116
        stallFill(&sr, frame, 0x24001E00u, 0x0809EE87u, STALL_BY_AUDIO, 0, 100);
        CHECK(sr.pc == 0x0803ABCDu && sr.lr == 0x08031235u && sr.exc == 132 && sr.source == STALL_BY_AUDIO, "in an interrupt the main loop's HAL_Delay is not the place");
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
