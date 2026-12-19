// Host-side tests for the stems split (Core/Library/Global/StemSplit.h).
//
// 1. Sums: random patches, sources (faded, masked, panned with ramped gains, stereo), linear modules with moving
//    coefficients (one copy per source) and nonlinear effects with a dry share; the sources' shares plus the
//    effects' returns add up to routeBlock's master bus, block after block, through route changes and fades.
// 2. A source that goes straight to the master is itself; a source through an effect with dry a is a x itself.
// 3. DUB-like patch: effects with no dry (a = b = 0) leave the sources only their direct path.
// 4. splitGain / splitResidual on known numbers.
// (Copies at rest skip their block in 1, as the firmware's do: the split then passes nothing on from them.)

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

#include "StemSplit.h"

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

const uint16_t N = 32;  // I2S_BLOCK_SIZE
const uint8_t S = kSplitMaxSources;

// A linear module: a one-pole low-pass whose coefficient is ramped through the block, then a gain.
struct Lin {
    float s[2] = {0.0f, 0.0f};
};
static float linCoefFrom[3], linCoefTo[3], linGain[3];
static void linRun(uint8_t m_, Lin& st_, float* l_, float* r_) {
    for (uint16_t i = 0; i < N; i++) {
        const float c = linCoefFrom[m_] + (linCoefTo[m_] - linCoefFrom[m_]) * static_cast<float>(i + 1) / N;
        st_.s[0] += c * (l_[i] - st_.s[0]);
        st_.s[1] += c * (r_[i] - st_.s[1]);
        l_[i] = st_.s[0] * linGain[m_];
        r_[i] = st_.s[1] * linGain[m_];
    }
}

// A nonlinear effect with a dry share: out = a mid + b side (per channel sign) + wet, the wet a saturated, delayed mid
// (the reverb also puts a delayed copy of its input on the right only, as the ROOM does).
struct Fx {
    float hist[64] = {};
    uint16_t pos = 0;
};
static void fxRun(uint8_t m_, Fx& st_, const SplitModule& mod_, float* l_, float* r_) {
    for (uint16_t i = 0; i < N; i++) {
        const float mid = 0.5f * (l_[i] + r_[i]), side = 0.5f * (l_[i] - r_[i]);
        const float delayed = st_.hist[(st_.pos + 64 - 17 - 5 * m_) & 63];
        st_.hist[st_.pos] = mid;
        st_.pos = (st_.pos + 1) & 63;
        const float wet = std::tanh(1.7f * delayed) * 0.6f;
        float ol = mod_.a * mid + mod_.b * side + wet;
        float orr = mod_.a * mid - mod_.b * side + wet * 0.8f;
        if (m_ == NODE_REV) orr += 0.3f * delayed;  // a channel the dry share does not describe: it goes into the return
        l_[i] = ol;
        r_[i] = orr;
    }
}

struct World {
    RoutePatch patch;
    RouteState state;
    RouteFade fades[S];
    float gainState[S][kRouteGainStateSize];
    float srcL[S][N], srcR[S][N];
    float gains[S][kRouteNodeCount];
    uint8_t kind[S];  // 0 faded mask, 1 panned mask, 2 per-node gains, 3 plain mask
    bool stereo[S];
    uint8_t mask[S];
    float pan[S][2];
    Lin mainLin[3];
    Lin copyLin[S][3];
    Fx fx[3];
    SplitModule mods[kRouteModuleCount];
    bool modOn[kRouteModuleCount];
};

static RoutePatch randomPatch(std::mt19937& rng_) {
    RoutePatch p;
    for (uint8_t m = 0; m < kRouteModuleCount; m++) {
        uint8_t mask = 0;
        for (uint8_t n = m + 1; n <= NODE_MASTER; n++) {
            if (rng_() % 3 == 0) mask |= routeBit(n);
        }
        if (mask == 0) mask = routeBit(NODE_MASTER);
        p.moduleDest[m] = mask;
    }
    return p;
}

static void runBlocks(World& w_, std::mt19937& rng_, int blocks_, double& worst_, double& level_) {
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    float masterL[N], masterR[N];
    float node[2 * kRouteModuleCount][N];
    for (int b = 0; b < blocks_; b++) {
        // moving sources and settings
        for (uint8_t s = 0; s < S; s++) {
            const bool sounding = (rng_() % 4) != 0;
            for (uint16_t i = 0; i < N; i++) {
                w_.srcL[s][i] = sounding ? u(rng_) * 0.5f : 0.0f;
                w_.srcR[s][i] = sounding ? u(rng_) * 0.5f : 0.0f;
            }
            if (rng_() % 8 == 0) w_.mask[s] = static_cast<uint8_t>(rng_() % (kRouteAllNodes + 1));
            if (rng_() % 6 == 0) {
                w_.pan[s][0] = 0.5f + 0.5f * u(rng_);
                w_.pan[s][1] = 0.5f + 0.5f * u(rng_);
            }
            if (rng_() % 6 == 0) {
                for (uint8_t n = 0; n < kRouteNodeCount; n++) w_.gains[s][n] = (rng_() % 2) ? 0.5f + 0.5f * u(rng_) : 0.0f;
            }
        }
        for (uint8_t m = 0; m < 3; m++) {
            linCoefFrom[m] = linCoefTo[m];
            if (rng_() % 3 == 0) linCoefTo[m] = 0.05f + 0.45f * (0.5f + 0.5f * u(rng_));
        }
        if (rng_() % 20 == 0) w_.patch = randomPatch(rng_);
        for (uint8_t m = 0; m < kRouteModuleCount; m++) {
            if (rng_() % 25 == 0) w_.modOn[m] = !w_.modOn[m];
            if (m < 3) {
                w_.mods[m].kind = w_.modOn[m] ? SPLIT_OWN : SPLIT_PASS;
            } else {
                w_.mods[m].kind = w_.modOn[m] ? SPLIT_GAIN : SPLIT_PASS;
                if (rng_() % 10 == 0) {
                    w_.mods[m].a = 0.5f + 0.5f * u(rng_);
                    w_.mods[m].b = 0.5f + 0.5f * u(rng_);
                }
            }
        }

        RouteSource src[S];
        for (uint8_t s = 0; s < S; s++) {
            switch (w_.kind[s]) {
                case 0: src[s] = {w_.srcL[s], w_.mask[s], &w_.fades[s]}; break;
                case 1: src[s] = {w_.srcL[s], w_.mask[s], nullptr, nullptr, w_.gainState[s], w_.pan[s][0], w_.pan[s][1], w_.stereo[s] ? w_.srcR[s] : nullptr}; break;
                case 2: src[s] = {w_.srcL[s], 0, nullptr, w_.gains[s], w_.gainState[s], w_.pan[s][0], w_.pan[s][1], w_.stereo[s] ? w_.srcR[s] : nullptr}; break;
                default: src[s] = {w_.srcL[s], w_.mask[s], nullptr}; break;
            }
        }

        SplitSnapshot snap;
        splitSnapshot(snap, w_.state, src, S);

        RouteBuffers buf;
        for (uint8_t m = 0; m < kRouteModuleCount; m++) {
            buf.nodeL[m] = node[2 * m];
            buf.nodeR[m] = node[2 * m + 1];
        }
        buf.masterLeft = masterL;
        buf.masterRight = masterR;
        float res[3][2][N];
        routeBlock<N>(w_.patch, w_.state, buf, src, S, [&](uint8_t m_) {
            if (!w_.modOn[m_]) return;
            if (m_ < 3) {
                linRun(m_, w_.mainLin[m_], buf.nodeL[m_], buf.nodeR[m_]);
                return;
            }
            float xl[N], xr[N];
            memcpy(xl, buf.nodeL[m_], sizeof(xl));
            memcpy(xr, buf.nodeR[m_], sizeof(xr));
            fxRun(m_, w_.fx[m_ - 3], w_.mods[m_], buf.nodeL[m_], buf.nodeR[m_]);
            splitResidual<N>(w_.mods[m_], xl, xr, buf.nodeL[m_], buf.nodeR[m_], res[m_ - 3][0], res[m_ - 3][1]);
        });

        // the split
        float sumL[N] = {}, sumR[N] = {};
        float work[2 * kSplitWorkNodes * N];
        for (uint8_t s = 0; s < S; s++) {
            const SplitOut o = splitSource<N>(w_.patch, snap, w_.mods, src[s], s, work, [&](uint8_t m_, float* l_, float* r_, bool silent_) {
                Lin& c = w_.copyLin[s][m_];
                // a copy at rest with nothing coming in may skip the block, as the firmware's do (its output stays all zero)
                if (silent_ && (std::fabs(c.s[0]) < 1e-30f) && (std::fabs(c.s[1]) < 1e-30f)) return false;
                linRun(m_, c, l_, r_);
                return true;
            });
            if (o.l)
                for (uint16_t i = 0; i < N; i++) sumL[i] += o.l[i], sumR[i] += o.r[i];
        }
        for (uint8_t m = NODE_FX1; m <= NODE_REV; m++) {
            if (!w_.modOn[m]) continue;  // an effect that is off gives no return
            const SplitOut o = splitReturn<N>(w_.patch, snap, w_.mods, m, res[m - 3][0], res[m - 3][1], work);
            if (o.l)
                for (uint16_t i = 0; i < N; i++) sumL[i] += o.l[i], sumR[i] += o.r[i];
        }
        for (uint16_t i = 0; i < N; i++) {
            worst_ = std::fmax(worst_, std::fabs(static_cast<double>(sumL[i] - masterL[i])));
            worst_ = std::fmax(worst_, std::fabs(static_cast<double>(sumR[i] - masterR[i])));
            level_ = std::fmax(level_, std::fabs(static_cast<double>(masterL[i])));
        }
    }
}

static void testSums() {
    for (int seed = 1; seed <= 40; seed++) {
        std::mt19937 rng(seed);
        static World w;
        w = World();
        w.patch = (seed % 3 == 0) ? kDefaultRoutePatch : ((seed % 3 == 1) ? kDubRoutePatch : randomPatch(rng));
        for (uint8_t s = 0; s < S; s++) {
            w.kind[s] = static_cast<uint8_t>(rng() % 4);
            w.stereo[s] = (rng() % 2) != 0;
            w.mask[s] = static_cast<uint8_t>(rng() % (kRouteAllNodes + 1));
            w.pan[s][0] = 0.7f, w.pan[s][1] = 0.7f;
            for (uint8_t n = 0; n < kRouteNodeCount; n++) w.gains[s][n] = 0.5f;
            memset(w.gainState[s], 0, sizeof(w.gainState[s]));
        }
        for (uint8_t m = 0; m < 3; m++) linCoefFrom[m] = linCoefTo[m] = 0.2f + 0.1f * m, linGain[m] = 0.9f + 0.2f * m;
        for (uint8_t m = 0; m < kRouteModuleCount; m++) {
            w.modOn[m] = (rng() % 4) != 0;
            w.mods[m].a = 0.8f, w.mods[m].b = 0.6f;
        }
        double worst = 0.0, level = 0.0;
        runBlocks(w, rng, 400, worst, level);
        CHECK(worst < 2e-5, "seed %d: the stems add up to the master bus (worst %.3g)", seed, worst);
        CHECK(level > 0.1, "seed %d: the test signal reaches the master (%.3g)", seed, level);
    }
}

// A layer straight to the master is the layer, panned; through FX2 with dry a it is a times it (and its wet is FX2's).
static void testSimplePaths() {
    RoutePatch p = kDefaultRoutePatch;
    p.moduleDest[NODE_FX2] = routeBit(NODE_MASTER);
    RouteState st;
    SplitModule mods[kRouteModuleCount];
    mods[NODE_FX2].kind = SPLIT_GAIN;
    mods[NODE_FX2].a = 0.25f, mods[NODE_FX2].b = 0.25f;
    float x[N], gs[kRouteGainStateSize] = {}, gs2[kRouteGainStateSize] = {};
    for (uint16_t i = 0; i < N; i++) x[i] = 0.01f * i;
    RouteSource src[2];
    src[0] = {x, routeBit(NODE_MASTER), nullptr, nullptr, gs, 0.5f, 0.75f, nullptr};
    src[1] = {x, routeBit(NODE_FX2), nullptr, nullptr, gs2, 1.0f, 1.0f, nullptr};
    SplitSnapshot snap;
    float work[2 * kSplitWorkNodes * N];
    // two blocks: the first ramps the gains up from 0, the second holds them
    for (int b = 0; b < 2; b++) {
        splitSnapshot(snap, st, src, 2);
        // the gains routeBlock would leave
        for (uint8_t n = 0; n < kRouteNodeCount; n++) {
            gs[n] = (n == NODE_MASTER) ? 0.5f : 0.0f;
            gs[kRouteNodeCount + n] = (n == NODE_MASTER) ? 0.75f : 0.0f;
            gs2[n] = gs2[kRouteNodeCount + n] = (n == NODE_FX2) ? 1.0f : 0.0f;
        }
        SplitOut o = splitSource<N>(p, snap, mods, src[0], 0, work, [](uint8_t, float*, float*, bool) { return true; });
        const float* l = o.l;
        const float* r = o.r;
        bool ok = (l != nullptr);
        for (uint16_t i = 0; i < N; i++) {
            const float g = (b == 0) ? static_cast<float>(i + 1) / N : 1.0f;
            ok = ok && (std::fabs(l[i] - x[i] * 0.5f * g) < 1e-6f) && (std::fabs(r[i] - x[i] * 0.75f * g) < 1e-6f);
        }
        CHECK(ok, "block %d: a layer on the master is the layer at its pan gains", b);
        o = splitSource<N>(p, snap, mods, src[1], 1, work, [](uint8_t, float*, float*, bool) { return true; });
        l = o.l, r = o.r;
        ok = (l != nullptr);
        for (uint16_t i = 0; i < N; i++) {
            const float g = (b == 0) ? static_cast<float>(i + 1) / N : 1.0f;
            ok = ok && (std::fabs(l[i] - x[i] * 0.25f * g) < 1e-6f) && (std::fabs(r[i] - x[i] * 0.25f * g) < 1e-6f);
        }
        CHECK(ok, "block %d: through an effect a layer keeps the dry share", b);
    }
}

// DUB-like: the effects have no dry (a = b = 0) and an effect that is off gives nothing; the layer keeps only its
// EQ -> F1 -> master path, the sends are all in the returns.
static void testDub() {
    const RoutePatch p = kDubRoutePatch;
    SplitSnapshot snap;
    RouteState st;
    SplitModule mods[kRouteModuleCount];
    mods[NODE_EQ].kind = SPLIT_OWN;
    mods[NODE_F1].kind = SPLIT_OWN;
    mods[NODE_F2].kind = SPLIT_OWN;
    for (uint8_t m = NODE_FX1; m <= NODE_REV; m++) mods[m].kind = SPLIT_GAIN, mods[m].a = mods[m].b = 0.0f;
    float x[N], gains[kRouteNodeCount] = {1.0f, 0.0f, 0.6f, 0.0f, 0.4f, 0.3f, 0.0f}, gs[kRouteGainStateSize];
    for (uint16_t i = 0; i < N; i++) x[i] = std::sin(0.3f * i);
    for (uint8_t n = 0; n < kRouteNodeCount; n++) gs[n] = gs[kRouteNodeCount + n] = gains[n];
    RouteSource src = {x, 0, nullptr, gains, gs, 1.0f, 1.0f, nullptr};
    splitSnapshot(snap, st, &src, 1);
    float work[2 * kSplitWorkNodes * N];
    uint8_t ran = 0;
    const SplitOut o = splitSource<N>(p, snap, mods, src, 0, work, [&](uint8_t m_, float* l_, float* r_, bool silent_) {
        ran |= static_cast<uint8_t>(1u << m_);
        if (silent_) return false;  // at rest: skipped
        for (uint16_t i = 0; i < N; i++) l_[i] *= 2.0f, r_[i] *= 2.0f;  // a stand-in linear module
        return true;
    });
    const float* l = o.l;
    const float* r = o.r;
    bool ok = (l != nullptr);
    for (uint16_t i = 0; i < N; i++) ok = ok && (std::fabs(l[i] - 4.0f * x[i]) < 1e-6f) && (std::fabs(r[i] - 4.0f * x[i]) < 1e-6f);
    CHECK(ok, "DUB: a layer's stem is its bus through EQ and FILTER 1 (x 2 x 2), none of its sends");
    CHECK(ran == 0x07, "DUB: every linear copy is asked, a silent one can skip (ran %02x)", ran);
}

static void testGainAndResidual() {
    SplitModule m;
    m.kind = SPLIT_GAIN;
    m.a = 0.5f, m.b = 0.25f;
    float l[N], r[N], yl[N], yr[N], rl[N], rr[N];
    for (uint16_t i = 0; i < N; i++) l[i] = 1.0f, r[i] = 0.0f, yl[i] = 2.0f, yr[i] = -1.0f;
    float xl[N], xr[N];
    memcpy(xl, l, sizeof(xl));
    memcpy(xr, r, sizeof(xr));
    splitGain<N>(m, l, r);
    // mid 0.5, side 0.5: left 0.25 + 0.125, right 0.25 - 0.125
    CHECK(std::fabs(l[0] - 0.375f) < 1e-7f && std::fabs(r[0] - 0.125f) < 1e-7f, "dry share %f %f", l[0], r[0]);
    splitResidual<N>(m, xl, xr, yl, yr, rl, rr);
    CHECK(std::fabs(rl[0] - 1.625f) < 1e-7f && std::fabs(rr[0] + 1.125f) < 1e-7f, "residual %f %f", rl[0], rr[0]);
    SplitModule pass;
    splitResidual<N>(pass, xl, xr, xl, xr, rl, rr);
    CHECK(rl[5] == 0.0f && rr[5] == 0.0f, "a module that passes gives no return");
}

int main() {
    testGainAndResidual();
    testSimplePaths();
    testDub();
    testSums();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
