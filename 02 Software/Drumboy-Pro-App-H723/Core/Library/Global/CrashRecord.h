// Crash record: what the processor was doing when the firmware crashed, kept across the reset and
// shown at the next power-on. Plain C (the fault handlers in stm32h7xx_it.c use it too) and
// hardware-free, so it can be tested on a PC (see 02 Software/tests).
//
// On a fault (HardFault, MemManage, BusFault, UsageFault, NMI) or Error_Handler, the handler fills
// a record at the top of the DTCM RAM, which neither the firmware nor the bootloader uses, and
// resets the processor: RAM keeps its content across a reset (not across power-off), so the
// firmware restarts by itself instead of staying frozen. At the end of start-up the firmware
// reads the record, appends it to System/Crash.log on the SD card and shows
// "CRASH k AT pppppppp" (k = kind, pppppppp = the address that crashed) until ADD or CLEAR.
//
// A second crash before the first record was read (a crash during start-up) does not reset
// again: the handler stays in its loop, as before V1.14, so the device can't reboot forever.
//
// A stall that is not a fault (a wait that never ends) is caught by the watchdog (kind 7): the
// main loop feeds the hardware watchdog every pass and writes what it is doing (a stage number,
// WdStage below) into DTCM RAM; if the loop stops for WATCHDOG_SECONDS the device restarts, and at
// start-up the record says "CRASH 7 S06 P18 L98": S = the stage the loop was in, P = the page (hex), L = the audio load in percent (LOV from 99 %),
// or, when the stall watch below saw the stuck code, "CRASH 7 S18 P0F #2AB1C" (the main loop) or "... I2AB1C" (an interrupt that never ended).
#ifndef __CRASHRECORD_H
#define __CRASHRECORD_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define CRASH_RECORD_ADDRESS 0x2001FFC0u  // top 64 bytes of DTCM RAM (0x20000000, 128 KB)
#define CRASH_MAGIC 0x43525348u           // "CRSH"
#define CRASH_CHECK_SEED 0xA5C35A3Cu

enum {
    CRASH_HARDFAULT = 1,
    CRASH_MEMMANAGE = 2,
    CRASH_BUSFAULT = 3,
    CRASH_USAGEFAULT = 4,
    CRASH_NMI = 5,
    CRASH_ERROR_HANDLER = 6,
    CRASH_WATCHDOG = 7,  // the main loop stopped for too long; the watchdog restarted the device
};

typedef struct {
    uint32_t magic;
    uint32_t kind;     // CRASH_*
    uint32_t pc;       // address that crashed (Error_Handler: who called it)
    uint32_t lr;       // return address of the function that crashed
    uint32_t psr;
    uint32_t sp;       // stack pointer at the fault
    uint32_t cfsr;     // fault status registers (SCB)
    uint32_t hfsr;
    uint32_t bfar;
    uint32_t mmfar;
    uint32_t version;  // (major << 8) | minor
    uint32_t check;    // crashCheck() of the fields above
} CrashRecord;

static inline uint32_t crashCheck(const CrashRecord* r_) {
    return CRASH_CHECK_SEED ^ r_->magic ^ r_->kind ^ (r_->pc << 1) ^ r_->lr ^ r_->psr ^ r_->sp ^ r_->cfsr ^ r_->hfsr ^ r_->bfar ^ r_->mmfar ^ r_->version;
}

// Seals a filled record (magic and check last, so a half-written one is never valid).
static inline void crashSeal(CrashRecord* r_) {
    r_->magic = CRASH_MAGIC;
    r_->check = crashCheck(r_);
}

// A record left by a crash (RAM after power-on holds noise: magic, kind and check must all fit).
static inline int crashValid(const CrashRecord* r_) {
    return (r_->magic == CRASH_MAGIC) && (r_->kind >= CRASH_HARDFAULT) && (r_->kind <= CRASH_WATCHDOG) && (r_->check == crashCheck(r_));
}

static inline void crashClear(CrashRecord* r_) {
    r_->magic = 0;
    r_->check = 0;
}

// The alert on screen: "CRASH 1 AT 0801A2B4" (19 characters).
static inline void crashAlertText(const CrashRecord* r_, char* out_, size_t size_) {
    if (r_->kind == CRASH_WATCHDOG) {
        // "CRASH 7 S06 P18 L98": S = the stage, P = the page (hex), L = the audio load in percent
        // (LOV when it was at or over 99 %: the audio engine starved the main loop). Shown on the
        // screen so the card need not be read.
        const unsigned long stage = (r_->pc >> 8) & 0xFF, page = r_->pc & 0xFF, load = r_->sp / 10;
        if ((r_->psr != 0) && (r_->hfsr >= 990)) {
            // The stall watch saw the audio engine take the whole processor while the loop stood still: that is the cause, the
            // code it interrupted (psr in System/Crash.log) only a bystander.
            snprintf(out_, size_, "CRASH 7 S%02lu P%02lX LOV", stage, page);
        } else if (r_->psr != 0) {
            // The stall watch saw where the code was stuck: "CRASH 7 S15 P16 #2AB1C" = flash address 0802AB1C in the main loop,
            // "I2AB1C" in an interrupt that never ended (the full address and the caller are in System/Crash.log: psr = pc, bfar = lr).
            snprintf(out_, size_, "CRASH 7 S%02lu P%02lX %c%05lX", stage, page, ((r_->cfsr & 0x1FFu) != 0) ? 'I' : '#', (unsigned long)(r_->psr & 0xFFFFFu));
        } else if (load >= 99) {
            snprintf(out_, size_, "CRASH 7 S%02lu P%02lX LOV", stage, page);
        } else {
            snprintf(out_, size_, "CRASH 7 S%02lu P%02lX L%02lu", stage, page, load);
        }
        return;
    }
    snprintf(out_, size_, "CRASH %lu AT %08lX", (unsigned long)r_->kind, (unsigned long)r_->pc);
}

// One line for System/Crash.log.
static inline int crashLogLine(const CrashRecord* r_, char* out_, size_t size_) {
    return snprintf(out_, size_, "V%lu.%02lu kind=%lu pc=%08lX lr=%08lX psr=%08lX sp=%08lX cfsr=%08lX hfsr=%08lX bfar=%08lX mmfar=%08lX\r\n",
                    (unsigned long)(r_->version >> 8), (unsigned long)(r_->version & 0xFF), (unsigned long)r_->kind, (unsigned long)r_->pc,
                    (unsigned long)r_->lr, (unsigned long)r_->psr, (unsigned long)r_->sp, (unsigned long)r_->cfsr, (unsigned long)r_->hfsr,
                    (unsigned long)r_->bfar, (unsigned long)r_->mmfar);
}

// Watchdog. The main loop writes where it is; DTCM RAM keeps it across the watchdog reset.
#define WATCHDOG_STAGE_ADDRESS 0x2001FFA0u  // 16 bytes below the crash record
#define WATCHDOG_SECONDS 6

enum WdStageCode {
    WD_STAGE_NONE = 0,
    WD_STAGE_INPUT = 1,      // keys and encoders
    WD_STAGE_SCREEN = 2,     // screen refresh
    WD_STAGE_VIEW = 3,       // a full-area view
    WD_STAGE_SD = 4,         // SD card maintenance
    WD_STAGE_RHYTHM = 5,
    WD_STAGE_MIXER = 6,
    WD_STAGE_AUTOSAVE = 7,
    WD_STAGE_MIDI = 8,
    WD_STAGE_TEST = 9,
    WD_STAGE_FILE = 10,      // loading or saving a file
    WD_STAGE_PRESET = 11,    // saving the system or encoder preset to the SD card
    WD_STAGE_CLIPBOARD = 12, // copy, paste and reset of LFOs, instruments and songs
    WD_STAGE_NAV = 13,       // long key navigation
    WD_STAGE_MIDITX = 14,    // MIDI out
    WD_STAGE_MIDIRX = 15,    // MIDI notes in
    WD_STAGE_TRANSPORT = 16, // MIDI transport and clock in
    WD_STAGE_SYNC = 17,      // sync in
    WD_STAGE_CC = 18,        // the MIDI controller (midi_serviceCc)
    WD_STAGE_LFO = 19,       // the LFOs on the filters (lfo_updateModules)
    WD_STAGE_SDTEST = 20,    // the SD card speed test (sdTest_run, SdTest.h)
    WD_STAGE_STEMS = 21,     // the stems' files: made at the start of a take, cut and finished at its end (StemRecorder.h)
};

typedef struct {
    uint32_t stage;  // WdStageCode
    uint32_t menu;   // page being shown
    uint32_t loops;  // main loop passes since power-on
    uint32_t spare;  // the audio load (the CPU bar) in tenths of a percent, as last shown
} WdStage;

// The stall watch: where the code was when the main loop stopped for 4 s. Two samplers look at the loop's pass count
// (WdStage.loops) and, once it has stood still for STALL_AFTER_MS, copy the program counter and the link register of the
// code they interrupted here, every 50 ms, until the watchdog restarts the device; the loop running again clears it.
//  - the SysTick interrupt, every millisecond. It has the lowest priority, so it only ever interrupts the main loop: an
//    interrupt that never ends stops it too (and the HAL's clock with it);
//  - the audio interrupt (DMA1 stream 2, the highest priority), every block: it interrupts anything, so it also sees an
//    interrupt that never ends or keeps firing (exc = its exception number), and it notes the audio load during the stall (an
//    audio engine that takes the whole processor starves the loop without anything being stuck). It names an interrupt when
//    most of its looks during the stall found one running, the main loop otherwise; the SysTick, which cannot tell, then
//    leaves its record alone.
// At a watchdog restart the record holds it: psr = pc, bfar = lr, mmfar = sp, cfsr = exc | (source << 16) | (the share of
// the looks that found an interrupt running, percent, << 24), hfsr = the audio load during the stall in tenths of a
// percent, so System/Crash.log names the code that hung:
// arm-none-eabi-addr2line -f -C -e build/app.elf 0xPC (the screen shows the low 20 bits: CRASH 7 S15 P16 #2AB1C).
// When the loop is stuck in HAL_Delay the pc is HAL_Delay's caller (the return address) and lr the wait loop (since V1.25).
// The watch starts at the end of start-up (StallArmed, set when the last record has been read): until 2026-12-16 it ran
// from the first tick, and after a watchdog restart the pass count left in RAM looked like a loop standing still for the
// whole start-up, so the record of the stall was wiped and replaced by start-up's last HAL_Delay (every "#" address of
// V1.24 and V1.25 was start-up's, not the stall's).
#define STALL_ADDRESS 0x2001FF80u  // 32 bytes below the stage block (the DTCM work memory ends below 0x2001FF00)
#define STALL_MAGIC 0x53544C4Cu  // "STLL"
#define STALL_AFTER_MS 4000u
#define STALL_EVERY_MS 50u
enum { STALL_BY_TICK = 1, STALL_BY_AUDIO = 2 };
typedef struct {
    uint32_t magic;   // STALL_MAGIC when the rest is valid
    uint32_t pc;
    uint32_t lr;
    uint32_t sp;
    uint32_t exc;     // the exception the code was in: 0 = the main loop, 16 + n = interrupt n
    uint32_t source;  // STALL_BY_TICK or STALL_BY_AUDIO
    uint32_t load;    // the audio load during the stall, tenths of a percent (0 = not known)
    uint32_t irqShare;  // the share of the looks during the stall that found an interrupt running, percent
} StallRecord;

// One sampler's state: what it saw at its last look. Time is in the sampler's own unit (ms, processor cycles).
typedef struct {
    uint32_t lastLoops;
    uint32_t still;         // how long the pass count has stood still
    uint32_t sinceCapture;  // since the last capture
    uint32_t looks;         // looks since the count stood still
    uint32_t irqLooks;      // of them, those that found an interrupt running
    uint32_t captured;      // a capture was made in this stall
} StallWatch;

enum { STALL_LOOK_WAIT = 0, STALL_LOOK_RAN = 1, STALL_LOOK_CAPTURE = 2 };

static inline uint32_t stallAdd(uint32_t a_, uint32_t b_) { return (a_ + b_ < a_) ? 0xFFFFFFFFu : (a_ + b_); }

// The share of the looks during this stall that found an interrupt running, percent.
static inline uint32_t stallIrqShare(const StallWatch* w_) { return (w_->looks == 0u) ? 0u : (uint32_t)(((uint64_t)w_->irqLooks * 100u) / w_->looks); }

// A look: loops_ = the pass count now, dt_ = the time since the last look, exc_ = the exception the sampler interrupted.
// STALL_LOOK_RAN: the loop ran (or has not started: loops_ 0), the record is cleared. STALL_LOOK_CAPTURE: copy the
// interrupted code now. Only a look of the kind most looks of this stall found is captured: with the main loop stuck, a short
// interrupt that happened to be running is not named; with an interrupt stuck or firing without end, the main loop's place
// (where it was left) is not either.
static inline int stallWatchLook(StallWatch* w_, uint32_t loops_, uint32_t dt_, uint32_t exc_, uint32_t after_, uint32_t every_) {
    if ((loops_ != w_->lastLoops) || (loops_ == 0u)) {
        w_->lastLoops = loops_;
        w_->still = 0;
        w_->sinceCapture = 0;
        w_->looks = 0;
        w_->irqLooks = 0;
        w_->captured = 0;
        return STALL_LOOK_RAN;
    }
    w_->still = stallAdd(w_->still, dt_);
    w_->sinceCapture = stallAdd(w_->sinceCapture, dt_);
    if (w_->looks < 0x7FFFFFFFu) {
        w_->looks++;
        if (exc_ != 0u) w_->irqLooks++;
    }
    if (w_->still < after_) return STALL_LOOK_WAIT;
    if (w_->captured && (w_->sinceCapture < every_)) return STALL_LOOK_WAIT;
    const int mostlyIrq = (w_->irqLooks * 2u) > w_->looks;
    if (mostlyIrq != (exc_ != 0u)) return STALL_LOOK_WAIT;
    w_->captured = 1;
    w_->sinceCapture = 0;
    return STALL_LOOK_CAPTURE;
}

// The SysTick only sees the main loop: it leaves a record the audio interrupt made in this stall alone.
static inline int stallTickMayWrite(const StallRecord* s_) { return !((s_->magic == STALL_MAGIC) && (s_->source == STALL_BY_AUDIO)); }

// The capture from an exception stack frame (r0..r3, r12, lr, pc, xpsr): pc and lr of the interrupted code, or, in the main
// loop waiting in HAL_Delay, its caller (delayCaller_, 0 when not waiting) and the wait loop. magic last.
static inline void stallFill(volatile StallRecord* s_, const uint32_t* frame_, uint32_t sp_, uint32_t delayCaller_, uint32_t source_, uint32_t load_, uint32_t irqShare_) {
    const uint32_t exc = frame_[7] & 0x1FFu;
    const int inDelay = (exc == 0u) && (delayCaller_ != 0u);
    s_->magic = 0;
    s_->pc = inDelay ? (delayCaller_ & ~1u) : frame_[6];
    s_->lr = inDelay ? frame_[6] : frame_[5];
    s_->sp = sp_;
    s_->exc = exc;
    s_->source = source_;
    s_->load = load_;
    s_->irqShare = irqShare_;
    s_->magic = STALL_MAGIC;
}

// The record a watchdog restart leaves: pc = (stage << 8) | menu so the screen shows it. s_ may be NULL.
static inline void crashFromWatchdog(CrashRecord* r_, const WdStage* w_, const StallRecord* s_, uint32_t version_) {
    r_->magic = 0;
    r_->kind = CRASH_WATCHDOG;
    r_->pc = ((w_->stage & 0xFFFFu) << 8) | (w_->menu & 0xFFu);
    r_->lr = w_->loops;
    const int stalled = (s_ != NULL) && (s_->magic == STALL_MAGIC) && (s_->pc != 0);
    r_->psr = stalled ? s_->pc : 0;  // where the code was stuck (0 = not seen)
    r_->sp = w_->spare;  // the audio load as the CPU bar last showed it: near 1000 means the audio starved the loop
    r_->cfsr = stalled ? ((s_->exc & 0x1FFu) | ((s_->source & 0xFFu) << 16) | (((s_->irqShare > 100u) ? 100u : s_->irqShare) << 24)) : 0;
    r_->hfsr = stalled ? s_->load : 0;
    r_->bfar = stalled ? s_->lr : 0;
    r_->mmfar = stalled ? s_->sp : 0;
    r_->version = version_;
    crashSeal(r_);
}

// Independent watchdog reload for a timeout: LSI is about 32 kHz, prescaler 256 -> 125 Hz.
static inline uint32_t watchdogReload(uint32_t seconds_) {
    const uint32_t r = seconds_ * 125u;
    return (r > 4095u) ? 4095u : r;
}

// The capture itself (stm32h7xx_it.c): fills the record from an exception stack frame and resets.
#ifdef __cplusplus
extern "C" {
#endif
void Crash_Capture(uint32_t* frame, uint32_t kind);
extern volatile uint32_t StallArmed;  // stm32h7xx_it.c: the stall watch runs (set at the end of start-up)
uint32_t stallAudioLoad(void);        // the audio load since the CPU bar last read it, tenths of a percent (main.cpp)
#ifdef __cplusplus
}
#endif

#endif
