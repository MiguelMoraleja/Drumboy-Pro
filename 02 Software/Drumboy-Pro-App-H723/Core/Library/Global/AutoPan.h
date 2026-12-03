// Autopan (V1.22, backlog 76): an LFO on a layer's pan and on the master balance. Hardware-free so it can be tested on a PC
// (02 Software/tests, test_autopan); the Controller applies it once in every audio block.
//
// A layer's LFOs (LEVEL, PITCH ...) sample the LFO once per hit; the pan has no hits, it follows the LFO continuously, as a filter
// does (LfoMod.h). The LFO is the one chosen on the LFO page, so its rate (a note value of the tempo), shape (SINE, TRI, SAW, SQR with
// its width, RND), PHASE, INVERT and DEPTH are those of the LFO: a SINE at 1 BAR is a slow sweep, a SQR at 1/8 jumps from side to side
// on every eighth, a RND wanders.
//   position = the set pan + 40 steps * (d - 0.5) * depth   (d = the LFO's value 0..1, 0.5 in the middle)
// so at full depth around the centre the sound sweeps from hard left (d = 0) to hard right (d = 1); the result is kept between the walls.
// The layer's pan stays what it is set to (the knob, the nanoKONTROL, the STAGE page); the LFO moves around it, and a stopped song has no LFO.
// A layer is panned at constant power (Pan.h) with the gains ramped through each block (Routing.h), so the sweep has no steps; the
// master BALANCE (the MIXER page) takes the same position through the mixer's own left and right gains.
//
// Where it is set: the layer's on the STAGE page (AUTOPAN, the fifth field: OFF or the LFO number), the master's on the MIXER page (hold
// SHIFT and turn PAN: the LFO number is shown under the field). Saved with the song (the APN block, after the AUT block).
#ifndef __AUTOPAN_H
#define __AUTOPAN_H

#include <math.h>
#include <stdint.h>

#include "DspMath.h"  // isFiniteBits: a float compare does not catch NaN in the firmware build
#include "Pan.h"

const uint8_t kApanLayers = 10;
const uint8_t kApanMaster = 10;  // the master balance's place in the list of assignments
const uint8_t kApanDests = 11;   // ten layers and the master
const uint8_t kApanLfoMax = 10;  // LFO numbers 1 to 10 (0 = no LFO)
const float kApanMasterSlew = 2.0f;  // the master balance's own position moves at most this many steps in a block (a jump is 15 ms, not a click)

// The position (0..40, as a float) of a pan that is set at base_ with an LFO at d_ (0..1) and depth_ (0..1). A value that is not a number
// leaves the set position as it is.
inline float apanPosition(float base_, float d_, float depth_) {
    const float maxPos = static_cast<float>(kPanMax);
    float base = isFiniteBits(base_) ? base_ : static_cast<float>(kPanCentre);
    if (base < 0.0f) base = 0.0f;
    if (base > maxPos) base = maxPos;
    if (!isFiniteBits(d_) || !isFiniteBits(depth_)) return base;
    float p = base + maxPos * (d_ - 0.5f) * depth_;
    if (p < 0.0f) p = 0.0f;
    if (p > maxPos) p = maxPos;
    return p;
}

// A layer's gains at a position that is not a whole step: Pan.h's constant power law, 1.0 on both sides in the centre.
inline void apanGains(float position_, float& left_, float& right_) {
    if (!isFiniteBits(position_)) position_ = static_cast<float>(kPanCentre);
    if (position_ < 0.0f) position_ = 0.0f;
    if (position_ > static_cast<float>(kPanMax)) position_ = static_cast<float>(kPanMax);
    const float a = position_ * (1.57079633f / static_cast<float>(kPanMax));
    left_ = 1.41421356f * cosf(a);
    right_ = 1.41421356f * sinf(a);
}

// The master balance at a position (0..40): the indices (0..100, as floats) of its left and right gain in the NUMBER table, as the
// MIXER page's PAN table has them for the whole steps (L20 = 100 and 0, centre = 100 and 100, R20 = 0 and 100): the side the sound
// moves away from gets quieter, the other stays at full. The Controller reads the table between the two whole indices.
inline void apanBalanceIndex(float position_, float& left_, float& right_) {
    if (!isFiniteBits(position_)) position_ = static_cast<float>(kPanCentre);
    if (position_ < 0.0f) position_ = 0.0f;
    if (position_ > static_cast<float>(kPanMax)) position_ = static_cast<float>(kPanMax);
    const float c = static_cast<float>(kPanCentre);
    if (position_ <= c) {
        left_ = 100.0f;
        right_ = 5.0f * position_;
    } else {
        left_ = 100.0f - 5.0f * (position_ - c);
        right_ = 100.0f;
    }
}

// One step of a value toward a target, at most maxStep_ at a time.
inline float apanSlew(float current_, float target_, float maxStep_) {
    if (!isFiniteBits(current_)) return isFiniteBits(target_) ? target_ : static_cast<float>(kPanCentre);
    if (!isFiniteBits(target_)) return current_;
    const float delta = target_ - current_;
    if (delta > maxStep_) return current_ + maxStep_;
    if (delta < -maxStep_) return current_ - maxStep_;
    return target_;
}

// The APN file block: "APN", a version byte (1), then for each layer and last for the master the number of its LFO (0 = none). Songs have
// it after the AUT block; a file without it has no autopan.
const uint16_t kApanFileSize = 4 + kApanDests;  // 15

inline void apanWriteBlock(const uint8_t* assign_, uint8_t* out_) {
    out_[0] = 'A';
    out_[1] = 'P';
    out_[2] = 'N';
    out_[3] = 1;
    for (uint8_t i = 0; i < kApanDests; i++) out_[4 + i] = (assign_[i] > kApanLfoMax) ? 0 : assign_[i];
}

// True when the block is whole and recognised; assign_ then holds the numbers (any out of range counted as none).
inline bool apanReadBlock(uint8_t* assign_, const uint8_t* in_, uint16_t size_) {
    if ((size_ < kApanFileSize) || (in_[0] != 'A') || (in_[1] != 'P') || (in_[2] != 'N') || (in_[3] != 1)) return false;
    for (uint8_t i = 0; i < kApanDests; i++) assign_[i] = (in_[4 + i] > kApanLfoMax) ? 0 : in_[4 + i];
    return true;
}

#endif
