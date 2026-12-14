// Host-side tests for the MIDI control change input (Global/MidiCc.h): the CC map, the scaling, the latest-
// value table, presses, the take-over of faders and the window of strips; and the parser's CC events that feed it.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "MidiCc.h"
#include "MidiParser.h"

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

static void testMap() {
    int faders = 0, knobs = 0, mutes = 0, prev = 0, next = 0, none = 0, solos = 0, recs = 0, jogs = 0;
    for (int cc = 0; cc < 128; cc++) {
        const CcControl c = ccDecode(static_cast<uint8_t>(cc));
        switch (c.kind) {
            case CC_FADER: faders++; CHECK(cc == kCcFader[c.strip], "fader cc %d", cc); break;
            case CC_KNOB: knobs++; CHECK(c.strip == cc - 13 && cc >= 13 && cc <= 20, "knob cc %d", cc); break;
            case CC_MUTE: mutes++; CHECK(c.strip == cc - 21 && cc >= 21 && cc <= 28, "mute cc %d", cc); break;
            case CC_TRACK_PREV: prev++; CHECK(cc == 60, "prev cc %d", cc); break;
            case CC_TRACK_NEXT: next++; CHECK(cc == 61, "next cc %d", cc); break;
            case CC_SOLO: solos++; CHECK(cc == kCcSolo[c.strip], "S cc %d", cc); break;
            case CC_REC: recs++; CHECK(c.strip == cc - 38 && cc >= 38 && cc <= 45, "R cc %d", cc); break;
            case CC_JOG: jogs++; CHECK(cc == 86, "jog cc %d", cc); break;
            default: none++; break;
        }
    }
    CHECK(faders == 8 && knobs == 8 && mutes == 8 && prev == 1 && next == 1 && solos == 8 && recs == 8 && jogs == 1 && none == 128 - 43, "counts %d %d %d %d %d %d %d %d %d", faders, knobs, mutes, prev, next, solos, recs, jogs, none);
    // Read from the unit: S 29 30 31 33 to 37, R 38 to 45, the Select buttons 46 to 53 are not used, the wheel is 86.
    CHECK(ccDecode(32).kind == CC_NONE && ccDecode(33).kind == CC_SOLO && ccDecode(33).strip == 3 && ccDecode(37).strip == 7 && ccDecode(38).kind == CC_REC && ccDecode(45).strip == 7 && ccDecode(46).kind == CC_NONE && ccDecode(53).kind == CC_NONE && ccDecode(86).kind == CC_JOG, "numbers read from the unit");
    // The Studio's own numbers: faders 2 3 4 5 6 8 9 12, knobs 13 to 20, M buttons 21 to 28, TRACK 60 and 61.
    const uint8_t faderCc[8] = {2, 3, 4, 5, 6, 8, 9, 12};
    for (uint8_t s = 0; s < 8; s++) CHECK(ccDecode(faderCc[s]).kind == CC_FADER && ccDecode(faderCc[s]).strip == s, "fader %u", s + 1);
    CHECK(ccDecode(13).kind == CC_KNOB && ccDecode(13).strip == 0 && ccDecode(20).strip == 7 && ccDecode(21).kind == CC_MUTE && ccDecode(21).strip == 0 && ccDecode(28).strip == 7, "knobs and M buttons");
    CHECK(ccDecode(60).kind == CC_TRACK_PREV && ccDecode(61).kind == CC_TRACK_NEXT, "TRACK");
    // Common controllers on other numbers stay unmapped: the mod wheel, volume, pan, sustain, all notes off.
    for (uint8_t cc : {1, 7, 10, 64, 120, 123}) CHECK(ccDecode(cc).kind == CC_NONE, "cc %u is not mapped", cc);
    CHECK(kCcMaxWindow == 5 && ccColumn(5, 7) == 12 && ccColumn(0, 0) == 0, "thirteen columns");
}

static void testScaling() {
    CHECK(ccTo100(0) == 0 && ccTo100(127) == 100 && ccTo100(255) == 100, "ends");
    uint8_t previous = 0;
    for (int v = 0; v < 128; v++) {
        const uint8_t s = ccTo100(static_cast<uint8_t>(v));
        CHECK(s >= previous && s <= 100, "monotonic at %d", v);
        previous = s;
    }
    CHECK(ccTo100(64) == 50 || ccTo100(64) == 51, "the middle is about 50 (%u)", ccTo100(64));
    // Ranges: 0..100 onto [min, max] and back, hitting both ends.
    CHECK(ccToRange(0, 0, 80) == 0 && ccToRange(100, 0, 80) == 80 && ccToRange(50, 0, 80) == 40 && ccToRange(100, 10, 30) == 30 && ccToRange(0, 10, 30) == 10, "to range");
    for (uint8_t p = 0; p <= 100; p++) {
        const uint8_t v = ccToRange(p, 0, 80);
        const uint8_t back = ccFromRange(v, 0, 80);
        CHECK(back >= p - 1 && back <= p + 1, "round trip %u -> %u -> %u", p, v, back);
    }
    CHECK(ccFromRange(0, 0, 80) == 0 && ccFromRange(80, 0, 80) == 100 && ccFromRange(200, 0, 80) == 100 && ccFromRange(5, 7, 7) == 0, "from range edges");
}

static void testTable() {
    CcTable t;
    uint8_t v = 99;
    CHECK(!t.poll(20, v) && v == 99, "nothing yet");
    t.set(20, 10);
    t.set(20, 50);
    t.set(20, 70);  // three messages between two polls: only the latest is read
    CHECK(t.poll(20, v) && v == 70, "the latest value (%u)", v);
    CHECK(!t.poll(20, v), "read once");
    t.set(21, 5);
    CHECK(!t.poll(20, v) && t.poll(21, v) && v == 5, "per controller");
    // The sequence counter wraps (256 messages) without losing a message.
    for (int i = 0; i < 300; i++) t.set(22, static_cast<uint8_t>(i & 127));
    CHECK(t.poll(22, v) && v == ((299) & 127), "after a wrap (%u)", v);
    t.set(22, 3);
    CHECK(t.poll(22, v) && v == 3, "and again");
    // Exactly 256 messages between two polls (the old 8-bit sequence would have looked like silence), and 512.
    CcTable w;
    for (int i = 0; i < 256; i++) w.set(23, static_cast<uint8_t>(i & 127));
    CHECK(w.poll(23, v) && v == (255 & 127), "256 messages are seen (%u)", v);
    for (int i = 0; i < 512; i++) w.set(23, static_cast<uint8_t>((i + 1) & 127));
    CHECK(w.poll(23, v) && v == (512 & 127), "512 messages are seen (%u)", v);
    t.set(200, 1);  // out of range: ignored
    // Presses: values of 64 or more; a press and release between two passes still counts.
    CcTable b;
    CHECK(b.takePresses(40) == 0, "no press");
    b.set(40, 127);
    b.set(40, 0);
    CHECK(b.takePresses(40) == 1 && b.takePresses(40) == 0, "one press, even when released at once");
    b.set(40, 127);
    b.set(40, 0);
    b.set(40, 127);
    b.set(40, 0);
    CHECK(b.takePresses(40) == 2, "two presses");
    for (int i = 0; i < 260; i++) {
        b.set(41, 127);
        b.set(41, 0);
    }
    CHECK(b.takePresses(41) == (260 & 255), "the count wraps like a byte (%u)", b.takePresses(41));
}

static void testTakeover() {
    CcTakeover t;
    // The fader is far from the shown value (50): nothing applies until it gets there.
    CHECK(!ccTakeoverStep(t, 10, 50) && !ccTakeoverStep(t, 20, 50) && !ccTakeoverStep(t, 30, 50), "below the value: not applied");
    CHECK(ccTakeoverStep(t, 49, 50) && t.engaged, "within 2: engaged");
    CHECK(ccTakeoverStep(t, 20, 50), "once engaged it follows everywhere, also away from the value");
    ccDisengage(t);
    CHECK(!t.engaged && !t.hasLast, "disengaged");
    // Crossing between two messages (a fast move) engages too.
    CHECK(!ccTakeoverStep(t, 10, 50), "start low");
    CHECK(ccTakeoverStep(t, 90, 50), "jumped across 50: engaged and applied");
    ccDisengage(t);
    // From above, downwards.
    CHECK(!ccTakeoverStep(t, 100, 50) && !ccTakeoverStep(t, 70, 50) && ccTakeoverStep(t, 40, 50), "crossing downwards");
    ccDisengage(t);
    // The first message ever, close to the value: engaged at once. Far: it waits for a second message.
    CHECK(ccTakeoverStep(t, 51, 50), "close at the start");
    ccDisengage(t);
    CHECK(!ccTakeoverStep(t, 100, 50), "far at the start waits (a crossing needs a previous value)");
    // The value changed by another route (the encoder, a loaded song): the fader lets go and has to reach it again.
    ccDisengage(t);
    CHECK(ccTakeoverStep(t, 50, 50), "engaged at 50");
    CHECK(ccTakeoverStep(t, 52, 51), "it follows and sets 52 (the shown value follows it)");
    CHECK(!ccTakeoverStep(t, 53, 10), "the shown value was changed to 10 elsewhere: the fader lets go (53 is far from 10)");
    CHECK(!t.engaged, "disengaged by the outside change");
    CHECK(!ccTakeoverStep(t, 40, 10) && !ccTakeoverStep(t, 25, 10), "it is not applied while it comes down");
    CHECK(ccTakeoverStep(t, 9, 10), "reaching the new value engages again");
    // Rounding between the controller's scale and a parameter's range is not an outside change.
    ccDisengage(t);
    ccTakeoverStep(t, 50, 50);
    CHECK(ccTakeoverStep(t, 60, 62) && ccTakeoverStep(t, 70, 71) && ccTakeoverStep(t, 20, 18), "a shown value within the tolerance of what was set stays engaged");
    // Every combination of start, current and a monotone sweep engages by the time the sweep reaches the current value.
    for (int current = 0; current <= 100; current += 5) {
        for (int start = 0; start <= 100; start += 7) {
            for (int dir : {-1, 1}) {
                CcTakeover s;
                ccDisengage(s);
                bool applied = false;
                int at = start;
                bool reached = false;
                for (int step = 0; step < 300 && !reached; step++) {
                    applied = ccTakeoverStep(s, static_cast<uint8_t>(at), static_cast<uint8_t>(current)) || applied;
                    if (at == current) reached = true;
                    at += dir;
                    if (at < 0 || at > 100) break;
                }
                if (reached) CHECK(applied, "sweep from %d (%d) reached %d without engaging", start, dir, current);
            }
        }
    }
}

static void testRelativeAndHeld() {
    CcTable t;
    CHECK(t.takeJog() == 0 && t.jogMode == JOG_UNKNOWN, "nothing");
    for (int i = 0; i < 4; i++) t.set(kCcJog, 1);  // a relative wheel: the first message finds the encoding, then a click each
    t.set(kCcJog, 127);                             // one the other way (two's complement)
    CHECK(t.jogMode == JOG_REL && t.takeJog() == 2 && t.takeJog() == 0, "1 1 1 1 127: the first tells, then 3 up, 1 down = +2, then nothing");
    t.set(47, 1);
    t.set(47, 1);
    CHECK(t.takeJog() == 0, "another controller is not the wheel");
    for (int i = 0; i < 300; i++) t.set(kCcJog, 1);
    CHECK(t.takeJog() == 300, "300 clicks between two passes are all counted");
    for (int i = 0; i < 70000; i++) t.set(kCcJog, 1);
    CHECK(t.takeJog() == 32000, "a huge pile is held at 32000");
    for (int i = 0; i < 256; i++) t.set(kCcJog, 127);
    CHECK(t.takeJog() == -256, "exactly 256 clicks down are not lost");
    // A held button: its last value is 64 or more.
    CcTable b;
    CHECK(!b.held(29), "not held at the start");
    b.set(29, 127);
    CHECK(b.held(29), "held");
    b.set(29, 0);
    CHECK(!b.held(29), "released");
}

static void testFeedbackPad() {
    uint8_t index = 0;
    float boost = 0.0f;
    ccFeedbackFromPad(0, 80, index, boost);
    CHECK(index == 0 && boost == 0.0f, "bottom: no feedback");
    ccFeedbackFromPad(40, 80, index, boost);
    CHECK(index == 40 && boost == 0.0f, "half way: index 40 (%u)", index);
    ccFeedbackFromPad(80, 80, index, boost);
    CHECK(index == 80 && boost == 0.0f, "80 %% of the travel is the normal maximum");
    ccFeedbackFromPad(90, 80, index, boost);
    CHECK(index == 80 && std::fabs(boost - 0.175f) < 1e-5f, "90 %%: half the boost (%f)", boost);
    ccFeedbackFromPad(100, 80, index, boost);
    CHECK(index == 80 && std::fabs(boost - kCcFeedbackBoost) < 1e-5f, "the top: the whole boost");
    ccFeedbackFromPad(255, 80, index, boost);
    CHECK(index == 80 && boost <= kCcFeedbackBoost, "above 100 is 100");
    // Monotonic: the total loop gain (index/100 + boost) never goes down as the pad goes up, and passes 1.0 only above the top fifth.
    float previous = -1.0f;
    for (int p = 0; p <= 100; p++) {
        ccFeedbackFromPad(static_cast<uint8_t>(p), 80, index, boost);
        const float gain = index / 100.0f + boost;
        CHECK(gain >= previous, "monotonic at %d", p);
        CHECK(gain <= 0.8f + kCcFeedbackBoost + 1e-5f, "the loop gain never passes %f (%f)", 0.8f + kCcFeedbackBoost, gain);
        if (p <= 80) CHECK(boost == 0.0f, "no boost up to 80");
        previous = gain;
    }
    CHECK(0.8f + kCcFeedbackBoost > 1.0f, "the top of the pad is past 100 %% loop gain");
}

static void testWindow() {
    CHECK(ccMoveWindow(0, -1) == 0 && ccMoveWindow(0, 1) == 1 && ccMoveWindow(4, 1) == 5 && ccMoveWindow(5, 1) == 5 && ccMoveWindow(2, -1) == 1 && ccMoveWindow(0, 100) == 5, "the window slides and stops at its ends");
    // The strips cover layers 1-8 at 0, and columns 5-12 (layers 5-10, ECHO, VERB) at 4.
    CHECK(ccColumn(0, 7) == 7 && ccColumn(4, 0) == 4 && ccColumn(5, 7) == 12, "columns");
}

// The parser delivers the controller's messages: CC on channel 3, running status, interleaved clock bytes.
static void testParserFeed() {
    MidiParser p;
    MidiEvent e;
    CcTable table;
    auto feed = [&](std::initializer_list<uint8_t> bytes) {
        for (uint8_t b : bytes) {
            if (midiParse(p, b, e) && (e.type == MIDI_EVENT_CC)) table.set(e.data1, e.data2);  // any channel
        }
    };
    feed({0xB0, 2, 64, 2, 66, 0xF8, 2, 70});  // fader 1 on channel 1 in running status, a clock byte in between
    uint8_t v = 0;
    CHECK(table.poll(2, v) && v == 70, "fader 1: latest value %u", v);
    feed({0xB5, 3, 99});  // any channel counts
    CHECK(table.poll(3, v) && v == 99, "other channels work too");
    feed({0xB0, 21, 127, 21, 0});
    CHECK(table.takePresses(21) == 1, "a button press through the parser");
    feed({0x90, 36, 100});  // a note does not disturb it
    CHECK(!table.poll(36, v), "notes are not controllers");
}

// Feeds a list of values to a fresh decoder and returns the clicks of each message.
static std::vector<int> jogRun(std::initializer_list<int> values_, JogDecoder* keep_ = nullptr) {
    JogDecoder local;
    JogDecoder& d = keep_ ? *keep_ : local;
    std::vector<int> out;
    for (int v : values_) out.push_back(d.feed(static_cast<uint8_t>(v)));
    return out;
}

static int sum(const std::vector<int>& v_, size_t from_ = 0) {
    int s = 0;
    for (size_t i = from_; i < v_.size(); i++) s += v_[i];
    return s;
}

static void testJogDecoder() {
    // two's complement (1 = up, 127 = down): the second message tells; a turn back is a jump of 126
    {
        JogDecoder d;
        const std::vector<int> up = jogRun({1, 1, 1, 1, 1}, &d);
        CHECK(up[0] == 0 && sum(up) == 4 && d.mode == JOG_REL, "1 x 5: the first moves nothing, then +1 each (%d)", sum(up));
        const std::vector<int> down = jogRun({127, 127, 127}, &d);
        CHECK(sum(down) == -3 && d.mode == JOG_REL, "127 x 3 = -3 (%d)", sum(down));
        const std::vector<int> fast = jogRun({125, 126, 3, 2}, &d);
        CHECK(fast[0] == -3 && fast[1] == -2 && fast[2] == 3 && fast[3] == 2, "a faster turn counts its size: %d %d %d %d", fast[0], fast[1], fast[2], fast[3]);
        JogDecoder e;
        const std::vector<int> back = jogRun({1, 127, 127}, &e);
        CHECK(back[1] == -1 && back[2] == -1 && e.mode == JOG_REL, "1 then 127: the jump tells at once");
    }
    // sign and magnitude (1 = up, 65 = down)
    {
        JogDecoder d;
        const std::vector<int> v = jogRun({65, 65, 65, 1, 1, 66, 2}, &d);
        CHECK(v[0] == 0 && v[1] == -1 && v[2] == -1 && v[3] == 1 && v[4] == 1 && v[5] == -2 && v[6] == 2 && d.mode == JOG_REL,
              "65 65 65 1 1 66 2: %d %d %d %d %d %d %d", v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
    }
    // binary offset (65 = up, 63 = down): 65..79 alone is read as sign and magnitude, the first 49..63 settles it
    {
        JogDecoder d;
        const std::vector<int> v = jogRun({63, 63, 63, 65, 65, 66, 62}, &d);
        CHECK(d.mode == JOG_OFFSET && v[1] == -1 && v[2] == -1 && v[3] == 1 && v[4] == 1 && v[5] == 2 && v[6] == -2,
              "63 63 63 65 65 66 62 as offset: %d %d %d %d %d %d %d", v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
    }
    // a count (continuous): its direction is the difference, whatever the value
    {
        JogDecoder d;
        const std::vector<int> v = jogRun({30, 31, 32, 33, 32, 31}, &d);
        CHECK(d.mode == JOG_ABS && v[0] == 0 && v[1] == 1 && v[3] == 1 && v[4] == -1 && v[5] == -1, "30..33..31: ABS from the first value");
        JogDecoder m;
        const std::vector<int> mid = jogRun({70, 71, 72, 73, 74, 73}, &m);
        CHECK(m.mode == JOG_ABS && mid[0] == 0 && mid[1] == 0 && mid[2] == 0 && mid[3] == 1 && mid[4] == 1 && mid[5] == -1,
              "70..74 (values a relative wheel could send): ABS after three steps, nothing wrong before: %d %d %d %d %d %d",
              mid[0], mid[1], mid[2], mid[3], mid[4], mid[5]);
        JogDecoder c;
        const std::vector<int> cross = jogRun({62, 63, 64, 65, 66}, &c);
        CHECK(c.mode == JOG_ABS && sum(cross) == 3 && cross[0] == 0 && cross[1] == 0 && cross[2] == 1, "62..66 across the middle: 64 tells and counts its own step (%d)", sum(cross));
        JogDecoder end;
        const std::vector<int> top = jogRun({124, 125, 126, 127, 127, 127, 126}, &end);
        CHECK(end.mode == JOG_ABS && top[4] == 0 && top[5] == 0 && top[6] == -1, "the count held at 127 is no click and stays a count");
        JogDecoder bottom;
        const std::vector<int> low = jogRun({3, 2, 1, 0, 0, 1}, &bottom);
        CHECK(bottom.mode == JOG_ABS && low[3] == -1 && low[4] == 0 && low[5] == 1, "and at 0");
        JogDecoder skip;
        const std::vector<int> fast = jogRun({20, 50, 100}, &skip);
        CHECK(skip.mode == JOG_ABS && fast[1] == kJogMaxStep && fast[2] == kJogMaxStep, "a count that skipped many values is held to %d a message", kJogMaxStep);
    }
    // another encoding later (the wheel set again in the editor)
    {
        JogDecoder d;
        jogRun({30, 31, 32}, &d);
        CHECK(d.mode == JOG_ABS, "a count first");
        const std::vector<int> v = jogRun({1, 1, 1}, &d);
        CHECK(d.mode == JOG_REL && v[1] == 1 && v[2] == 1, "then a relative wheel: the repeat switches it");
        const std::vector<int> w = jogRun({40, 41}, &d);
        CHECK(d.mode == JOG_ABS && w[1] == 1, "and back");
    }
    // a relative wheel never sends 0 or 64; nothing above 127
    {
        JogDecoder d;
        CHECK(d.feed(200) == 0 && d.mode == JOG_UNKNOWN && !d.hasPrev, "a value above 127 is ignored");
    }
    CHECK(std::string(jogModeName(JOG_REL)) == "REL" && std::string(jogModeName(JOG_ABS)) == "ABS" && std::string(jogModeName(JOG_OFFSET)) == "OFS" &&
              std::string(jogModeName(JOG_UNKNOWN)) == "???", "the monitor's names");
}

// The firmware's FREQ table (Global.h): 10 Hz apart up to 1 kHz, 100 Hz apart up to 10 kHz, then 1 kHz apart to 20 kHz.
struct StepHz {
    uint16_t data;
};
static std::vector<StepHz> freqTable() {
    std::vector<StepHz> t;
    for (int hz = 10; hz <= 1000; hz += 10) t.push_back({static_cast<uint16_t>(hz)});
    for (int hz = 1100; hz <= 10000; hz += 100) t.push_back({static_cast<uint16_t>(hz)});
    for (int hz = 11000; hz <= 20000; hz += 1000) t.push_back({static_cast<uint16_t>(hz)});
    return t;
}

static void testJog() {
    // speed: a slow click is the fine step, a fast one is worth more
    CHECK(ccJogMultiplier(1000) == 1 && ccJogMultiplier(60) == 1 && ccJogMultiplier(59) == 2 && ccJogMultiplier(30) == 2, "slow: 1, 2 below 60 ms");
    CHECK(ccJogMultiplier(29) == 4 && ccJogMultiplier(15) == 4 && ccJogMultiplier(14) == 8 && ccJogMultiplier(0) == 8, "fast: 4 below 30 ms, 8 below 15 ms");
    auto octs = [](float a_, float b_) { return std::log2(b_ / a_); };
    const float lo = 10.0f, hi = 20000.0f;
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, 1, 100000, lo, hi)) - 1.0f / 24.0f) < 1e-4f, "a slow click is 1/24 octave");
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, -1, 300, lo, hi)) + 1.0f / 24.0f) < 1e-4f, "and down; a gap of 250 ms or more is a new turn");
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, 3, 300, lo, hi)) - 3.0f / 24.0f) < 1e-4f, "clicks that came together after a pause are slow");
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, 1, 20, lo, hi)) - 4.0f / 24.0f) < 1e-4f, "one click after 20 ms: x 4");
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, 1, 8, lo, hi)) - 8.0f / 24.0f) < 1e-4f, "one click after 8 ms: x 8, a third of an octave");
    CHECK(std::fabs(octs(1000.0f, ccJogHz(1000.0f, 4, 40, lo, hi)) - 32.0f / 24.0f) < 1e-4f, "four clicks in one pass after 40 ms: 10 ms each, x 8");
    // the ends hold, no click is no change, the largest counts do not overflow
    CHECK(ccJogHz(19000.0f, 5, 8, lo, hi) == hi && ccJogHz(11.0f, -5, 8, lo, hi) == lo, "the ends hold");
    CHECK(ccJogHz(440.0f, 0, 8, lo, hi) == 440.0f, "no clicks, no change");
    CHECK(ccJogHz(440.0f, 32000, 1, lo, hi) == hi && ccJogHz(440.0f, -32000, 1, lo, hi) == lo, "huge counts");
    CHECK(ccJogHz(0.0f, 1, 1000, lo, hi) >= lo && ccJogHz(1.0e9f, -1, 1000, lo, hi) <= hi, "a cutoff outside the range starts at its end");
    // The same feel over the whole range (V1.24: one step of the table per click, from a whole octave at 10 Hz to a fiftieth
    // of one just under 1 kHz): 24 slow clicks an octave everywhere.
    for (float start : {40.0f, 200.0f, 700.0f, 1000.0f, 3000.0f, 8000.0f}) {
        float hz = start;
        int clicks = 0;
        while (hz < 2.0f * start * 0.9999f) {
            hz = ccJogHz(hz, 1, 1000, lo, hi);
            clicks++;
        }
        CHECK(clicks == 24, "an octave up from %.0f Hz in %d slow clicks", start, clicks);
    }
    // a sweep at the fastest speed from the bottom to the top: 33 clicks
    {
        float hz = lo;
        int clicks = 0;
        while (hz < hi) {
            hz = ccJogHz(hz, 1, 5, lo, hi);
            clicks++;
        }
        CHECK(clicks == 33, "bottom to top in %d fast clicks", clicks);
    }
    // the nearest step of the FREQ table, on a log scale
    const std::vector<StepHz> t = freqTable();
    CHECK(t.size() == 200, "the table has 200 steps");
    const uint8_t n = static_cast<uint8_t>(t.size());
    CHECK(ccNearestStep(t.data(), n, 1000.0f) == 99 && ccNearestStep(t.data(), n, 1048.0f) == 99 && ccNearestStep(t.data(), n, 1049.0f) == 100,
          "1000 and 1048 Hz -> 1 kHz, 1049 -> 1.1 kHz (the geometric middle is 1048.8)");
    CHECK(ccNearestStep(t.data(), n, 14.0f) == 0 && ccNearestStep(t.data(), n, 15.0f) == 1, "14 Hz -> 10, 15 Hz -> 20 (middle 14.1)");
    CHECK(ccNearestStep(t.data(), n, 5.0f) == 0 && ccNearestStep(t.data(), n, 30000.0f) == 199, "outside the table: its ends");
    for (uint8_t i = 0; i < n; i++) CHECK(ccNearestStep(t.data(), n, static_cast<float>(t[i].data)) == i, "every step finds itself (%d)", i);
    // a slow turn through the whole range: the shown step never goes back, and never sits more than half a table step away
    {
        float hz = lo;
        uint8_t last = 0;
        bool monotonic = true, near = true;
        while (hz < hi) {
            hz = ccJogHz(hz, 1, 1000, lo, hi);
            const uint8_t step = ccNearestStep(t.data(), n, hz);
            if (step < last) monotonic = false;
            const float d = std::fabs(octs(static_cast<float>(t[step].data), hz));
            const float half = 0.5f * octs(static_cast<float>(t[step > 0 ? step - 1 : 0].data), static_cast<float>(t[step < n - 1 ? step + 1 : n - 1].data)) + 1e-4f;
            if (d > half) near = false;
            last = step;
        }
        CHECK(monotonic && near && last == 199, "a slow sweep: the shown step follows (%d)", last);
    }
    CHECK(kCcJog == 86 && ccDecode(86).kind == CC_JOG, "the wheel is still CC 86");
}

int main() {
    testMap();
    testScaling();
    testTable();
    testTakeover();
    testRelativeAndHeld();
    testFeedbackPad();
    testWindow();
    testParserFeed();
    testJogDecoder();
    testJog();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
