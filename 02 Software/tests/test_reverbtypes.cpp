// Host-side test of the reverb types (Global/ReverbTypes.h, RoomReverb.h, SpringReverb.h, SpaceReverb.h): the mapping of each type's
// settings, the file block, stability at every extreme, decay, no clicks when a setting moves, the width of the tail, and the loudness of
// each type against the ROOM the unit had until V1.26 (a copy of its Freeverb, roomref.h), so that a song keeps its balance. Run with
// REVERB_CAL=1 to print the measured levels (how reverbOutScale was found).

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "ReverbTypes.h"
#include "roomref.h"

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

static const float kFs = 44100.0f;

static uint32_t rngState = 12345;
static float rnd() {  // -1 .. 1
    rngState = rngState * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int32_t>(rngState)) * (1.0f / 2147483648.0f);
}

// ---- one engine of the new types, with its output scale ----
const uint8_t kRoomRef = 0xFF;  // burstRender's name for the ROOM until V1.26 (roomref.h)

struct Engine {
    uint8_t type = REVERB_SPRING;
    std::vector<float> mem;
    SpringPair sp;
    SpaceReverb sr;
    RoomReverb rm;
    int n = 0;
    void init(uint8_t t, const ReverbSet& s) {
        type = t;
        mem.assign(kReverbPoolFloats, 0.0f);
        if (t == REVERB_SPRING) sp.init(mem.data(), springFromSet(s), kFs);
        else if (t == REVERB_SPACE) sr.init(mem.data(), spaceFromSet(s), kFs);
        else rm.init(mem.data(), roomFromSet(s, kFs), kFs);
        n = 0;
    }
    void set(const ReverbSet& s) {
        if (type == REVERB_SPRING) sp.set(springFromSet(s), kFs);
        else if (type == REVERB_SPACE) sr.set(spaceFromSet(s));
        else rm.set(roomFromSet(s, kFs));
    }
    void process(float in, float& l, float& r) {
        if (type == REVERB_SPRING) sp.process(in, l, r);
        else if (type == REVERB_SPACE) {
            sr.process(in, l, r);
            if ((++n & 31) == 0) sr.renorm();
        } else {
            rm.process(in, l, r);
            if ((++n & 31) == 0) rm.renorm();
        }
        l *= reverbOutScale(type);
        r *= reverbOutScale(type);
    }
};

static double tailRms(const std::vector<float>& l, const std::vector<float>& r, float from, float to) {
    const size_t a = static_cast<size_t>(from * kFs), b = static_cast<size_t>(to * kFs);
    double sum = 0.0;
    for (size_t i = a; i < b && i < l.size(); i++) sum += 0.5 * (static_cast<double>(l[i]) * l[i] + static_cast<double>(r[i]) * r[i]);
    return std::sqrt(sum / static_cast<double>(b - a));
}

static void burstRender(uint8_t type, const ReverbSet& s, float seconds, std::vector<float>& l, std::vector<float>& r) {
    const size_t n = static_cast<size_t>(seconds * kFs);
    l.assign(n, 0.0f);
    r.assign(n, 0.0f);
    rngState = 777;
    if (type == kRoomRef) {
        RoomRef room;
        room.init(s);
        for (size_t i = 0; i < n; i++) {
            const float in = (i < 441) ? 0.5f * rnd() : 0.0f;
            const float y = room.process(in);
            l[i] = r[i] = y;
        }
    } else {
        Engine e;
        e.init(type, s);
        for (size_t i = 0; i < n; i++) {
            const float in = (i < 441) ? 0.5f * rnd() : 0.0f;
            e.process(in, l[i], r[i]);
        }
    }
}

static double t60(const std::vector<float>& l, const std::vector<float>& r) {  // from the energy decay (Schroeder integral), -5 to -25 dB, extended to -60
    const size_t n = l.size();
    std::vector<double> e(n);
    double acc = 0.0;
    for (size_t i = n; i-- > 0;) {
        acc += 0.5 * (static_cast<double>(l[i]) * l[i] + static_cast<double>(r[i]) * r[i]);
        e[i] = acc;
    }
    if (e[0] <= 0.0) return 0.0;
    size_t i5 = 0, i25 = 0;
    for (size_t i = 0; i < n; i++) {
        const double db = 10.0 * std::log10(e[i] / e[0] + 1e-30);
        if (!i5 && db <= -5.0) i5 = i;
        if (!i25 && db <= -25.0) { i25 = i; break; }
    }
    if (!i5 || !i25) return 0.0;
    return 3.0 * static_cast<double>(i25 - i5) / kFs;  // 20 dB in that time: 60 dB in three times as long
}

// ---- tests ----

static void testSets() {
    for (uint8_t t = 0; t < kReverbTypeCount; t++) CHECK(reverbSetValid(reverbDefaultSet(t)), "default set %u is valid", t);
    const ReverbSet room = reverbDefaultSet(REVERB_ROOM);
    CHECK(room.size == 25 && room.decay == 50 && room.damping == 30 && room.surround == kInitialReverbSurroundRoom, "ROOM keeps the unit's old defaults, SURROUND now a width (70 %%)");
    ReverbSet bad = room;
    bad.surround = 21;
    CHECK(!reverbSetValid(bad), "surround past 20");
    bad = room;
    bad.x[3] = 101;
    CHECK(!reverbSetValid(bad), "an extra past 100");
    CHECK(reverbExtraCount(REVERB_ROOM) == 0 && reverbExtraCount(REVERB_SPRING) == 4 && reverbExtraCount(REVERB_SPACE) == 3, "extras per type");
    for (uint8_t t = 0; t < kReverbTypeCount; t++) {
        CHECK(std::strlen(reverbTypeName(t)) == 10, "type name is a ten-character field");
        for (uint8_t i = 0; i < kReverbExtras; i++) {
            const char* h = reverbExtraHeader(t, i);
            CHECK((i < reverbExtraCount(t)) ? (std::strlen(h) == 10) : (std::strlen(h) == 0), "header of extra %u of type %u", i, t);
        }
    }
    CHECK(reverbWidth(0) == 0.0f && reverbWidth(20) == 1.0f && reverbWidth(10) == 0.5f && reverbWidth(250) == 1.0f, "width");
}

static void testMapping() {
    // Every value of every setting maps into the range the engines allow, and moves the right way.
    for (int pass = 0; pass < 8; pass++) {
        float lastSpring[3] = {0, 0, 0};
        for (int v = 0; v <= 100; v++) {
            ReverbSet s = reverbDefaultSet(REVERB_SPRING);
            ReverbSet p = reverbDefaultSet(REVERB_SPACE);
            uint8_t* fs[8] = {&s.size, &s.decay, &s.damping, &s.surround, &s.x[0], &s.x[1], &s.x[2], &s.x[3]};
            uint8_t* fp[8] = {&p.size, &p.decay, &p.damping, &p.surround, &p.x[0], &p.x[1], &p.x[2], &p.x[3]};
            if (pass == 3) { *fs[pass] = static_cast<uint8_t>(v / 5); *fp[pass] = static_cast<uint8_t>(v / 5); }
            else { *fs[pass] = static_cast<uint8_t>(v); *fp[pass] = static_cast<uint8_t>(v); }
            const SpringSettings a = springFromSet(s);
            const SpaceSettings b = spaceFromSet(p);
            CHECK(a.loopLen[0] >= kSpringMinLen && a.loopLen[0] <= kSpringLenMax[0] && a.loopLen[1] >= kSpringMinLen && a.loopLen[1] <= kSpringLenMax[1], "spring lengths %u %u", a.loopLen[0], a.loopLen[1]);
            CHECK(a.stages >= 20 && a.stages <= 80 && a.stages <= kSpringMaxStages, "spring stages %u", a.stages);
            CHECK(a.disp >= 0.35f - 1e-6f && a.disp <= 0.75f + 1e-6f, "spring dispersion %f", a.disp);
            CHECK(a.loopGain >= 0.78f - 1e-6f && a.loopGain <= 0.97f + 1e-6f, "spring gain %f", a.loopGain);
            CHECK(a.lossHz >= 1499.0f && a.lossHz <= 7001.0f, "spring loss %f", a.lossHz);
            CHECK(a.drive >= 1.0f && a.drive <= 3.5f + 1e-6f, "spring drive %f", a.drive);
            CHECK(a.inLpHz >= 2499.0f && a.inLpHz <= 6001.0f, "spring tone %f", a.inLpHz);
            CHECK(b.sizeScale >= kSpaceScaleMin - 1e-6f && b.sizeScale <= 1.0f + 1e-6f, "space scale %f", b.sizeScale);
            CHECK(b.decaySec >= 0.399f && b.decaySec <= 10.01f, "space decay %f", b.decaySec);
            CHECK(b.highRatio >= 0.0799f && b.highRatio <= 1.0001f, "space ratio %f", b.highRatio);
            CHECK(b.diffusion >= 0.0f && b.diffusion <= 0.8001f, "space diffusion %f", b.diffusion);
            CHECK(b.modDepth >= 0.0f && b.modDepth <= 24.0001f && b.modDepth <= kSpaceLayout.depthMax(), "space depth %f", b.modDepth);
            {
                ReverbSet q = reverbDefaultSet(REVERB_ROOM);
                uint8_t* fq[8] = {&q.size, &q.decay, &q.damping, &q.surround, &q.x[0], &q.x[1], &q.x[2], &q.x[3]};
                *fq[pass] = static_cast<uint8_t>((pass == 3) ? v / 5 : v);
                const RoomSettings c = roomFromSet(q, kFs);
                CHECK(c.tail.decaySec >= 0.55f && c.tail.decaySec <= 11.0f, "room decay %f", c.tail.decaySec);
                CHECK(c.tail.highRatio >= 0.1f && c.tail.highRatio <= 0.8f, "room ratio %f", c.tail.highRatio);
                CHECK(c.tail.sizeScale >= kRoomLayout.scaleMin - 1e-6f && c.tail.sizeScale <= 1.0f + 1e-6f, "room scale %f", c.tail.sizeScale);
                CHECK(c.tail.modDepth <= kRoomLayout.depthMax() && c.erCoef > 0.3f && c.erCoef < 0.8f, "room drift %f, reflections %f", c.tail.modDepth, c.erCoef);
            }
            CHECK(b.modRateHz >= 0.0999f && b.modRateHz <= 1.5001f, "space rate %f", b.modRateHz);
            // direction: size and decay and the like only grow (damping makes the loss and the ratio smaller)
            if (pass == 0) { CHECK(v == 0 || a.loopLen[0] >= lastSpring[0], "spring size grows"); lastSpring[0] = a.loopLen[0]; }
            if (pass == 1) { CHECK(v == 0 || a.loopGain >= lastSpring[1], "spring decay grows"); lastSpring[1] = a.loopGain; }
            if (pass == 2) { CHECK(v == 0 || a.lossHz <= lastSpring[2], "spring damping lowers the loss corner"); lastSpring[2] = a.lossHz; }
        }
    }
}

static void testBlock() {
    ReverbSet sets[kReverbTypeCount];
    for (uint8_t t = 0; t < kReverbTypeCount; t++) sets[t] = reverbDefaultSet(t);
    sets[1].x[2] = 99;
    sets[2].surround = 7;
    uint8_t block[kReverbFileSize];
    reverbWriteBlock(REVERB_SPACE, sets, block);
    CHECK(kReverbFileSize == 29 && block[0] == 'R' && block[1] == 'V' && block[2] == 'B' && block[3] == 1 && block[4] == REVERB_SPACE, "header");
    uint8_t type = 9;
    ReverbSet back[kReverbTypeCount];
    CHECK(reverbReadBlock(type, back, block, kReverbFileSize) && type == REVERB_SPACE, "round trip");
    CHECK(std::memcmp(back, sets, sizeof sets) == 0, "the sets come back exactly");
    // Refusals leave the caller's values alone.
    type = 1;
    for (uint8_t t = 0; t < kReverbTypeCount; t++) back[t] = reverbDefaultSet(REVERB_ROOM);
    uint8_t bad[kReverbFileSize];
    std::memcpy(bad, block, sizeof bad);
    CHECK(!reverbReadBlock(type, back, bad, kReverbFileSize - 1) && type == 1, "short");
    bad[4] = 3;
    CHECK(!reverbReadBlock(type, back, bad, kReverbFileSize) && type == 1, "unknown type");
    std::memcpy(bad, block, sizeof bad);
    bad[3] = 2;
    CHECK(!reverbReadBlock(type, back, bad, kReverbFileSize), "other version");
    std::memcpy(bad, block, sizeof bad);
    bad[1] = 'X';
    CHECK(!reverbReadBlock(type, back, bad, kReverbFileSize), "other marker");
    for (uint16_t i = 5; i < kReverbFileSize; i++) {
        std::memcpy(bad, block, sizeof bad);
        const uint16_t within = static_cast<uint16_t>((i - 5) % 8);
        bad[i] = (within == 3) ? 21 : 101;
        CHECK(!reverbReadBlock(type, back, bad, kReverbFileSize), "a value out of range at %u refuses the whole block", i);
    }
    const ReverbSet roomSet = reverbDefaultSet(REVERB_ROOM);
    CHECK(type == 1 && std::memcmp(&back[0], &roomSet, sizeof(ReverbSet)) == 0, "nothing changed by the refusals");
}

static void testMemory() {
    CHECK(springMemoryFloats() == 1700u + 2000u + 16u + 2u * 128u * 5u, "spring memory floats %u", static_cast<unsigned>(springMemoryFloats()));
    CHECK(spaceMemoryFloats() == 20644u, "space memory floats %u", static_cast<unsigned>(spaceMemoryFloats()));
    CHECK(roomMemoryFloats() == 7170u + 64u + 538u + 2112u, "room memory floats %u", static_cast<unsigned>(roomMemoryFloats()));
    CHECK(springMemoryFloats() <= kReverbPoolFloats && spaceMemoryFloats() <= kReverbPoolFloats && roomMemoryFloats() <= kReverbPoolFloats, "the pool holds every type");
    CHECK(static_cast<uint32_t>(kSpaceLayout.line[7]) + kSpaceModHeadroom < 65535u, "line sizes fit 16 bits");
}

static void testStability() {
    // Every combination of the lowest and the highest value of every setting, loud noise in, then silence: finite, bounded, and quiet again.
    int worst = 0;
    double peakAll = 0.0;
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        for (int mask = 0; mask < 256; mask++) {
            ReverbSet s = reverbDefaultSet(type);
            uint8_t* f[8] = {&s.size, &s.decay, &s.damping, &s.surround, &s.x[0], &s.x[1], &s.x[2], &s.x[3]};
            for (int k = 0; k < 8; k++) *f[k] = (mask & (1 << k)) ? ((k == 3) ? 20 : 100) : 0;
            Engine e;
            e.init(type, s);
            rngState = 99 + static_cast<uint32_t>(mask);
            double peak = 0.0;
            bool finite = true;
            for (int i = 0; i < 26000; i++) {
                const float in = (i < 8000) ? rnd() : 0.0f;
                float l, r;
                e.process(in, l, r);
                if (!isFiniteBits(l) || !isFiniteBits(r)) finite = false;
                peak = std::fmax(peak, std::fmax(std::fabs(l), std::fabs(r)));
            }
            CHECK(finite, "type %u mask %d finite", type, mask);
            CHECK(peak < 200.0, "type %u mask %d peak %g", type, mask, peak);
            peakAll = std::fmax(peakAll, peak);
            worst += finite ? 0 : 1;
        }
    }
    std::printf("stability: peak over all extremes %.2f\n", peakAll);
    // The longest tail dies out: after 40 s of silence the output is down at least 60 dB from the peak.
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        ReverbSet s = reverbDefaultSet(type);
        s.decay = 100;
        s.damping = 0;
        Engine e;
        e.init(type, s);
        rngState = 5;
        double peak = 0.0, late = 0.0;
        for (int i = 0; i < 44100 * 40; i++) {
            const float in = (i < 4410) ? rnd() : 0.0f;
            float l, r;
            e.process(in, l, r);
            if (i < 44100 * 8) peak = std::fmax(peak, std::fabs(l));
            if (i >= 44100 * 35) late = std::fmax(late, std::fmax(std::fabs(l), std::fabs(r)));
        }
        CHECK(late < peak * 1e-3, "type %u: the longest tail dies out (late %g, peak %g)", type, late, peak);
    }
}

static void testDecay() {
    // Longer DECAY, longer tail, for each type; and DAMPING shortens it.
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        double last = 0.0;
        for (int d = 10; d <= 90; d += 20) {
            ReverbSet s = reverbDefaultSet(type);
            s.decay = static_cast<uint8_t>(d);
            std::vector<float> l, r;
            burstRender(type, s, 20.0f, l, r);
            const double t = t60(l, r);
            CHECK(t > last, "type %u decay %d: T60 %.2f after %.2f", type, d, t, last);
            last = t;
        }
        ReverbSet bright = reverbDefaultSet(type), dark = reverbDefaultSet(type);
        bright.damping = 0;
        dark.damping = 100;
        std::vector<float> l, r;
        burstRender(type, bright, 12.0f, l, r);
        const double tb = t60(l, r);
        burstRender(type, dark, 12.0f, l, r);
        const double td = t60(l, r);
        CHECK(td < tb, "type %u: DAMPING 100 (%.2f s) is shorter than 0 (%.2f s)", type, td, tb);
    }
    // SPACE: the T60 follows the set reverb time (the highs die sooner, so the broadband time is shorter, not much longer).
    ReverbSet s = reverbDefaultSet(REVERB_SPACE);
    s.damping = 0;
    s.decay = 50;
    std::vector<float> l, r;
    burstRender(REVERB_SPACE, s, 16.0f, l, r);
    const double want = spaceFromSet(s).decaySec, got = t60(l, r);
    std::printf("space T60 set %.2f s, measured %.2f s\n", want, got);
    CHECK(got > want * 0.6 && got < want * 1.4, "space T60 %.2f against %.2f set", got, want);
    // ROOM: as long as the ROOM until V1.26 at the same settings (its defaults, and set big).
    const ReverbSet rooms[2] = {reverbDefaultSet(REVERB_ROOM), ReverbSet{80, 80, 30, 14, {0, 0, 0, 0}}};
    for (const ReverbSet& q : rooms) {
        burstRender(kRoomRef, q, 12.0f, l, r);
        const double old = t60(l, r);
        burstRender(REVERB_ROOM, q, 12.0f, l, r);
        const double now = t60(l, r);
        std::printf("room T60 at size %u decay %u: %.2f s, until V1.26 %.2f s\n", q.size, q.decay, now, old);
        CHECK(now > old * 0.8 && now < old * 1.2, "room T60 %.2f against %.2f", now, old);
    }
}

static double jumpRatio(uint8_t type, int param, int mode) {  // mode 0: nothing moves, 1: a slow sweep, 2: a jump
    ReverbSet s = reverbDefaultSet(type);
    uint8_t* f[8] = {&s.size, &s.decay, &s.damping, &s.surround, &s.x[0], &s.x[1], &s.x[2], &s.x[3]};
    Engine e;
    e.init(type, s);
    rngState = 4242;
    const int total = 44100 * 6;
    std::vector<float> out;
    out.reserve(total);
    float lp = 0.0f;
    for (int i = 0; i < total; i++) {
        lp += 0.3f * (0.5f * rnd() - lp);  // continuous band-limited noise in
        if ((i & 31) == 0) {
            if (mode == 1 && i > 44100) {
                const float phase = std::fmin(1.0f, static_cast<float>(i - 44100) / (3.0f * kFs));
                const int top = (param == 3) ? 20 : 100;
                *f[param] = static_cast<uint8_t>(phase * static_cast<float>(top));
                e.set(s);
            }
            if (mode == 2 && i == 88192) {
                *f[param] = (param == 3) ? 20 : 100;
                e.set(s);
            }
            if (mode == 2 && i == 176384) {
                *f[param] = 0;
                e.set(s);
            }
        }
        float l, r;
        e.process(lp, l, r);
        out.push_back(l);
    }
    // the biggest step between samples against the typical step, over the last four seconds
    double sum = 0.0, big = 0.0;
    size_t n = 0;
    for (size_t i = 88192; i + 1 < out.size(); i++) {
        const double d = std::fabs(static_cast<double>(out[i + 1]) - out[i]);
        sum += d * d;
        big = std::fmax(big, d);
        n++;
    }
    return big / std::sqrt(sum / static_cast<double>(n));
}

static void testNoClicks() {
    // A setting that moves (slowly, or at once) must not click: the biggest step between two samples stays near what a smooth noise gives.
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        const double base = jumpRatio(type, 0, 0);
        double worst = 0.0;
        for (int p = 0; p < 8; p++) {
            for (int mode = 1; mode <= 2; mode++) {
                const double ratio = jumpRatio(type, p, mode);
                worst = std::fmax(worst, ratio);
                if (std::getenv("REVERB_CAL")) std::printf("  type %u param %d mode %d ratio %.2f\n", type, p, mode, ratio);
                CHECK(ratio < 8.5, "type %u parameter %d mode %d: jump ratio %.2f (steady %.2f)", type, p, mode, ratio, base);
            }
        }
        std::printf("clicks: type %u steady jump ratio %.2f, worst while moving %.2f\n", type, base, worst);
    }
}

static void testStereo() {
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        std::vector<float> l, r;
        burstRender(type, reverbDefaultSet(type), 3.0f, l, r);
        double sl = 0, sr = 0, slr = 0;
        for (size_t i = static_cast<size_t>(0.35f * kFs); i < l.size(); i++) {
            sl += static_cast<double>(l[i]) * l[i];
            sr += static_cast<double>(r[i]) * r[i];
            slr += static_cast<double>(l[i]) * r[i];
        }
        const double corr = slr / std::sqrt(sl * sr + 1e-30);
        std::printf("stereo: type %u L/R correlation of the tail %.3f, L/R level difference %.2f dB\n", type, corr, 10.0 * std::log10(sl / sr));
        CHECK(std::fabs(corr) < 0.35, "type %u: the two channels are decorrelated (%.3f)", type, corr);
        CHECK(std::fabs(10.0 * std::log10(sl / sr)) < 3.0, "type %u: the channels are about as loud", type);
    }
}

static void testLevels() {
    // At the default settings each type's tail is as loud as the ROOM's (0.35 to 1.35 s after a click); calibration prints the numbers.
    std::vector<float> l, r;
    burstRender(kRoomRef, reverbDefaultSet(REVERB_ROOM), 3.0f, l, r);
    const double room = tailRms(l, r, 0.35f, 1.35f);
    const bool cal = std::getenv("REVERB_CAL") != nullptr;
    for (uint8_t type = REVERB_ROOM; type <= REVERB_SPACE; type++) {
        burstRender(type, reverbDefaultSet(type), 3.0f, l, r);
        const double rms = tailRms(l, r, 0.35f, 1.35f);
        const double db = 20.0 * std::log10(rms / room);
        std::printf("levels: type %u tail %.5f against ROOM %.5f: %+.2f dB (out scale %.3f -> %.4f for a match)\n", type, rms, room, db, reverbOutScale(type),
                    reverbOutScale(type) * room / rms);
        if (!cal) CHECK(std::fabs(db) < 1.5, "type %u is as loud as the ROOM at the defaults (%+.2f dB)", type, db);
    }
}

static void testPhasors() {
    // The drift oscillators stay on the circle and keep their rate, with the renormalisation once a block.
    std::vector<float> mem(spaceMemoryFloats());
    SpaceReverb sr;
    sr.init(mem.data(), spaceFromSet(reverbDefaultSet(REVERB_SPACE)), kFs);
    for (int i = 0; i < 2000000; i++) {
        float l, r;
        sr.process(0.0f, l, r);
        if ((i & 31) == 31) sr.renorm();
    }
    for (int i = 0; i < kSpaceLines; i++) {
        const float m = sr.lfoC[i] * sr.lfoC[i] + sr.lfoS[i] * sr.lfoS[i];
        CHECK(std::fabs(m - 1.0f) < 1e-3f, "phasor %d on the circle (%g)", i, m);
    }
    // The size glides and arrives exactly.
    SpaceSettings s = spaceFromSet(reverbDefaultSet(REVERB_SPACE));
    s.sizeScale = 1.0f;
    sr.set(s);
    int steps = 0;
    while ((sr.scale != sr.scaleTarget) && steps < 3000000) {
        float l, r;
        sr.process(0.0f, l, r);
        steps++;
    }
    CHECK(sr.scale == 1.0f && steps > 1000, "the space size arrives after %d samples", steps);
    // The spring's loop too.
    SpringPair sp;
    std::vector<float> mem2(springMemoryFloats());
    SpringSettings ss = springFromSet(reverbDefaultSet(REVERB_SPRING));
    sp.init(mem2.data(), ss, kFs);
    ss.loopLen[0] = 1700;
    ss.loopLen[1] = 2000;
    sp.set(ss, kFs);
    steps = 0;
    while (((sp.delay[0] != sp.target[0]) || (sp.delay[1] != sp.target[1])) && steps < 200000) {
        float l, r;
        sp.process(0.0f, l, r);
        steps++;
    }
    CHECK(sp.delay[0] == 1700.0f && sp.delay[1] == 2000.0f, "the spring's loops arrive (%d samples)", steps);
    ss.disp = 0.8f;
    sp.set(ss, kFs);
    steps = 0;
    while ((sp.a != sp.aTarget) && steps < 200000) {
        float l, r;
        sp.process(0.0f, l, r);
        steps++;
    }
    CHECK(sp.a == 0.8f && steps > 5000 && std::fabs(sp.c - (1.0f - 0.64f)) < 1e-6f, "the dispersion arrives after %d samples, c follows", steps);
}

static void testSectionForm() {
    // The section as built (y = a x + (1 - a^2) w, w' = x - a w) is the textbook one (wk = x - a w, y = a wk + w), same output.
    const float a = -0.62f, c = 1.0f - a * a;
    float w1 = 0.0f, w2 = 0.0f;
    rngState = 31;
    double worst = 0.0;
    for (int i = 0; i < 20000; i++) {
        const float x = rnd();
        const float y1 = a * x + c * w1;
        w1 = x - a * w1;
        const float wk = x - a * w2;
        const float y2 = a * wk + w2;
        w2 = wk;
        worst = std::fmax(worst, std::fabs(static_cast<double>(y1) - y2));
    }
    CHECK(worst < 1e-5, "section forms differ by %g", worst);
}

int main() {
    testSets();
    testMapping();
    testBlock();
    testMemory();
    testSectionForm();
    testPhasors();
    testStereo();
    testLevels();
    testDecay();
    testNoClicks();
    testStability();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
