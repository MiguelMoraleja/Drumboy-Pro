// The numbers of the REVERB and DELAY views (V1.25, owner 2026-12-14, moved forward from sprint 6 "Views"): the full-area views of
// the REVERB page (both pages, every type) and of the EFFECT pages while the effect is a DELAY. Hardware-free so it can be tested on
// a PC (02 Software/tests, test_fxview); FxScreens.h draws what this computes.
//
// REVERB: the tail after a click, as two lines in dB against time: the lows (250 Hz) and the highs (4 kHz). Each line starts after
// PREDELAY and the engine's first pass, at the level the input filters leave (LOW CUT, the SPRING's transducer band and TONE), and
// falls at the rate the engine's loop gives: a loop of length tau that keeps g of what goes round falls 60 dB in 3 tau / -log10(g).
// ROOM: eight combs (Freeverb) with feedback and a one-pole damping in the loop; SPRING: the round trip of the springs (the delay
// and the dispersion's own delay at that frequency), the loop gain and its loss lowpass; SPACE: the decay the engine is set to, per
// line (SpaceReverb.h). The SPRING also shows its round trip (the "boing" rate) as ticks. test_fxview runs the engines on a click
// and checks the lines against what they measure.
//
// DELAY: the repeats after one hit as bars on a beat grid: repeat n comes n echo times later at LEVEL x WET x FEEDBACK^(n-1),
// and each pass through the loop's damping lowpass takes more of the highs off.
//
// Both: live meters of what goes in and what comes back (the return without the dry), dBFS, with a peak hold.
#ifndef __FXVIEW_H
#define __FXVIEW_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "FixedText.h"
#include "ReverbTypes.h"

// The views' code is drawn a few times a second while a knob turns: it is kept small (one copy, optimised for size), not fast.
#define FVSMALL __attribute__((noinline, optimize("Os")))

const float kFvRate = 44100.0f;
const float kFvLowHz = 250.0f;     // the lows line
const float kFvHighHz = 4000.0f;   // the highs line
const float kFvRangeDb = 60.0f;    // the plots show 0 to -60 dB
const float kFvForever = 99.0f;    // a T60 for a loop that does not die (a boosted delay)
const float kFvSilentDb = -200.0f; // nothing there

// Geometry (the lane area is x 20..939, y 131..439).
const uint16_t kFvTitleX = 28, kFvTitleY = 138;
const uint16_t kFvInfoX = 28, kFvInfoY = 160;
const uint16_t kFvPlotX = 64, kFvPlotY = 184, kFvPlotW = 720, kFvPlotH = 214;  // the plot's bottom row is 397
const uint16_t kFvDbLabelX = 58;                                               // the dB labels end here (right aligned)
const uint16_t kFvScaleY = 403;                                                // the time labels under the plot
const uint16_t kFvCaptionY = 424;
const uint16_t kFvMeterX = 824, kFvMeterW = 28, kFvMeterStep = 58;             // IN at 824, OUT at 882
const uint16_t kFvMeterLabelY = 173, kFvMeterValueY = 403;

// ---- shared ---------------------------------------------------------------------------------------------------------------

inline float fvClamp(float v_, float lo_, float hi_) { return !(v_ >= lo_) ? lo_ : ((v_ > hi_) ? hi_ : v_); }

inline float fvDb(float gain_) { return (gain_ > 1.0e-10f) ? 20.0f * log10f(gain_) : kFvSilentDb; }

// The row of a level on a plot or a meter: 0 dB at the top, -60 dB on the bottom row.
inline uint16_t fvYOfDb(float db_) {
    const float d = fvClamp(db_, -kFvRangeDb, 0.0f);
    return static_cast<uint16_t>(kFvPlotY + static_cast<uint16_t>((-d / kFvRangeDb) * static_cast<float>(kFvPlotH - 1) + 0.5f));
}

inline float fvOmega(float hz_) { return 6.2831853f * hz_ / kFvRate; }

// |H| of the one-pole lowpass y += c (x - y) at hz_.
inline float fvOnePoleMag(float c_, float hz_) {
    const float c = fvClamp(c_, 0.0f, 1.0f), p = 1.0f - c, w = fvOmega(hz_);
    const float den = sqrtf(fvClamp(1.0f - 2.0f * p * cosf(w) + p * p, 1.0e-12f, 16.0f));
    return c / den;
}

// The coefficient of that lowpass for a corner at hz_ (SpringReverb.h, onePole).
inline float fvOnePoleCoef(float hz_) { return 1.0f - expf(-6.2831853f * fvClamp(hz_, 1.0f, 0.45f * kFvRate) / kFvRate); }

// |H| of the 12 dB Butterworth high-pass (LOW CUT, Q 0.707) with its corner at fc_; fc_ 0 is OFF.
inline float fvHighPass2Mag(float fc_, float hz_) {
    if (!(fc_ > 0.0f)) return 1.0f;
    const float r = hz_ / fc_, r4 = r * r * r * r;
    return sqrtf(r4 / (1.0f + r4));
}

// The delay of a first-order allpass section (a + z^-1) / (1 + a z^-1) at hz_, in samples.
inline float fvAllpassDelay(float a_, float hz_) {
    const float den = 1.0f + 2.0f * a_ * cosf(fvOmega(hz_)) + a_ * a_;
    return (den > 1.0e-6f) ? (1.0f - a_ * a_) / den : 0.0f;
}

// How long a loop of tau_ seconds that keeps gain_ of what goes round takes to fall 60 dB.
inline float fvLoopT60(float tau_, float gain_) {
    if (!(gain_ < 0.99999f)) return kFvForever;
    if (!(gain_ > 1.0e-6f) || !(tau_ > 0.0f)) return 0.0f;
    const float t = 3.0f * tau_ / -log10f(gain_);
    return (t > kFvForever) ? kFvForever : t;
}

// ---- REVERB -----------------------------------------------------------------------------------------------------------------

// The ROOM's combs and their mean length (Global.h, struct Reverb: comb1Size .. comb8Size; test_reverbtypes' RoomRef has them too).
const uint16_t kFvRoomComb[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};

struct FvTail {
    float preSec;      // PREDELAY
    float firstSec;    // the engine's first pass, after the pre-delay
    float startDb[2];  // the lows' and the highs' level when the tail starts, against the input (the input filters)
    float t60[2];      // seconds to fall 60 dB: lows, highs
    float boingSec;    // the SPRING's round trip at the lows (its repeats); 0 for the others
};

// The ROOM (Global.h: updateFeedback, updateDamping; processReverbComb): per comb, what goes round is feedback x the damping lowpass
// filterState = out (1 - d1) + filterState d1.
FVSMALL inline FvTail fvRoomTail(const ReverbSet& s_) {
    FvTail t;
    const float fb = 0.70f + reverbUnit(s_.size) * 0.15f + reverbUnit(s_.decay) * 0.13f;
    const float d1 = 0.05f + reverbUnit(s_.damping) * 0.45f;
    const float hz[2] = {kFvLowHz, kFvHighHz};
    for (uint8_t k = 0; k < 2; k++) {
        // each comb falls at its own rate; the tail is their sum, which the slower (longer) ones carry: the mean of the rates
        float rate = 0.0f;  // dB per second
        for (uint8_t c = 0; c < 8; c++) {
            const float tau = static_cast<float>(kFvRoomComb[c]) / kFvRate;
            rate += 20.0f * log10f(fb * fvOnePoleMag(1.0f - d1, hz[k])) / tau;
        }
        rate /= 8.0f;
        t.t60[k] = (rate < -0.6f) ? -kFvRangeDb / rate : kFvForever;
        t.startDb[k] = 0.0f;
    }
    t.firstSec = static_cast<float>(kFvRoomComb[0]) / kFvRate;
    t.boingSec = 0.0f;
    t.preSec = 0.0f;
    return t;
}

// The SPRING (SpringReverb.h): the loop is the delay, `stages` allpass sections, the loss lowpass and the gain; the input goes through
// the transducer's band (a high-pass at inHpHz, a lowpass at inLpHz: TONE).
FVSMALL inline FvTail fvSpringTail(const ReverbSet& s_) {
    FvTail t;
    const SpringSettings sp = springFromSet(s_);
    const float a = fvClamp(sp.disp, -0.95f, -0.05f);
    const float g = fvClamp(sp.loopGain, 0.0f, 0.99f);
    const float loss = fvOnePoleCoef(sp.lossHz), inLp = fvOnePoleCoef(sp.inLpHz), inHp = fvOnePoleCoef(sp.inHpHz);
    const float len = 0.5f * (static_cast<float>(sp.loopLen[0]) + static_cast<float>(sp.loopLen[1]));
    const float hz[2] = {kFvLowHz, kFvHighHz};
    for (uint8_t k = 0; k < 2; k++) {
        const float trip = (len + static_cast<float>(sp.stages) * fvAllpassDelay(a, hz[k])) / kFvRate;
        t.t60[k] = fvLoopT60(trip, g * fvOnePoleMag(loss, hz[k]));
        // the band: lowpass, then the high-pass that takes the lowpass's own low part away (x - lp(x))
        const float lpMag = fvOnePoleMag(inLp, hz[k]);
        const float hpLow = fvOnePoleMag(inHp, hz[k]);  // the part the high-pass removes, roughly in phase at these frequencies
        const float hpMag = sqrtf(fvClamp(1.0f - hpLow * hpLow, 0.0f, 1.0f));
        t.startDb[k] = fvDb(lpMag * hpMag);
        if (k == 0) {
            t.boingSec = trip;
            t.firstSec = trip;
        }
    }
    t.preSec = 0.0f;
    return t;
}

// The SPACE (SpaceReverb.h): every line loses the same dB per second at DC (the decay set); the highs follow each line's lowpass.
FVSMALL inline FvTail fvSpaceTail(const ReverbSet& s_) {
    FvTail t;
    const SpaceSettings sp = spaceFromSet(s_);
    const float scale = SpaceReverb::clampScale(sp.sizeScale);
    const float rtLow = !(sp.decaySec > 0.05f) ? 0.05f : sp.decaySec;
    const float ratio = !(sp.highRatio > 0.02f) ? 0.02f : ((sp.highRatio > 1.0f) ? 1.0f : sp.highRatio);
    const float hz[2] = {kFvLowHz, kFvHighHz};
    for (uint8_t k = 0; k < 2; k++) {
        float rate = 0.0f;
        for (uint8_t i = 0; i < kSpaceLines; i++) {
            const float tau = static_cast<float>(kSpaceLayout.line[i]) * scale / kFvRate;
            const float gDc = powf(10.0f, -3.0f * tau / rtLow);
            const float gNy = powf(10.0f, -3.0f * tau / (rtLow * ratio));
            const float r = gNy / gDc, p = (1.0f - r) / (1.0f + r);
            rate += 20.0f * log10f(gDc * fvOnePoleMag(1.0f - p, hz[k])) / tau;
        }
        rate /= static_cast<float>(kSpaceLines);
        t.t60[k] = (rate < -0.6f) ? -kFvRangeDb / rate : kFvForever;
        t.startDb[k] = 0.0f;
    }
    t.firstSec = static_cast<float>(kSpaceLayout.line[0]) * scale / kFvRate;
    t.boingSec = 0.0f;
    t.preSec = 0.0f;
    return t;
}

// The tail of a type with its settings, PREDELAY (seconds) and LOW CUT (Hz, 0 = OFF).
FVSMALL inline FvTail fvReverbTail(uint8_t type_, const ReverbSet& s_, float preDelaySec_, float lowCutHz_) {
    FvTail t = (type_ == REVERB_SPRING) ? fvSpringTail(s_) : ((type_ == REVERB_SPACE) ? fvSpaceTail(s_) : fvRoomTail(s_));
    t.preSec = fvClamp(preDelaySec_, 0.0f, 1.0f);
    t.startDb[0] += fvDb(fvHighPass2Mag(lowCutHz_, kFvLowHz));
    t.startDb[1] += fvDb(fvHighPass2Mag(lowCutHz_, kFvHighHz));
    return t;
}

// The level of line k_ (0 lows, 1 highs) at time t_ after the click; kFvSilentDb before the tail starts.
inline float fvTailDb(const FvTail& t_, uint8_t k_, float sec_) {
    const float start = t_.preSec + t_.firstSec;
    if (sec_ < start) return kFvSilentDb;
    const float t60 = t_.t60[k_ & 1];
    if (!(t60 > 0.001f)) return kFvSilentDb;
    return t_.startDb[k_ & 1] - kFvRangeDb * (sec_ - start) / t60;
}

// The plot's length: 3, 6 or 12 seconds, the shortest that holds the lows' fall to -60 dB (a longer tail runs off the end of 12 s).
inline float fvTailSpan(const FvTail& t_) {
    const float need = t_.preSec + t_.firstSec + t_.t60[0];
    return (need <= 3.0f) ? 3.0f : ((need <= 6.0f) ? 6.0f : 12.0f);
}

// A T60 as text: "1.77 S", "12.4 S", "NO END".
inline void fvSecondsText(float sec_, char* out_, size_t size_) {
    if (!(sec_ < kFvForever)) {
        snprintf(out_, size_, "NO END");
        return;
    }
    char n[16];
    fixedText(n, sizeof n, sec_, (sec_ < 10.0f) ? 2 : 1);
    snprintf(out_, size_, "%s S", n);
}

// The line under the title: how long the tail lasts, then what shapes it.
FVSMALL inline void fvReverbInfo(const FvTail& t_, uint16_t lowCutHz_, uint8_t wet_, bool dub_, char* out_, size_t size_) {
    char lo[12], hi[12], cut[16];
    fvSecondsText(t_.t60[0], lo, sizeof lo);
    fvSecondsText(t_.t60[1], hi, sizeof hi);
    if (lowCutHz_ == 0) snprintf(cut, sizeof cut, "OFF");
    else snprintf(cut, sizeof cut, "%u HZ", static_cast<unsigned>(lowCutHz_));
    snprintf(out_, size_, "TO -60 DB: LOWS %s  HIGHS %s   PREDELAY %u MS   LOW CUT %s   WET %u%s", lo, hi, static_cast<unsigned>(t_.preSec * 1000.0f + 0.5f), cut,
             static_cast<unsigned>(wet_), dub_ ? " +12 DB DUB" : "");
}

// ---- DELAY ------------------------------------------------------------------------------------------------------------------

const uint8_t kFvMaxRepeats = 16;
const float kFvMaxSpanBeats = 16.0f;

struct FvDelayIn {
    float beats;         // the echo time in beats (quarter notes): TIME's table value (Global.h, kDelayTimeDataLibrary)
    uint16_t tempo;      // BPM
    float level;         // what goes into the loop (LEVEL; in DUB mode effect 1 takes all of the send)
    float loopGain;      // FEEDBACK + the X-Y pad's boost
    float dampingAlpha;  // the loop's lowpass, y += alpha (x - y) (Delay::dampingAlpha)
    float wet, dry;      // 0..1 (dry: 0 in DUB mode)
};

struct FvRepeats {
    uint8_t count;                    // repeats shown
    float db[2][kFvMaxRepeats];       // lows, highs of repeat 1..count
    float dryDb;                      // the hit itself (kFvSilentDb when the dry is off)
    float stepBeats, spanBeats;       // the echo time and the plot's length, in beats
    float lagSec;                     // the echo time
};

// What the delay gives back after one hit (Controller::processAudioEffectHelper, EF_DELAY): the hit goes into the line at LEVEL; every
// echo time it comes out at WET and goes round again at FEEDBACK through the damping lowpass.
FVSMALL inline FvRepeats fvDelayRepeats(const FvDelayIn& in_) {
    FvRepeats r;
    const uint16_t tempo = (in_.tempo == 0) ? 1 : in_.tempo;
    r.stepBeats = fvClamp(in_.beats, 1.0f / 64.0f, 4.0f);
    r.lagSec = r.stepBeats * 60.0f / static_cast<float>(tempo);
    r.dryDb = fvDb(in_.dry);
    const float hz[2] = {kFvLowHz, kFvHighHz};
    float mag[2];
    for (uint8_t k = 0; k < 2; k++) mag[k] = fvOnePoleMag(in_.dampingAlpha, hz[k]);
    const float g = fvClamp(in_.loopGain, 0.0f, 4.0f);
    uint8_t most = kFvMaxRepeats;
    while ((most > 1) && ((static_cast<float>(most) + 0.5f) * r.stepBeats > kFvMaxSpanBeats)) most--;
    r.count = 0;
    float amp[2] = {in_.level * in_.wet * mag[0], in_.level * in_.wet * mag[1]};
    for (uint8_t n = 0; n < most; n++) {
        for (uint8_t k = 0; k < 2; k++) {
            // past a loop gain of 1 the loop is soft-clipped: it holds near full scale instead of growing
            r.db[k][n] = (amp[k] > 1.0f) ? 0.0f : fvDb(amp[k]);
            amp[k] = fvClamp(amp[k] * g * mag[k], 0.0f, 2.0f);
        }
        r.count = static_cast<uint8_t>(n + 1);
        if (r.db[0][n] < -kFvRangeDb) break;  // the first one under the plot ends it
    }
    for (uint8_t n = r.count; n < kFvMaxRepeats; n++) r.db[0][n] = r.db[1][n] = kFvSilentDb;
    const float need = (static_cast<float>(r.count) + 0.5f) * r.stepBeats;
    r.spanBeats = (need <= 1.0f) ? 1.0f : ((need <= 2.0f) ? 2.0f : ((need <= 4.0f) ? 4.0f : ((need <= 8.0f) ? 8.0f : 16.0f)));
    return r;
}

// The note an echo time is, in 4/4: TIME's table (1/8 .. 1/1 of a beat) is a 32nd note to a quarter note.
inline const char* fvDelayNote(uint8_t timeIndex_) {
    static const char* const kNote[6] = {"A 32ND", "A 16TH TRIPLET", "A 16TH", "AN 8TH TRIPLET", "AN 8TH", "A QUARTER NOTE"};
    return kNote[(timeIndex_ < 6) ? timeIndex_ : 0];
}

// The title: "EFFECT 1  DELAY 1/4: A 16TH, 125 MS AT 120 BPM" (timeName_ is TIME as the page shows it).
FVSMALL inline void fvDelayTitle(uint8_t effect_, const FvRepeats& r_, const char* timeName_, uint8_t timeIndex_, uint16_t tempo_, char* out_, size_t size_) {
    snprintf(out_, size_, "EFFECT %u  DELAY %s: %s, %u MS AT %u BPM", static_cast<unsigned>(effect_ + 1), timeName_, fvDelayNote(timeIndex_),
             static_cast<unsigned>(r_.lagSec * 1000.0f + 0.5f), static_cast<unsigned>(tempo_));
}

// The line under the title. dub_: DUB mode (the effects' dry is off); deskLevel_: the level is the desk's (DUB mode, effect 1: all of
// the send goes in, LEVEL is not used); pingPong_ is the ping-pong width in % (0: none, or not this effect).
FVSMALL inline void fvDelayInfo(uint8_t feedback_, bool boost_, uint8_t damping_, uint8_t levelShown_, bool deskLevel_, uint8_t wet_, uint8_t dry_, bool dub_, uint8_t pingPong_, char* out_,
                        size_t size_) {
    char fb[16];
    if (boost_) snprintf(fb, sizeof fb, "%u + BOOST", static_cast<unsigned>(feedback_));
    else snprintf(fb, sizeof fb, "%u", static_cast<unsigned>(feedback_));
    char dry[8];
    if (dub_) snprintf(dry, sizeof dry, "OFF");  // DUB mode: the effects get only the sends
    else snprintf(dry, sizeof dry, "%u", static_cast<unsigned>(dry_));
    char tail[24] = "";
    if (pingPong_ > 0) snprintf(tail, sizeof tail, "   PING-PONG %u", static_cast<unsigned>(pingPong_));
    snprintf(out_, size_, "FEEDBACK %s   DAMPING %u   LEVEL %u%s   WET %u   DRY %s%s", fb, static_cast<unsigned>(damping_), static_cast<unsigned>(levelShown_), deskLevel_ ? " DUB" : "",
             static_cast<unsigned>(wet_), dry, tail);
}

// ---- the live meters ---------------------------------------------------------------------------------------------------------
// A peak (linear, full scale 1) shown in dBFS: rises at once, falls 24 dB a second; the hold mark stays 1.5 s, then follows it down.
struct FvMeter {
    float shownDb = kFvSilentDb;
    float holdDb = kFvSilentDb;
    uint32_t holdMs = 0;
};

FVSMALL inline void fvMeterUpdate(FvMeter& m_, float peak_, uint32_t nowMs_, uint32_t elapsedMs_) {
    const float db = fvClamp(fvDb(peak_), -kFvRangeDb - 1.0f, 12.0f);
    const float fallen = m_.shownDb - 0.024f * static_cast<float>(elapsedMs_);
    m_.shownDb = (db > fallen) ? db : ((fallen < -kFvRangeDb - 1.0f) ? -kFvRangeDb - 1.0f : fallen);
    if ((m_.shownDb >= m_.holdDb) || ((nowMs_ - m_.holdMs) > 1500u)) {
        m_.holdDb = m_.shownDb;
        if (db >= m_.shownDb) m_.holdMs = nowMs_;
    }
}

// What a meter shows, as one number: it is redrawn only when this changes.
inline uint32_t fvMeterKey(const FvMeter& m_, bool on_) {
    const uint32_t a = fvYOfDb(m_.shownDb), b = fvYOfDb(m_.holdDb);
    const int32_t tenths = static_cast<int32_t>(fvClamp(m_.holdDb, -99.0f, 12.0f) * 10.0f);
    return (a << 20) ^ (b << 10) ^ static_cast<uint32_t>(tenths + 1000) ^ (on_ ? 0x80000000u : 0u);
}

// The number under a meter: the hold, "-18.5", "+0.4", or "---" under -60 dB.
inline void fvMeterText(const FvMeter& m_, char* out_, size_t size_) {
    if (m_.holdDb < -kFvRangeDb) snprintf(out_, size_, "---");
    else fixedText(out_, size_, m_.holdDb, 1, true);
}

#endif
