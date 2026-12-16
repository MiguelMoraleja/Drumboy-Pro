#ifndef __STEM_SPLIT_H
#define __STEM_SPLIT_H

// STEMS (V1.26, backlog 79): what each source, and each effect's own sound, adds to the master bus, block by block.
//
// The router (Routing.h) sums every source into the module nodes and passes each module's output on. A stem is one
// component of that sum, followed on its own through the same routes with the same gains and fades:
//   - a source (a layer, the line-in, the metronome): its own signal scattered as routeBlock scattered it, through
//     its own copy of every linear module on its way (the EQ, FILTER 1 and FILTER 2: the caller keeps one set of
//     states per source and runs it with the coefficients of the block), and through each effect's dry share
//     (the DRY of the page: mid times a, side times b, 0 in DUB mode);
//   - an effect's return (FX1, FX2, REVERB): what the module gave back beyond its dry share, residual = output -
//     dry share of its whole input, followed from that module on (only later nodes, so only effects' dry shares).
// The residual is taken from the module's real input and output, so whatever an effect does (a delay, a distortion,
// a reverb that delays its right channel) the sources plus the returns add up to the master bus: exactly with linear
// filters (DRIVE 0), to float rounding. With DRIVE above 0 each source is driven on its own, as if it played solo.
//
// Hardware-free (02 Software/tests/test_stemsplit.cpp). One block: snapshot the routing state before routeBlock
// (splitSnapshot), let routeBlock run (taking each effect's residual with splitResidual inside the process
// callback), then splitSource / splitReturn per component that is recorded.

#include <stdint.h>
#include <string.h>

#include "Routing.h"

// How a module treats one component's signal in this block.
enum : uint8_t {
    SPLIT_PASS = 0,  // switched off: the signal passes (or SPLIT_GAIN with a = b = 0 where an off module gives nothing)
    SPLIT_GAIN = 1,  // an effect's dry share: mid = (L + R) / 2 times a, side = (L - R) / 2 times b
    SPLIT_OWN = 2,   // a linear module: the caller runs the component's own copy (EQ, FILTER 1, FILTER 2)
};

struct SplitModule {
    uint8_t kind = SPLIT_PASS;
    float a = 1.0f, b = 1.0f;
};

const uint8_t kSplitMaxSources = 12;  // line-in, metronome, ten layers

// The routing state a block starts from, taken before routeBlock changes it.
struct SplitSnapshot {
    RouteFade module[kRouteModuleCount];
    RouteFade sourceFade[kSplitMaxSources];
    float gain[kSplitMaxSources][kRouteGainStateSize];
};

inline void splitSnapshot(SplitSnapshot& s_, const RouteState& state_, const RouteSource* sources_, uint8_t count_) {
    for (uint8_t m = 0; m < kRouteModuleCount; m++) s_.module[m] = state_.module[m];
    if (count_ > kSplitMaxSources) count_ = kSplitMaxSources;
    for (uint8_t i = 0; i < count_; i++) {
        if (sources_[i].fade) s_.sourceFade[i] = *sources_[i].fade;
        if (sources_[i].gainState) memcpy(s_.gain[i], sources_[i].gainState, sizeof(s_.gain[i]));
    }
}

// The node buffers of one component: work_ holds 2 x kRouteModuleCount x kBlock floats (left and right of each node).
template <uint16_t kBlock>
inline RouteBuffers splitBuffers(float* work_, float* outL_, float* outR_) {
    RouteBuffers b;
    for (uint8_t m = 0; m < kRouteModuleCount; m++) {
        b.nodeL[m] = work_ + (2u * m) * kBlock;
        b.nodeR[m] = work_ + (2u * m + 1u) * kBlock;
    }
    b.masterLeft = outL_;
    b.masterRight = outR_;
    return b;
}

template <uint16_t kBlock>
inline void splitClear(const RouteBuffers& b_) {
    for (uint8_t m = 0; m < kRouteModuleCount; m++) {
        memset(b_.nodeL[m], 0, kBlock * sizeof(float));
        memset(b_.nodeR[m], 0, kBlock * sizeof(float));
    }
    memset(b_.masterLeft, 0, kBlock * sizeof(float));
    memset(b_.masterRight, 0, kBlock * sizeof(float));
}

template <uint16_t kBlock>
inline bool splitSilent(const float* l_, const float* r_) {
    for (uint16_t i = 0; i < kBlock; i++) {
        if ((l_[i] != 0.0f) || (r_[i] != 0.0f)) return false;
    }
    return true;
}

// An effect's dry share of one pair, in place.
template <uint16_t kBlock>
inline void splitGain(const SplitModule& m_, float* l_, float* r_) {
    for (uint16_t i = 0; i < kBlock; i++) {
        const float mid = 0.5f * (l_[i] + r_[i]), side = 0.5f * (l_[i] - r_[i]);
        l_[i] = m_.a * mid + m_.b * side;
        r_[i] = m_.a * mid - m_.b * side;
    }
}

// The return of an effect: its output y_ minus the dry share of its input x_ (into r_).
template <uint16_t kBlock>
inline void splitResidual(const SplitModule& m_, const float* xL_, const float* xR_, const float* yL_, const float* yR_, float* rL_, float* rR_) {
    for (uint16_t i = 0; i < kBlock; i++) {
        float dl = xL_[i], dr = xR_[i];
        if (m_.kind == SPLIT_GAIN) {
            const float mid = 0.5f * (dl + dr), side = 0.5f * (dl - dr);
            dl = m_.a * mid + m_.b * side;
            dr = m_.a * mid - m_.b * side;
        }
        rL_[i] = yL_[i] - dl;
        rR_[i] = yR_[i] - dr;
    }
}

// Module m_'s output passed on as routeBlock passes it (its fade as it stood before the block).
template <uint16_t kBlock>
inline void splitPassOn(const RoutePatch& patch_, const SplitSnapshot& snap_, const RouteBuffers& b_, uint8_t m_) {
    if (m_ == NODE_REV) {
        if (patch_.moduleDest[m_] & routeBit(NODE_MASTER)) {
            for (uint16_t i = 0; i < kBlock; i++) {
                b_.masterLeft[i] += b_.nodeL[NODE_REV][i];
                b_.masterRight[i] += b_.nodeR[NODE_REV][i];
            }
        }
        return;
    }
    const uint8_t dest = patch_.moduleDest[m_] & static_cast<uint8_t>(~((routeBit(m_) << 1) - 1));
    RouteFade fade = snap_.module[m_];
    routeFadeTarget(fade, dest);
    routeScatterPairFaded<kBlock>(b_, b_.nodeL[m_], b_.nodeR[m_], fade);
}

// The modules from first_ on, for one component whose node inputs are in b_. own_(m, left, right, silent) runs the
// component's copy of linear module m in place (silent: its input is all zero, so a copy at rest may skip the work).
template <uint16_t kBlock, typename Own>
inline void splitRun(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, const RouteBuffers& b_, uint8_t first_, Own own_) {
    for (uint8_t m = first_; m < kRouteModuleCount; m++) {
        float* l = b_.nodeL[m];
        float* r = b_.nodeR[m];
        const bool silent = splitSilent<kBlock>(l, r);
        const SplitModule& mod = mods_[m];
        if (mod.kind == SPLIT_OWN) {
            own_(m, l, r, silent);
        } else {
            if (silent) continue;  // nothing to pass on
            if (mod.kind == SPLIT_GAIN) splitGain<kBlock>(mod, l, r);
        }
        splitPassOn<kBlock>(patch_, snap_, b_, m);
    }
}

// A ramp from the gains of the last block to this block's, as routeScatterLR / routeScatterStereoLR, without
// changing any state.
template <uint16_t kBlock>
inline void splitScatterRamp(const RouteBuffers& b_, const float* srcL_, const float* srcR_, const float* from_, const float* to_) {
    for (uint8_t n = 0; n < kRouteNodeCount; n++) {
        const float fromL = from_[n], fromR = from_[kRouteNodeCount + n];
        const float toL = to_[n], toR = to_[kRouteNodeCount + n];
        if ((fromL == 0.0f) && (toL == 0.0f) && (fromR == 0.0f) && (toR == 0.0f)) continue;
        float* left = routeLeft(b_, n);
        float* right = routeRight(b_, n);
        const float stepL = (toL - fromL) / static_cast<float>(kBlock), stepR = (toR - fromR) / static_cast<float>(kBlock);
        float gL = fromL, gR = fromR;
        for (uint16_t i = 0; i < kBlock; i++) {
            gL += stepL;
            gR += stepR;
            left[i] += srcL_[i] * gL;
            right[i] += srcR_[i] * gR;
        }
    }
}

// Source index_'s share of the master bus this block, into outL_ / outR_ (after routeBlock ran: source_ is the same
// RouteSource it was given, whose gain state now holds this block's gains).
template <uint16_t kBlock, typename Own>
inline void splitSource(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, const RouteSource& source_, uint8_t index_, float* work_, float* outL_,
                        float* outR_, Own own_) {
    const RouteBuffers b = splitBuffers<kBlock>(work_, outL_, outR_);
    splitClear<kBlock>(b);
    if (source_.gainState) {
        splitScatterRamp<kBlock>(b, source_.buffer, source_.bufferR ? source_.bufferR : source_.buffer, snap_.gain[index_], source_.gainState);
    } else if (source_.fade) {
        RouteFade fade = snap_.sourceFade[index_];
        routeFadeTarget(fade, source_.mask);
        routeScatterFaded<kBlock>(b, source_.buffer, fade);
    } else {
        routeScatter<kBlock>(b, source_.buffer, source_.mask);
    }
    splitRun<kBlock>(patch_, snap_, mods_, b, 0, own_);
}

// Effect module_'s return (its residual resL_ / resR_) followed to the master bus, into outL_ / outR_.
template <uint16_t kBlock>
inline void splitReturn(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, uint8_t module_, const float* resL_, const float* resR_, float* work_,
                        float* outL_, float* outR_) {
    const RouteBuffers b = splitBuffers<kBlock>(work_, outL_, outR_);
    splitClear<kBlock>(b);
    memcpy(b.nodeL[module_], resL_, kBlock * sizeof(float));
    memcpy(b.nodeR[module_], resR_, kBlock * sizeof(float));
    splitPassOn<kBlock>(patch_, snap_, b, module_);
    // only effects follow an effect (the order is fixed), but a linear module after it would pass
    splitRun<kBlock>(patch_, snap_, mods_, b, static_cast<uint8_t>(module_ + 1), [](uint8_t, float*, float*, bool) {});
}

#endif
