// MIDI control change input: the nanoKONTROL Studio (or any controller) on the DUB mixer. Hardware-free so
// it can be tested on a PC (02 Software/tests, test_midicc); the Controller applies what this decides.
//
// The numbers are the nanoKONTROL Studio's own (read from the unit, no editor needed) and the channel does not
// matter: a control change on any channel counts (notes keep the channel set on the MIDI page).
// Eight strips of the Studio control eight of the thirteen columns of the dub desk: the ten layers, then the
// ECHO and the VERB return and the LINE IN. TRACK < and > slide the eight strips along the thirteen columns.
//
//   control            CC                  on a layer column          on the ECHO column   on the VERB column
//   fader 1..8         2 3 4 5 6 8 9 12    LEVEL                      echo WET             reverb WET
//   knob 1..8          13..20              ECHO send                  echo FEEDBACK        reverb DECAY
//   M button 1..8      21..28              mute (a press toggles)     -                    -
//   TRACK <  and  >    60, 61              the strips move one column
//   S button 1..8      29 30 31 33..37     ECHO throw while held      -                    -
//   R button 1..8      38..45              VERB throw while held      -                    -
//   jog wheel          86                  the cutoff of Filter 1, the dub filter (V1.22; it was the echo TIME in V1.21)
// The S, R and wheel numbers were read from the owner's unit (V1.21); the SELECT buttons (46..53) are not used and the
// unit has no X-Y pad. The numbers are corrected at one place, here; the DUB desk shows the last controller message
// ("CC 37 127") for a few seconds so they can be read off the Drumboy itself.
//
// A moving fader sends hundreds of messages a second, and the receive interrupt only keeps the latest
// value of each controller (CcTable); the main loop applies it once per pass. After the strips moved, or at
// the start, a fader does not match what the screen shows: it takes over only when it reaches the shown
// value (CcTakeover), so a level never jumps.
#ifndef __MIDICC_H
#define __MIDICC_H

#include <math.h>
#include <stdint.h>

const uint8_t kCcStrips = 8;        // the controller's strips
const uint8_t kCcColumns = 13;      // the desk's columns: ten layers, ECHO, VERB, LINE IN
const uint8_t kCcMaxWindow = kCcColumns - kCcStrips;
const uint8_t kCcFader[kCcStrips] = {2, 3, 4, 5, 6, 8, 9, 12};  // the faders are not consecutive
const uint8_t kCcKnobBase = 13, kCcMuteBase = 21;               // knobs 13..20, M buttons 21..28
const uint8_t kCcTrackPrev = 60, kCcTrackNext = 61;
const uint8_t kCcSolo[kCcStrips] = {29, 30, 31, 33, 34, 35, 36, 37};  // the S buttons (CC 32 is not used), read from the unit
const uint8_t kCcRecBase = 38;                                  // R buttons 38..45 (the throws; the Select buttons 46..53 are not used)
const uint8_t kCcJog = 86;                                      // the jog wheel (the large disc)

enum CcKind : uint8_t { CC_NONE = 0, CC_FADER, CC_KNOB, CC_MUTE, CC_TRACK_PREV, CC_TRACK_NEXT, CC_SOLO, CC_REC, CC_JOG };

struct CcControl {
    CcKind kind;
    uint8_t strip;  // 0..7 for a fader, a knob and a mute button
};

inline CcControl ccDecode(uint8_t cc_) {
    for (uint8_t s = 0; s < kCcStrips; s++) {
        if (cc_ == kCcFader[s]) return CcControl{CC_FADER, s};
    }
    if ((cc_ >= kCcKnobBase) && (cc_ < kCcKnobBase + kCcStrips)) return CcControl{CC_KNOB, static_cast<uint8_t>(cc_ - kCcKnobBase)};
    if ((cc_ >= kCcMuteBase) && (cc_ < kCcMuteBase + kCcStrips)) return CcControl{CC_MUTE, static_cast<uint8_t>(cc_ - kCcMuteBase)};
    if (cc_ == kCcTrackPrev) return CcControl{CC_TRACK_PREV, 0};
    if (cc_ == kCcTrackNext) return CcControl{CC_TRACK_NEXT, 0};
    for (uint8_t s = 0; s < kCcStrips; s++) {
        if (cc_ == kCcSolo[s]) return CcControl{CC_SOLO, s};
    }
    if ((cc_ >= kCcRecBase) && (cc_ < kCcRecBase + kCcStrips)) return CcControl{CC_REC, static_cast<uint8_t>(cc_ - kCcRecBase)};
    if (cc_ == kCcJog) return CcControl{CC_JOG, 0};
    return CcControl{CC_NONE, 0};
}

// The column of the desk a strip controls, for a window position 0..kCcMaxWindow.
inline uint8_t ccColumn(uint8_t window_, uint8_t strip_) { return static_cast<uint8_t>(window_ + strip_); }

// 0..127 as the 0..100 scale of the dub mixer's levels and sends (127 = 100).
inline uint8_t ccTo100(uint8_t value_) { return static_cast<uint8_t>(((value_ > 127 ? 127 : value_) * 100u + 63u) / 127u); }

// A 0..100 position inside a parameter's range [min_, max_], and back.
inline uint8_t ccToRange(uint8_t percent_, uint8_t min_, uint8_t max_) {
    const uint8_t p = (percent_ > 100) ? 100 : percent_;
    return static_cast<uint8_t>(min_ + ((static_cast<uint32_t>(max_ - min_) * p + 50u) / 100u));
}
inline uint8_t ccFromRange(uint8_t value_, uint8_t min_, uint8_t max_) {
    if (max_ <= min_) return 0;
    const uint8_t v = (value_ < min_) ? min_ : ((value_ > max_) ? max_ : value_);
    return static_cast<uint8_t>(((static_cast<uint32_t>(v - min_) * 100u) + (max_ - min_) / 2u) / (max_ - min_));
}

// The jog wheel's encoding (V1.25). The nanoKONTROL Studio's wheel can be set (KORG KONTROL Editor) to send a relative
// value or a running count, and what the owner's unit sends was never read: V1.22 took 1..63 as one click one way and
// 65..127 as one click the other, which is right for a relative wheel and wrong for a count (then the direction depends
// on where the count stands, not on the turn). So the decoder finds the encoding from the messages themselves:
//   JOG_REL     1..63 one way, 65..127 the other: 1 = +1, and 127 = -1 (two's complement) or 65 = -1 (sign and
//               magnitude); a larger size is a faster turn, read on the down side as min(v - 64, 128 - v), so that both
//               forms give the same clicks
//   JOG_OFFSET  64 + n: 65 = +1, 63 = -1
//   JOG_ABS     a count 0..127 that rises one way, falls the other and stops at the ends: the clicks are the difference
// Evidence, at every message:
//   - 0, 64, 16..48 or 80..112: only a count sends these (a relative wheel's step is never 16 or more) -> JOG_ABS;
//   - the same value twice in a row (but 127, where a count stops), or a jump of 40 or more: only a relative wheel ->
//     JOG_OFFSET when values 49..63 came and none of 1..15, JOG_REL otherwise (65..79 alone cannot tell sign and
//     magnitude from offset: sign and magnitude is taken, the KONTROL Editor's name for its relative mode);
//   - before anything is known: three steps of 1 to 6 the same way with no repeat -> JOG_ABS.
// A later message that proves another encoding switches to it (the wheel set again in the editor, another scene).
// Until the encoding is known a message moves nothing; the second message of a turn usually settles it.
enum JogMode : uint8_t { JOG_UNKNOWN = 0, JOG_REL, JOG_OFFSET, JOG_ABS };

const int16_t kJogMaxStep = 8;  // the most clicks one message counts for (a count that skipped values, a fast relative step)

inline bool jogCountOnly(uint8_t v_) { return (v_ == 0) || (v_ == 64) || ((v_ >= 16) && (v_ <= 48)) || ((v_ >= 80) && (v_ <= 112)); }

struct JogDecoder {
    uint8_t mode = JOG_UNKNOWN;
    bool hasPrev = false;
    uint8_t prev = 0;
    bool lowSeen = false;     // 1..15 came (a relative wheel's small steps)
    bool midLowSeen = false;  // 49..63 came (an offset wheel's down side)
    int8_t runDir = 0;        // while unknown: the run of small steps one way
    uint8_t runLen = 0;

    // One message of the wheel: its clicks (+ = clockwise in every encoding; 0 while the encoding is unknown).
    int16_t feed(uint8_t v_) {
        if (v_ > 127) return 0;
        if ((v_ >= 1) && (v_ <= 15)) lowSeen = true;
        if ((v_ >= 49) && (v_ <= 63)) midLowSeen = true;
        const int16_t d = hasPrev ? static_cast<int16_t>(static_cast<int16_t>(v_) - static_cast<int16_t>(prev)) : 0;
        const int16_t ad = (d < 0) ? static_cast<int16_t>(-d) : d;
        bool relative = false;
        if (jogCountOnly(v_)) {
            mode = JOG_ABS;
        } else if (hasPrev && (((d == 0) && (v_ != 127)) || (ad >= 40))) {
            relative = true;
        } else if ((mode == JOG_UNKNOWN) && hasPrev && (ad >= 1) && (ad <= 6)) {
            const int8_t dir = (d > 0) ? 1 : -1;
            runLen = (dir == runDir) ? static_cast<uint8_t>(runLen + 1) : 1;
            runDir = dir;
            if (runLen >= 3) mode = JOG_ABS;
        }
        if (relative) {
            if (mode == JOG_ABS) lowSeen = midLowSeen = false;  // a new encoding: forget what the count went through
            if ((v_ >= 1) && (v_ <= 15)) lowSeen = true;
            if ((v_ >= 49) && (v_ <= 63)) midLowSeen = true;
            mode = (midLowSeen && !lowSeen) ? JOG_OFFSET : JOG_REL;
        }
        if (mode != JOG_UNKNOWN) runLen = 0;
        int16_t clicks = 0;
        switch (mode) {
            case JOG_REL:
                if ((v_ >= 1) && (v_ <= 63)) clicks = static_cast<int16_t>(v_);
                else if (v_ >= 65) clicks = static_cast<int16_t>(-(((v_ - 64) < (128 - v_)) ? (v_ - 64) : (128 - v_)));
                break;
            case JOG_OFFSET:
                clicks = static_cast<int16_t>(static_cast<int16_t>(v_) - 64);
                break;
            case JOG_ABS:
                clicks = d;
                break;
            default:
                break;
        }
        if (clicks > kJogMaxStep) clicks = kJogMaxStep;
        if (clicks < -kJogMaxStep) clicks = -kJogMaxStep;
        prev = v_;
        hasPrev = true;
        return clicks;
    }
};

// Three letters for the DUB desk's controller monitor.
inline const char* jogModeName(uint8_t mode_) {
    switch (mode_) {
        case JOG_REL: return "REL";
        case JOG_OFFSET: return "OFS";
        case JOG_ABS: return "ABS";
        default: return "???";
    }
}

// The latest value of each controller, and how many times each was pressed (value 64 or more). The receive
// interrupt is the only writer of value, seq and presses; the main loop only reads them and keeps its own
// copies (seen), so nothing is shared for writing and no lock is needed. A value read together with a newer
// sequence than it belongs to is simply read again at the next pass. The sequence is 16 bits (a single aligned
// access on the Cortex-M7): a stall of the main loop that lets exactly 65536 messages of one controller go by
// would hide the last one, and a fader sends a few hundred a second.
struct CcTable {
    volatile uint8_t value[128];
    volatile uint16_t seq[128];
    volatile uint8_t presses[128];
    volatile int32_t jogTotal;  // the jog wheel's clicks so far (JogDecoder, in the receive interrupt); wraps harmlessly
    volatile uint8_t jogMode;   // its encoding as found (JogMode), for the monitor
    JogDecoder jog;             // the receive interrupt's only
    uint16_t seen[128];
    uint8_t pressSeen[128];
    int32_t jogSeen;

    CcTable() {
        for (uint8_t i = 0; i < 128; i++) {
            value[i] = 0;
            seq[i] = 0;
            presses[i] = 0;
            seen[i] = 0;
            pressSeen[i] = 0;
        }
        jogTotal = 0;
        jogMode = JOG_UNKNOWN;
        jogSeen = 0;
    }

    // From the receive interrupt.
    void set(uint8_t cc_, uint8_t value_) {
        if (cc_ > 127) return;
        value[cc_] = value_;
        seq[cc_] = static_cast<uint16_t>(seq[cc_] + 1);
        if (value_ >= 64) presses[cc_] = static_cast<uint8_t>(presses[cc_] + 1);
        if (cc_ == kCcJog) {
            jogTotal = static_cast<int32_t>(static_cast<uint32_t>(jogTotal) + static_cast<uint32_t>(static_cast<int32_t>(jog.feed(value_))));
            jogMode = jog.mode;
        }
    }

    // From the main loop: true when the controller sent something since the last call, with its latest value.
    // (anySince: any controller at all, for "the controller is there".)
    bool poll(uint8_t cc_, uint8_t& value_) {
        const uint16_t s = seq[cc_ & 127];
        if (s == seen[cc_ & 127]) return false;
        value_ = value[cc_ & 127];
        seen[cc_ & 127] = s;
        return true;
    }

    // From the main loop: the jog wheel's clicks since the last call (+ = clockwise), held to +-32000.
    int32_t takeJog() {
        const int32_t total = jogTotal;
        const int32_t n = static_cast<int32_t>(static_cast<uint32_t>(total) - static_cast<uint32_t>(jogSeen));
        jogSeen = total;
        return (n > 32000) ? 32000 : ((n < -32000) ? -32000 : n);
    }

    // Is a button held now (its last value is 64 or more)?
    bool held(uint8_t cc_) const { return value[cc_ & 127] >= 64; }

    // From the main loop: how many presses came since the last call (a press that came and went between two
    // passes still counts).
    uint8_t takePresses(uint8_t cc_) {
        const uint8_t p = presses[cc_ & 127];
        const uint8_t n = static_cast<uint8_t>(p - pressSeen[cc_ & 127]);
        pressSeen[cc_ & 127] = p;
        return n;
    }
};

// The jog wheel: the cutoff of Filter 1, the dub filter (V1.22; in octaves since V1.25). A slow click moves the cutoff
// half a semitone (1/24 octave), and the faster the wheel turns the more a click is worth (x 2, 4 or 8 below 60, 30 and
// 15 ms a click), so a flick sweeps the whole range and a slow turn is fine. Until V1.24 a click was one step of the FREQ
// table, whose steps are 10 Hz up to 1 kHz, 100 Hz up to 10 kHz and 1 kHz above: one click was a whole octave at 10 Hz,
// a fiftieth of one just under 1 kHz and a seventh just above it, x 8 when fast. The cutoff is kept in Hz between the
// table's steps (Filter::fineHz); FREQ shows the nearest step. The time since the previous pass with clicks, shared among
// that pass's clicks, tells the speed; a pause of kCcJogFirstMs or more starts again at one.
const uint32_t kCcJogFirstMs = 250;      // a gap this long or longer is a new turn: the slow step
const float kCcJogOctave = 1.0f / 24.0f;  // the slow step

inline uint8_t ccJogMultiplier(uint32_t msPerClick_) {
    if (msPerClick_ >= 60) return 1;
    if (msPerClick_ >= 30) return 2;
    if (msPerClick_ >= 15) return 4;
    return 8;
}

// hz_: the cutoff now; clicks_: the clicks since the last pass (+ = up); gapMs_: the time since the last pass that had
// clicks. Returns the new cutoff, held inside minHz_ and maxHz_.
inline float ccJogHz(float hz_, int32_t clicks_, uint32_t gapMs_, float minHz_, float maxHz_) {
    float hz = (hz_ < minHz_) ? minHz_ : ((hz_ > maxHz_) ? maxHz_ : hz_);
    if (clicks_ == 0) return hz;
    const int32_t c = (clicks_ > 4000) ? 4000 : ((clicks_ < -4000) ? -4000 : clicks_);
    const uint32_t n = static_cast<uint32_t>((c < 0) ? -c : c);
    const uint32_t perClick = (gapMs_ >= kCcJogFirstMs) ? kCcJogFirstMs : (gapMs_ / n);
    float octaves = static_cast<float>(c) * kCcJogOctave * static_cast<float>(ccJogMultiplier(perClick));
    if (octaves > 16.0f) octaves = 16.0f;
    if (octaves < -16.0f) octaves = -16.0f;
    hz *= exp2f(octaves);
    return (hz < minHz_) ? minHz_ : ((hz > maxHz_) ? maxHz_ : hz);
}

// The step of a rising table (entries with a .data in Hz) nearest to hz_ on a log scale.
template <typename T>
inline uint8_t ccNearestStep(const T* table_, uint8_t count_, float hz_) {
    uint8_t i = 0;
    while ((i + 1 < count_) && (static_cast<float>(table_[i].data) < hz_)) i++;
    if (i == 0) return 0;
    const float above = static_cast<float>(table_[i].data), below = static_cast<float>(table_[i - 1].data);
    return (above * below <= hz_ * hz_) ? i : static_cast<uint8_t>(i - 1);  // above / hz <= hz / below
}

// Take-over of one fader or knob: it applies only once it has reached the value the screen shows (within 2
// percent), or has moved across it since the last message. It lets go again when the value changed by
// another route (the encoder, a loaded song, undo): what it set last no longer matches what is shown.
const uint8_t kCcExternalTolerance = 4;  // percent: more than this between what the controller set and what is shown = changed elsewhere

struct CcTakeover {
    bool engaged = false;
    bool hasLast = false;
    uint8_t last = 0;
    bool hasApplied = false;
    uint8_t applied = 0;  // what the controller set last, on the 0..100 scale
};

inline void ccDisengage(CcTakeover& t_) {
    t_.engaged = false;
    t_.hasLast = false;
    t_.hasApplied = false;
}

// scaled_: the controller's value on the 0..100 scale; current_: what the parameter is now (0..100).
// True when the value should be applied.
inline bool ccTakeoverStep(CcTakeover& t_, uint8_t scaled_, uint8_t current_) {
    if (t_.engaged && t_.hasApplied) {
        const int moved = static_cast<int>(current_) - static_cast<int>(t_.applied);
        if ((moved > kCcExternalTolerance) || (moved < -kCcExternalTolerance)) {
            t_.engaged = false;  // changed elsewhere: the fader has to reach the new value first
            t_.hasApplied = false;
        }
    }
    if (!t_.engaged) {
        const int diff = static_cast<int>(scaled_) - static_cast<int>(current_);
        if ((diff >= -2) && (diff <= 2)) {
            t_.engaged = true;
        } else if (t_.hasLast && ((t_.last <= current_) != (scaled_ <= current_))) {
            t_.engaged = true;  // it crossed the shown value between two messages
        }
    }
    t_.last = scaled_;
    t_.hasLast = true;
    if (t_.engaged) {
        t_.applied = scaled_;
        t_.hasApplied = true;
    }
    return t_.engaged;
}

// The X-Y pad's Y axis as the echo's FEEDBACK. 0 to 80 % of the travel is the echo's normal range (index 0 to
// kMax, the feedback gain 0 to 0.8); the last fifth adds a boost on top of the largest normal feedback, up to
// kCcFeedbackBoost, so the loop gain goes past 1 (100 %) at the very top and the echo builds up and
// self-oscillates (the loop is soft-clipped while the boost is on, so it stays bounded).
const float kCcFeedbackBoost = 0.35f;
inline void ccFeedbackFromPad(uint8_t percent_, uint8_t maxIndex_, uint8_t& index_, float& boost_) {
    const uint8_t p = (percent_ > 100) ? 100 : percent_;
    if (p <= 80) {
        index_ = static_cast<uint8_t>((static_cast<uint32_t>(maxIndex_) * p + 40u) / 80u);
        boost_ = 0.0f;
    } else {
        index_ = maxIndex_;
        boost_ = kCcFeedbackBoost * static_cast<float>(p - 80) / 20.0f;
    }
}

// TRACK < and > slide the window along the columns, without wrapping.
inline uint8_t ccMoveWindow(uint8_t window_, int8_t by_) {
    const int w = static_cast<int>(window_) + by_;
    return static_cast<uint8_t>((w < 0) ? 0 : ((w > kCcMaxWindow) ? kCcMaxWindow : w));
}

#endif
