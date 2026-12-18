// Reverb types (V1.22, backlog 77): ROOM (the Freeverb the unit has always had), SPRING (SpringReverb.h) and SPACE (SpaceReverb.h), each
// with a set of settings of its own, and what is saved of them. Hardware-free so it can be tested on a PC (test_reverbtypes).
//
// The REVERB page has two pages (tap the REVERB key again): the first is as it always was (ACTIVE, SIZE, DECAY, DAMPING, PREDELAY,
// SURROUND, DRY, WET), the second holds the TYPE and the type's own four extra settings (X1 to X4). ACTIVE, PREDELAY, DRY and WET
// belong to the reverb as a whole; SIZE, DECAY, DAMPING, SURROUND and X1 to X4 belong to the type: each type remembers its own, so
// turning from ROOM to SPRING and back leaves the ROOM as it was set.
//
//            ROOM               SPRING                                   SPACE
//   SIZE     the room's size    the springs' length (tank size)          the delay lines' length
//   DECAY    the tail           the loop gain: the tail                  the reverb time (0.4 to 10 s)
//   DAMPING  highs die sooner   the loss in the loop (7 kHz to 1.5 kHz)  how much sooner the highs die
//   SURROUND the right channel  the width of the pair of springs         the width of the decorrelated tail
//            delayed (ms)       (0 = mono, 100 % = the tank's own)       (0 = mono, 100 % = its own)
//   X1       -                  TWANG: the dispersion (chirp pitch)      DIFFUSE: the input diffusers
//   X2       -                  DRIP: the sections (chirp length)        DRIFT: how far the lines are read away
//   X3       -                  CRACK: the soft clip of a hard hit       SPEED: the drift's rate
//   X4       -                  TONE: the transducer's high cut          -
#ifndef __REVERBTYPES_H
#define __REVERBTYPES_H

#include <math.h>
#include <stdint.h>

#include "DspMath.h"
#include "RoomReverb.h"
#include "SpaceReverb.h"
#include "SpringReverb.h"

// The mappings and the engines' set-up are big (powf, expf) and called from a few places: kept out of line (the first build had them
// in seven copies, 25 KB of flash).
const uint8_t REVERB_ROOM = 0;
const uint8_t REVERB_SPRING = 1;
const uint8_t REVERB_SPACE = 2;
const uint8_t kReverbTypeCount = 3;
const uint8_t kReverbExtras = 4;

// The memory every engine shares (Reverb::pool, in the DTCM): the largest type's, the SPACE's 20,644 floats (81 KB).
const uint32_t kReverbPoolFloats = 20650;
static_assert((spaceMemoryFloats() <= kReverbPoolFloats) && (springMemoryFloats() <= kReverbPoolFloats) && (roomMemoryFloats() <= kReverbPoolFloats), "the pool holds every type");

// The ROOM's SURROUND at start: 14 = 70 % wide (until V1.26 it was 5, a delay of the right channel of 5 ms; Global.h's kInitialReverbSurround).
const uint8_t kInitialReverbSurroundRoom = 14;

const uint8_t kReverbSetMax = 100;      // SIZE, DECAY, DAMPING and the extras: 0 to 100
const uint8_t kReverbSurroundMax = 20;  // SURROUND: 0 to 20 (a step is 5 %)

// One type's own settings.
struct ReverbSet {
    uint8_t size, decay, damping, surround;
    uint8_t x[kReverbExtras];
};

inline ReverbSet reverbDefaultSet(uint8_t type_) {
    switch (type_) {
        case REVERB_SPRING:
            return ReverbSet{45, 50, 30, 20, {50, 50, 30, 50}};
        case REVERB_SPACE:
            return ReverbSet{40, 65, 50, 20, {78, 50, 35, 0}};
        default:
            return ReverbSet{25, 50, 30, kInitialReverbSurroundRoom, {0, 0, 0, 0}};  // ROOM: kInitialReverbSize ... Surround
    }
}

inline bool reverbSetValid(const ReverbSet& s_) {
    if ((s_.size > kReverbSetMax) || (s_.decay > kReverbSetMax) || (s_.damping > kReverbSetMax) || (s_.surround > kReverbSurroundMax)) return false;
    for (uint8_t i = 0; i < kReverbExtras; i++) {
        if (s_.x[i] > kReverbSetMax) return false;
    }
    return true;
}

// ---- the mapping from the settings to what the engines take --------------------------------------------------------------

inline float reverbLerp(float a_, float b_, float t_) { return a_ + (b_ - a_) * t_; }
inline float reverbUnit(uint8_t v_) { return static_cast<float>((v_ > kReverbSetMax) ? kReverbSetMax : v_) * 0.01f; }

// Spring: SIZE 0..100 gives the shorter spring 700 to 1700 samples (16 to 39 ms) and the other one 1.176 times that (a dual-spring tank).
DSPNOINLINE inline SpringSettings springFromSet(const ReverbSet& s_) {
    SpringSettings r;
    const uint16_t len0 = static_cast<uint16_t>(700 + 10 * ((s_.size > kReverbSetMax) ? kReverbSetMax : s_.size));
    r.loopLen[0] = len0;
    r.loopLen[1] = static_cast<uint16_t>((static_cast<uint32_t>(len0) * 1176u + 500u) / 1000u);
    r.loopGain = 0.78f + 0.19f * reverbUnit(s_.decay);                              // 0.78 .. 0.97
    r.lossHz = 7000.0f * expf(-1.5404f * reverbUnit(s_.damping));                   // 7000 .. 1500 Hz (more damping: duller)
    r.disp = 0.35f + 0.40f * reverbUnit(s_.x[0]);                                   // TWANG: 0.35 .. 0.75 (until V1.26 -0.45 .. -0.80, K = 1)
    r.stages = static_cast<uint8_t>(20 + (60u * ((s_.x[1] > kReverbSetMax) ? kReverbSetMax : s_.x[1]) + 50u) / 100u);  // DRIP: 20 .. 80
    r.drive = 1.0f + 2.5f * reverbUnit(s_.x[2]);                                    // CRACK: 1 .. 3.5
    r.inLpHz = 2500.0f * powf(2.4f, reverbUnit(s_.x[3]));                           // TONE: 2500 .. 6000 Hz (the tank gives little above 4.4 kHz)
    r.inHpHz = 140.0f;
    return r;
}

// Room: SIZE and DECAY set the reverb time as the old ROOM's comb feedback did (fb = 0.70 + 0.15 size + 0.13 decay over combs of 31 ms
// on average: RT60 = -3 x 0.0313 / log10(fb), 0.6 s to 10.7 s), DAMPING how much sooner the highs die as its comb lowpass did (the gain
// at Nyquist (1 - d) / (1 + d), d = 0.05 + 0.45 damping), and SIZE the lines' and the reflections' spacing (0.5 to 1).
DSPNOINLINE inline RoomSettings roomFromSet(const ReverbSet& s_, float sampleRate_ = 44100.0f) {
    RoomSettings r;
    const float fb = 0.70f + 0.15f * reverbUnit(s_.size) + 0.13f * reverbUnit(s_.decay);
    const float lfb = log10f(fb);
    const float d1 = 0.05f + 0.45f * reverbUnit(s_.damping);
    r.tail.decaySec = -3.0f * 0.03125f / lfb;
    r.tail.highRatio = lfb / (lfb + log10f((1.0f - d1) / (1.0f + d1)));
    r.tail.sizeScale = kRoomLayout.scaleMin + (1.0f - kRoomLayout.scaleMin) * reverbUnit(s_.size);
    r.tail.diffusion = 0.6f;
    r.tail.modDepth = 3.5f;
    r.tail.modRateHz = 0.7f;
    r.erCoef = 1.0f - expf(-6.2831853f * (9000.0f - 5000.0f * reverbUnit(s_.damping)) / sampleRate_);  // the reflections: 9 to 4 kHz
    return r;
}

// Space: SIZE 0..100 reads the lines at 0.55 to 1 of their longest.
DSPNOINLINE inline SpaceSettings spaceFromSet(const ReverbSet& s_) {
    SpaceSettings r;
    r.sizeScale = kSpaceScaleMin + (1.0f - kSpaceScaleMin) * reverbUnit(s_.size);
    r.decaySec = 0.4f * powf(25.0f, reverbUnit(s_.decay));                          // 0.4 .. 10 s
    r.highRatio = powf(0.08f, reverbUnit(s_.damping));                              // 1 .. 0.08
    r.diffusion = 0.8f * reverbUnit(s_.x[0]);                                       // DIFFUSE: 0 .. 0.8
    r.modDepth = 24.0f * reverbUnit(s_.x[1]);                                       // DRIFT: 0 .. 24 samples (until V1.26 0 .. 8)
    r.modRateHz = 0.1f * powf(15.0f, reverbUnit(s_.x[2]));                          // SPEED: 0.1 .. 1.5 Hz
    return r;
}

// The width of the new types' stereo pair: the side signal's share (SURROUND 0..20 = 0..100 %).
inline float reverbWidth(uint8_t surround_) { return static_cast<float>((surround_ > kReverbSurroundMax) ? kReverbSurroundMax : surround_) * (1.0f / static_cast<float>(kReverbSurroundMax)); }

// What the engine's output is multiplied by so that at the default settings a type is as loud as the ROOM until V1.26 at its own (test_reverbtypes
// measures the tail of each, 0.35 to 1.35 s after a click, and compares them). Changing a mapping above means measuring these again.
inline float reverbOutScale(uint8_t type_) {
    switch (type_) {
        case REVERB_SPRING:
            return 0.189f;   // (0.160 until V1.26)
        case REVERB_SPACE:
            return 0.0755f;
        default:
            return 0.445f;   // the ROOM rebuilt in V1.26, as loud as the old one (which was 1.0)
    }
}

// ---- names (the page) ----------------------------------------------------------------------------------------------------

inline const char* reverbTypeName(uint8_t type_) {  // ten characters, right aligned (a data field)
    switch (type_) {
        case REVERB_SPRING:
            return "    SPRING";
        case REVERB_SPACE:
            return "     SPACE";
        default:
            return "      ROOM";
    }
}

inline uint8_t reverbExtraCount(uint8_t type_) { return (type_ == REVERB_SPRING) ? 4 : ((type_ == REVERB_SPACE) ? 3 : 0); }

inline const char* reverbExtraHeader(uint8_t type_, uint8_t extra_) {  // ten characters; "" for a setting the type does not have
    if (extra_ >= reverbExtraCount(type_)) return "";
    static const char* const kSpring[4] = {"TWANG     ", "DRIP      ", "CRACK     ", "TONE      "};
    static const char* const kSpace[3] = {"DIFFUSE   ", "DRIFT     ", "SPEED     "};
    return (type_ == REVERB_SPRING) ? kSpring[extra_] : kSpace[extra_];
}

// ---- the file block ------------------------------------------------------------------------------------------------------
// "RVB", a version byte (1), the type, then the three types' sets of eight bytes (size, decay, damping, surround, x1 to x4) in the order
// ROOM, SPRING, SPACE: 29 bytes. Songs have it after the APN block, kits after the LPW block. Without it a file's reverb is the ROOM
// of the bytes 167 to 174 of the body, as it always was (the body keeps the ROOM's settings so older firmware reads them).
const uint16_t kReverbFileSize = 5 + kReverbTypeCount * 8;  // 29

inline void reverbWriteBlock(uint8_t type_, const ReverbSet sets_[kReverbTypeCount], uint8_t* out_) {
    out_[0] = 'R';
    out_[1] = 'V';
    out_[2] = 'B';
    out_[3] = 1;
    out_[4] = (type_ < kReverbTypeCount) ? type_ : REVERB_ROOM;
    for (uint8_t t = 0; t < kReverbTypeCount; t++) {
        uint8_t* p = out_ + 5 + 8 * t;
        p[0] = sets_[t].size;
        p[1] = sets_[t].decay;
        p[2] = sets_[t].damping;
        p[3] = sets_[t].surround;
        for (uint8_t i = 0; i < kReverbExtras; i++) p[4 + i] = sets_[t].x[i];
    }
}

// True when the block is whole, recognised and every value is in range; type_ and sets_ then hold it. A block that is not is ignored whole
// (the caller keeps the ROOM from the body).
inline bool reverbReadBlock(uint8_t& type_, ReverbSet sets_[kReverbTypeCount], const uint8_t* in_, uint16_t size_) {
    if ((size_ < kReverbFileSize) || (in_[0] != 'R') || (in_[1] != 'V') || (in_[2] != 'B') || (in_[3] != 1) || (in_[4] >= kReverbTypeCount)) return false;
    ReverbSet tmp[kReverbTypeCount];
    for (uint8_t t = 0; t < kReverbTypeCount; t++) {
        const uint8_t* p = in_ + 5 + 8 * t;
        tmp[t].size = p[0];
        tmp[t].decay = p[1];
        tmp[t].damping = p[2];
        tmp[t].surround = p[3];
        for (uint8_t i = 0; i < kReverbExtras; i++) tmp[t].x[i] = p[4 + i];
        if (!reverbSetValid(tmp[t])) return false;
    }
    type_ = in_[4];
    for (uint8_t t = 0; t < kReverbTypeCount; t++) sets_[t] = tmp[t];
    return true;
}

#endif
