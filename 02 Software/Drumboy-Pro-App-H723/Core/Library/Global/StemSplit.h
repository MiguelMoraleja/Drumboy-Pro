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
//
// The cost (backlog 84): a take splits up to twelve sources a block, so nothing is done for a node the component does
// not reach (no clearing, no scan), a module's output handed to a single empty node is handed over, not copied, and a
// source is written into its nodes, not added.

#include <stdint.h>
#include <string.h>

#include "DspMath.h"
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

// The node buffers of one component: work_ holds 2 x kSplitWorkNodes x kBlock floats (left and right of each module
// node, then of the master). Nothing is cleared beforehand: a mask (live) says which nodes hold the component's signal,
// and a node is cleared only when something is first added into it.
const uint8_t kSplitWorkNodes = kRouteModuleCount + 1;

template <uint16_t kBlock>
inline RouteBuffers splitBuffers(float* work_) {
    RouteBuffers b;
    for (uint8_t m = 0; m < kRouteModuleCount; m++) {
        b.nodeL[m] = work_ + (2u * m) * kBlock;
        b.nodeR[m] = work_ + (2u * m + 1u) * kBlock;
    }
    b.masterLeft = work_ + (2u * kRouteModuleCount) * kBlock;
    b.masterRight = work_ + (2u * kRouteModuleCount + 1u) * kBlock;
    return b;
}

inline float*& splitLeftRef(RouteBuffers& b_, uint8_t node_) { return (node_ == NODE_MASTER) ? b_.masterLeft : b_.nodeL[node_]; }
inline float*& splitRightRef(RouteBuffers& b_, uint8_t node_) { return (node_ == NODE_MASTER) ? b_.masterRight : b_.nodeR[node_]; }

// The nodes of mask_ ready to be added into: the ones not live yet are cleared.
template <uint16_t kBlock>
inline void splitLive(const RouteBuffers& b_, uint8_t& live_, uint8_t mask_) {
    const uint8_t fresh = static_cast<uint8_t>(mask_ & ~live_);
    for (uint8_t n = 0; n < kRouteNodeCount; n++) {
        if (!(fresh & routeBit(n))) continue;
        memset(routeLeft(b_, n), 0, kBlock * sizeof(float));
        memset(routeRight(b_, n), 0, kBlock * sizeof(float));
    }
    live_ = static_cast<uint8_t>(live_ | mask_);
}

// What a component's share of the master bus came to: null when nothing of it reached the master (silence).
struct SplitOut {
    const float* l;
    const float* r;
};

inline SplitOut splitResult(const RouteBuffers& b_, uint8_t live_) {
    if (!(live_ & routeBit(NODE_MASTER))) return {nullptr, nullptr};
    return {b_.masterLeft, b_.masterRight};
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

// A pair times a (an effect's dry share whose mid and side gains are equal: a times the signal), in place.
template <uint16_t kBlock>
inline void splitScale(float a_, float* l_, float* r_) {
    for (uint16_t i = 0; i < kBlock; i++) {
        l_[i] *= a_;
        r_[i] *= a_;
    }
}

// Module m_'s output passed on as routeBlock passes it (its fade as it stood before the block). Going to one node that
// holds nothing yet, with no fade running, the buffers themselves are handed over (the node's own take the module's
// place): nothing is copied.
template <uint16_t kBlock>
DSPONECOPY inline void splitPassOn(const RoutePatch& patch_, const SplitSnapshot& snap_, RouteBuffers& b_, uint8_t& live_, uint8_t m_) {
    RouteFade fade;
    if (m_ == NODE_REV) {
        if (!(patch_.moduleDest[m_] & routeBit(NODE_MASTER))) return;
        fade.mask = routeBit(NODE_MASTER);
        fade.position = kRouteFadeLength;
    } else {
        fade = snap_.module[m_];
        routeFadeTarget(fade, patch_.moduleDest[m_] & static_cast<uint8_t>(~((routeBit(m_) << 1) - 1)));
    }
    float* l = b_.nodeL[m_];
    float* r = b_.nodeR[m_];
    if (!routeFading(fade)) {
        const uint8_t d = fade.mask;
        if (d == 0) return;
        if (((d & (d - 1)) == 0) && !(live_ & d)) {
            uint8_t n = 0;
            while (!(d & routeBit(n))) n++;
            float*& dl = splitLeftRef(b_, n);
            float*& dr = splitRightRef(b_, n);
            b_.nodeL[m_] = dl, b_.nodeR[m_] = dr;  // (not read again: the pointers stay distinct)
            dl = l, dr = r;
            live_ = static_cast<uint8_t>(live_ | d);
            return;
        }
        splitLive<kBlock>(b_, live_, d);
        routeScatterPair<kBlock>(b_, l, r, d);
        return;
    }
    splitLive<kBlock>(b_, live_, static_cast<uint8_t>(fade.mask | fade.previous));
    routeScatterPairFaded<kBlock>(b_, l, r, fade);
}

// A component's copies of the linear modules, called through one pointer: the walk below is one piece of code for every
// caller (the flash is nearly full; a call per module and component costs nothing heard).
struct SplitOwn {
    bool (*run)(void* ctx_, uint8_t m_, float* l_, float* r_, bool silent_);
    void* ctx;
};
template <typename Own>
inline SplitOwn splitOwnOf(Own& own_) {
    return {[](void* c_, uint8_t m_, float* l_, float* r_, bool s_) { return (*static_cast<Own*>(c_))(m_, l_, r_, s_); }, &own_};
}

// The modules from first_ on, for one component whose node inputs are the live nodes of b_. own_(m, left, right, silent)
// runs the component's copy of linear module m in place (silent: its input is all zero, so a copy at rest may skip the
// work) and says whether it put anything out (false only when it skipped: the pair is still all zero).
template <uint16_t kBlock>
DSPONECOPY inline void splitRun(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, RouteBuffers& b_, uint8_t& live_, uint8_t first_, SplitOwn own_) {
    for (uint8_t m = first_; m < kRouteModuleCount; m++) {
        float* l = b_.nodeL[m];
        float* r = b_.nodeR[m];
        const bool live = (live_ & routeBit(m)) != 0;
        const bool silent = !live || splitSilent<kBlock>(l, r);
        const SplitModule& mod = mods_[m];
        if (mod.kind == SPLIT_OWN) {
            if (!live) splitLive<kBlock>(b_, live_, routeBit(m));  // the copy may still ring: it gets a cleared input
            if (!own_.run(own_.ctx, m, l, r, silent)) continue;
        } else {
            if (silent) continue;  // nothing to pass on
            if (mod.kind == SPLIT_GAIN) {
                if (mod.a != mod.b) {
                    splitGain<kBlock>(mod, l, r);
                } else if (mod.a == 0.0f) {
                    continue;  // no dry: nothing of the component goes on from here
                } else if (mod.a != 1.0f) {
                    splitScale<kBlock>(mod.a, l, r);
                }
            }
        }
        splitPassOn<kBlock>(patch_, snap_, b_, live_, m);
    }
}

// Source index_'s share of the master bus this block (after routeBlock ran: source_ is the same RouteSource it was
// given, whose gain state now holds this block's gains). A panned source ramps from the gains of the last block to this
// block's, as routeScatterLR / routeScatterStereoLR, without changing any state, written straight into the nodes.
template <uint16_t kBlock, typename Own>
inline SplitOut splitSource(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, const RouteSource& source_, uint8_t index_, float* work_, Own own_) {
    RouteBuffers b = splitBuffers<kBlock>(work_);
    uint8_t live = 0;
    if (source_.gainState) {
        const float* srcL = source_.buffer;
        const float* srcR = source_.bufferR ? source_.bufferR : source_.buffer;
        const float* from = snap_.gain[index_];
        const float* to = source_.gainState;
        for (uint8_t n = 0; n < kRouteNodeCount; n++) {
            const float fromL = from[n], fromR = from[kRouteNodeCount + n];
            const float toL = to[n], toR = to[kRouteNodeCount + n];
            if ((fromL == 0.0f) && (toL == 0.0f) && (fromR == 0.0f) && (toR == 0.0f)) continue;
            float* left = routeLeft(b, n);
            float* right = routeRight(b, n);
            const float stepL = (toL - fromL) / static_cast<float>(kBlock), stepR = (toR - fromR) / static_cast<float>(kBlock);
            float gL = fromL, gR = fromR;
            for (uint16_t i = 0; i < kBlock; i++) {
                gL += stepL;
                gR += stepR;
                left[i] = srcL[i] * gL;
                right[i] = srcR[i] * gR;
            }
            live = static_cast<uint8_t>(live | routeBit(n));
        }
    } else if (source_.fade) {
        RouteFade fade = snap_.sourceFade[index_];
        routeFadeTarget(fade, source_.mask);
        splitLive<kBlock>(b, live, routeFading(fade) ? static_cast<uint8_t>(fade.mask | fade.previous) : fade.mask);
        routeScatterFaded<kBlock>(b, source_.buffer, fade);
    } else {
        splitLive<kBlock>(b, live, source_.mask);
        routeScatter<kBlock>(b, source_.buffer, source_.mask);
    }
    splitRun<kBlock>(patch_, snap_, mods_, b, live, 0, splitOwnOf(own_));
    return splitResult(b, live);
}

// Effect module_'s return (its residual resL_ / resR_) followed to the master bus.
template <uint16_t kBlock>
inline SplitOut splitReturn(const RoutePatch& patch_, const SplitSnapshot& snap_, const SplitModule* mods_, uint8_t module_, const float* resL_, const float* resR_, float* work_) {
    RouteBuffers b = splitBuffers<kBlock>(work_);
    uint8_t live = routeBit(module_);
    memcpy(b.nodeL[module_], resL_, kBlock * sizeof(float));
    memcpy(b.nodeR[module_], resR_, kBlock * sizeof(float));
    splitPassOn<kBlock>(patch_, snap_, b, live, module_);
    // only effects follow an effect (the order is fixed), but a linear module after it would pass
    auto pass = [](uint8_t, float*, float*, bool) { return true; };
    splitRun<kBlock>(patch_, snap_, mods_, b, live, static_cast<uint8_t>(module_ + 1), splitOwnOf(pass));
    return splitResult(b, live);
}

#endif
