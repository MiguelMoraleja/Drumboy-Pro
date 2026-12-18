// Reverb audition (V1.22, backlog 77): renders the ROOM reverb the firmware has always had (a faithful copy of its Freeverb layout and
// constants, Global.h and Controller::processAudioReverb) next to the SPRING and SPACE types as the firmware builds them (the settings
// go through ReverbTypes.h: springFromSet, spaceFromSet, reverbWidth, reverbOutScale, the same as the unit's REVERB page 2),
// on a snare and a one-drop groove, as 44.1 kHz 16-bit stereo WAV files, and prints what can be measured about each: the decay time,
// how smooth the tail's spectrum is (a diffuse tail's level varies by about 5.6 dB from one frequency to the next; a metallic one
// by more) and how different the two channels are.
//
//   g++ -std=gnu++14 -O2 -I"../Drumboy-Pro-App-H723/Core/Library/Global" reverb_audition.cpp -o reverb_audition && ./reverb_audition OUTDIR
//
// Every file is the dry drums plus the reverb of the snare and the rim (the sends of a dub mix), with the reverb return at the same
// loudness in all of them (the RMS of the first second of the tail after the lone snare is matched), so the files differ in character,
// not in level.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <complex>
#include <string>
#include <vector>

#include "ReverbTypes.h"

static const float kFs = 44100.0f;

// ---- The reverb the firmware has today -------------------------------------------------------------------------------
// (Global.h: struct Reverb, processReverbComb, processReverbAllpass; Controller.cpp: processAudioReverb. The left output is the
// reverb, the right one the same signal `surround` seconds later.)
struct OldRoomReverb {
    static const uint16_t kComb[8];
    static const uint16_t kAp[4];
    std::vector<float> comb[8], ap[4], pre, sur;
    uint16_t ci[8] = {0}, ai[4] = {0};
    float cf[8] = {0}, fb = 0.8f, d1 = 0.2f, d2 = 0.8f, apFb = 0.35f;
    uint16_t preW = 0, preR = 0, surW = 0, surR = 0;
    void init(uint8_t size_, uint8_t decay_, uint8_t damping_, uint8_t preDelayIdx_ms_, uint8_t surroundIdx_ms_) {
        for (int i = 0; i < 8; i++) comb[i].assign(kComb[i], 0.0f);
        for (int i = 0; i < 4; i++) ap[i].assign(kAp[i], 0.0f);
        pre.assign(4500, 0.0f);
        sur.assign(900, 0.0f);
        fb = 0.70f + (size_ / 100.0f) * 0.15f + (decay_ / 100.0f) * 0.13f;
        d1 = 0.05f + (damping_ / 100.0f) * 0.45f;
        d2 = 1.0f - d1;
        const uint16_t lag = static_cast<uint16_t>(kFs * preDelayIdx_ms_ * 0.001f);
        preW = lag;
        preR = 0;
        const uint16_t sl = static_cast<uint16_t>(kFs * surroundIdx_ms_ * 0.001f);
        surW = sl;
        surR = 0;
    }
    void process(float in_, float& l_, float& r_) {
        float x = in_ + 1.0e-9f;
        pre[preW] = x;
        const float rin = pre[preR];
        if (++preW >= 4500) preW = 0;
        if (++preR >= 4500) preR = 0;
        const float inComb = rin * 0.015f;
        float sum = 0.0f;
        for (int i = 0; i < 8; i++) {
            const float out = comb[i][ci[i]];
            cf[i] = out * d2 + cf[i] * d1;
            comb[i][ci[i]] = inComb + cf[i] * fb;
            if (++ci[i] >= kComb[i]) ci[i] = 0;
            sum += out;
        }
        float v = sum;
        for (int i = 0; i < 4; i++) {
            const float b = ap[i][ai[i]];
            const float o = b - v;
            ap[i][ai[i]] = v + b * apFb;
            if (++ai[i] >= kAp[i]) ai[i] = 0;
            v = o;
        }
        sur[surW] = v;
        l_ = v;
        r_ = sur[surR];
        if (++surW >= 900) surW = 0;
        if (++surR >= 900) surR = 0;
    }
};
const uint16_t OldRoomReverb::kComb[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
const uint16_t OldRoomReverb::kAp[4] = {225, 556, 441, 341};

// ---- Anything that takes a mono sample and gives a stereo pair -------------------------------------------------------
struct Engine {
    virtual ~Engine() {}
    virtual void process(float in_, float& l_, float& r_) = 0;
};
struct RoomEngine : Engine {
    OldRoomReverb r;
    RoomEngine(uint8_t size_, uint8_t decay_, uint8_t damping_) { r.init(size_, decay_, damping_, 5, 5); }
    void process(float in_, float& l_, float& r_) override { r.process(in_, l_, r_); }
};
// SPRING and SPACE as the firmware runs them: the settings of a type (ReverbSet) through the mappings of ReverbTypes.h, the engine's
// output times reverbOutScale, and SURROUND as the width of the pair (Controller::processAudioReverb).
struct TypeEngine : Engine {
    uint8_t type;
    ReverbSet set;
    SpringPair spring;
    SpaceReverb space;
    RoomReverb room;
    std::vector<float> mem;
    TypeEngine(uint8_t type_, const ReverbSet& set_) : type(type_), set(set_) {
        mem.assign(type_ == REVERB_SPRING ? springMemoryFloats() : (type_ == REVERB_SPACE ? spaceMemoryFloats() : roomMemoryFloats()), 0.0f);
        if (type == REVERB_SPRING) {
            spring.init(mem.data(), springFromSet(set), kFs);
        } else if (type == REVERB_SPACE) {
            space.init(mem.data(), spaceFromSet(set), kFs);
        } else {
            room.init(mem.data(), roomFromSet(set, kFs), kFs);
        }
    }
    void process(float in_, float& l_, float& r_) override {
        float l, r;
        if (type == REVERB_SPRING) {
            spring.process(in_, l, r);
        } else if (type == REVERB_SPACE) {
            space.process(in_, l, r);
        } else {
            room.process(in_, l, r);
        }
        if ((++n & 31) == 0) {
            if (type == REVERB_SPACE) space.renorm();
            if (type == REVERB_ROOM) room.renorm();
        }
        const float k = reverbOutScale(type), width = reverbWidth(set.surround);
        const float mid = 0.5f * (l + r) * k, side = 0.5f * (l - r) * k * width;
        l_ = mid + side;
        r_ = mid - side;
    }
    uint32_t n = 0;
};

// ---- Drums, synthesised (there are no samples in the repository) -------------------------------------------------------
static uint32_t rngState = 12345;
static float noise() {
    rngState = rngState * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<int32_t>(rngState)) * (1.0f / 2147483648.0f);
}
struct OnePole {
    float s = 0.0f;
    float lp(float x, float hz) {
        s += (1.0f - expf(-6.2831853f * hz / kFs)) * (x - s);
        return s;
    }
};
static std::vector<float> kick() {
    std::vector<float> v(static_cast<size_t>(0.45f * kFs));
    float ph = 0.0f;
    for (size_t n = 0; n < v.size(); n++) {
        const float t = n / kFs;
        const float f = 42.0f + 95.0f * expf(-t / 0.028f);
        ph += 6.2831853f * f / kFs;
        float s = sinf(ph) * expf(-t / 0.16f) * 1.1f;
        v[n] = tanhf(s) * 0.9f;
    }
    return v;
}
static std::vector<float> snare() {
    std::vector<float> v(static_cast<size_t>(0.5f * kFs));
    OnePole h1, h2;
    for (size_t n = 0; n < v.size(); n++) {
        const float t = n / kFs;
        const float w = noise();
        const float hp = w - h1.lp(w, 1500.0f);
        const float tone = sinf(6.2831853f * 188.0f * t) * 0.6f + sinf(6.2831853f * 330.0f * t) * 0.3f;
        const float hp2 = hp - h2.lp(hp, 1500.0f);
        v[n] = (tone * expf(-t / 0.055f) * 0.8f + hp2 * expf(-t / 0.10f) * 0.9f) * 0.8f;
    }
    return v;
}
static std::vector<float> rim() {
    std::vector<float> v(static_cast<size_t>(0.12f * kFs));
    OnePole h;
    for (size_t n = 0; n < v.size(); n++) {
        const float t = n / kFs;
        const float w = noise();
        const float hp = w - h.lp(w, 3000.0f);
        v[n] = (sinf(6.2831853f * 1720.0f * t) * 0.6f + sinf(6.2831853f * 820.0f * t) * 0.5f) * expf(-t / 0.011f) * 0.7f + hp * expf(-t / 0.004f) * 0.4f;
    }
    return v;
}
static std::vector<float> hat() {
    std::vector<float> v(static_cast<size_t>(0.09f * kFs));
    OnePole h, h2;
    for (size_t n = 0; n < v.size(); n++) {
        const float t = n / kFs;
        const float w = noise();
        const float a = w - h.lp(w, 7000.0f);
        v[n] = (a - h2.lp(a, 7000.0f)) * expf(-t / 0.028f) * 0.35f;
    }
    return v;
}
static void addAt(std::vector<float>& bus, const std::vector<float>& s, double at_, float gain_) {
    const size_t start = static_cast<size_t>(at_ * kFs);
    for (size_t i = 0; i < s.size() && start + i < bus.size(); i++) bus[start + i] += s[i] * gain_;
}

// ---- Rendering --------------------------------------------------------------------------------------------------------
struct Scene {
    std::vector<float> dry;    // the drums as they are
    std::vector<float> send;   // what goes to the reverb (the snare and the rim)
    size_t snareStart, snareEnd;  // where the lone snare hit and its tail are (the part the levels are matched on)
};

static Scene makeScene() {
    const float totalSec = 5.5f + 13.0f;
    Scene sc;
    sc.dry.assign(static_cast<size_t>(totalSec * kFs), 0.0f);
    sc.send = sc.dry;
    const auto K = kick(), S = snare(), R = rim(), H = hat();
    // 1. a lone snare, then silence for its tail
    addAt(sc.dry, S, 0.10, 1.0f);
    addAt(sc.send, S, 0.10, 1.0f);
    sc.snareStart = static_cast<size_t>(0.10 * kFs);
    sc.snareEnd = static_cast<size_t>(5.0 * kFs);
    // 2. four bars of one-drop at 92 BPM: the kick and the snare together on the third beat, the rim on the 'and' of the fourth, hats on the off-beats
    const double beat = 60.0 / 92.0, t0 = 5.5;
    for (int bar = 0; bar < 4; bar++) {
        const double b0 = t0 + bar * 4 * beat;
        addAt(sc.dry, K, b0 + 2 * beat, 1.0f);
        addAt(sc.dry, S, b0 + 2 * beat, 0.9f);
        addAt(sc.send, S, b0 + 2 * beat, 0.9f);
        if (bar % 2 == 1) {
            addAt(sc.dry, R, b0 + 3.5 * beat, 0.8f);
            addAt(sc.send, R, b0 + 3.5 * beat, 0.8f);
        }
        for (int h = 0; h < 8; h++) addAt(sc.dry, H, b0 + (h + 0.5) * 0.5 * beat * 1.0, (h % 2) ? 0.55f : 0.35f);
        if (bar == 0 || bar == 2) addAt(sc.dry, K, b0, 0.9f);
    }
    return sc;
}

struct Return {
    std::vector<float> l, r;
};

static Return run(Engine& e, const std::vector<float>& send) {
    Return out;
    out.l.resize(send.size());
    out.r.resize(send.size());
    for (size_t n = 0; n < send.size(); n++) e.process(send[n], out.l[n], out.r[n]);
    return out;
}

static float rms(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to) {
    double s = 0;
    for (size_t i = from; i < to; i++) s += static_cast<double>(a[i]) * a[i] + static_cast<double>(b[i]) * b[i];
    return static_cast<float>(sqrt(s / (2.0 * (to - from))));
}

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        perror(path.c_str());
        return;
    }
    const uint32_t n = static_cast<uint32_t>(l.size()), dataBytes = n * 4, rate = 44100;
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f);
    w32(36 + dataBytes);
    fwrite("WAVEfmt ", 1, 8, f);
    w32(16);
    w16(1);
    w16(2);
    w32(rate);
    w32(rate * 4);
    w16(4);
    w16(16);
    fwrite("data", 1, 4, f);
    w32(dataBytes);
    for (uint32_t i = 0; i < n; i++) {
        const float a = fmaxf(-1.0f, fminf(1.0f, l[i])), b = fmaxf(-1.0f, fminf(1.0f, r[i]));
        const int16_t x = static_cast<int16_t>(lrintf(a * 32767.0f)), y = static_cast<int16_t>(lrintf(b * 32767.0f));
        fwrite(&x, 2, 1, f);
        fwrite(&y, 2, 1, f);
    }
    fclose(f);
}

// ---- Measurements -----------------------------------------------------------------------------------------------------
typedef std::complex<double> cd;
static void fft(std::vector<cd>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * M_PI / len;
        const cd wl(cos(ang), sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cd w(1);
            for (size_t j = 0; j < len / 2; j++) {
                const cd u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

struct Measure {
    double t60 = 0, rough = 0, corr = 0, edtMs = 0;
};

// The impulse response of an engine (a click) measured: RT60 from the Schroeder integral (the time its level takes to fall from -5 to
// -35 dB, doubled), the roughness (the standard deviation in dB of the magnitude spectrum of 0.5 s of the tail, 200 Hz to 6 kHz) and the
// correlation of the two channels over the tail.
static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r);
static Measure measure(Engine& e, const std::string& irPath = "") {
    const size_t N = static_cast<size_t>(12.0f * kFs);
    std::vector<float> l(N), r(N);
    for (size_t n = 0; n < N; n++) e.process(n == 0 ? 1.0f : 0.0f, l[n], r[n]);
    if (!irPath.empty()) {  // the click response, for looking at (the first 4 seconds)
        float peak = 1e-9f;
        for (size_t n = 0; n < static_cast<size_t>(4 * kFs); n++) peak = fmaxf(peak, fmaxf(fabsf(l[n]), fabsf(r[n])));
        std::vector<float> a(l.begin(), l.begin() + static_cast<long>(4 * kFs)), b(r.begin(), r.begin() + static_cast<long>(4 * kFs));
        for (size_t n = 0; n < a.size(); n++) {
            a[n] = a[n] / peak * 0.9f;
            b[n] = b[n] / peak * 0.9f;
        }
        writeWav(irPath, a, b);
    }
    Measure m;
    std::vector<double> edc(N);
    double acc = 0;
    for (size_t n = N; n-- > 0;) {
        acc += static_cast<double>(l[n]) * l[n] + static_cast<double>(r[n]) * r[n];
        edc[n] = acc;
    }
    const double total = edc[0];
    double t5 = -1, t35 = -1;
    for (size_t n = 0; n < N; n++) {
        const double db = 10.0 * log10(edc[n] / total + 1e-30);
        if (t5 < 0 && db <= -5.0) t5 = n / kFs;
        if (t35 < 0 && db <= -35.0) {
            t35 = n / kFs;
            break;
        }
    }
    m.t60 = (t35 > 0 && t5 >= 0) ? (t35 - t5) * 2.0 : -1.0;
    // the tail 0.3 s to 0.8 s after the click
    const size_t a = static_cast<size_t>(0.3f * kFs), len = 32768;
    std::vector<cd> X(len), Y(len);
    for (size_t i = 0; i < len; i++) {
        const double w = 0.5 - 0.5 * cos(2 * M_PI * i / (len - 1));  // Hann
        X[i] = cd(l[a + i] * w, 0);
        Y[i] = cd(r[a + i] * w, 0);
    }
    fft(X);
    fft(Y);
    std::vector<double> db;
    for (size_t k = static_cast<size_t>(200.0 * len / kFs); k < static_cast<size_t>(6000.0 * len / kFs); k++) db.push_back(20.0 * log10(std::abs(X[k]) + 1e-20));
    double mean = 0;
    for (double d : db) mean += d;
    mean /= db.size();
    double var = 0;
    for (double d : db) var += (d - mean) * (d - mean);
    m.rough = sqrt(var / db.size());
    double sll = 0, srr = 0, slr = 0;
    for (size_t i = a; i < a + static_cast<size_t>(1.0f * kFs); i++) {
        sll += static_cast<double>(l[i]) * l[i];
        srr += static_cast<double>(r[i]) * r[i];
        slr += static_cast<double>(l[i]) * r[i];
    }
    m.corr = slr / sqrt(sll * srr + 1e-30);
    return m;
}

int main(int argc, char** argv) {
    const std::string outDir = (argc > 1) ? argv[1] : ".";
    const Scene sc = makeScene();

    struct Entry {
        std::string name, label;
        Engine* (*make)();
    };
    const Entry entries[] = {
        {"1_room_current_default", "ROOM as it is now (size 25, decay 50, damping 30: the defaults)", [] { return static_cast<Engine*>(new RoomEngine(25, 50, 30)); }},
        {"2_room_current_big", "ROOM as it is now, set big (size 80, decay 80, damping 30)", [] { return static_cast<Engine*>(new RoomEngine(80, 80, 30)); }},
        {"1b_room_new_default", "ROOM rebuilt (V1.26), its defaults (size 25, decay 50, damping 30, surround 70 %)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_ROOM, reverbDefaultSet(REVERB_ROOM))); }},
        {"2b_room_new_big", "ROOM rebuilt (V1.26), set big (size 80, decay 80, damping 30, surround 70 %)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_ROOM, ReverbSet{80, 80, 30, 14, {0, 0, 0, 0}})); }},
        {"3_spring_default", "SPRING at its defaults (size 45, decay 50, damping 30, twang 50, drip 50, crack 30, tone 50)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_SPRING, reverbDefaultSet(REVERB_SPRING))); }},
        {"4_spring_long", "SPRING, a long dub tank (size 75, decay 85, damping 45, drip 80)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_SPRING, ReverbSet{75, 85, 45, 20, {50, 80, 30, 40}})); }},
        {"5_space_default", "SPACE at its defaults (size 40, decay 65, damping 50, diffuse 78, drift 50, speed 35)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_SPACE, reverbDefaultSet(REVERB_SPACE))); }},
        {"6_space_large", "SPACE, large and long (size 100, decay 85, damping 55)", [] { return static_cast<Engine*>(new TypeEngine(REVERB_SPACE, ReverbSet{100, 85, 55, 20, {78, 60, 30, 0}})); }},
    };

    // The level every return is brought to: the RMS of the first second of the tail after the lone snare (0.25 s to 1.25 s after it),
    // -22 dB below full scale: clearly audible against the drums, as a dub return is.
    const float target = 0.08f;
    printf("%-26s %8s %10s %10s %8s\n", "reverb", "T60 (s)", "roughness", "L/R corr.", "gain");
    std::vector<std::vector<float>> allL, allR;
    float peak = 0.0f;
    double refNs = 0.0;
    for (const Entry& en : entries) {
        Engine* e = en.make();
        const auto t0 = std::chrono::steady_clock::now();
        const Return r = run(*e, sc.send);
        const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / static_cast<double>(sc.send.size());
        if (refNs == 0.0) refNs = ns;
        const float own = rms(r.l, r.r, static_cast<size_t>(0.35f * kFs), static_cast<size_t>(1.35f * kFs));
        const float g = target / (own + 1e-12f);
        delete e;
        std::vector<float> L(sc.dry.size()), R(sc.dry.size());
        const float send = 1.0f;
        for (size_t n = 0; n < L.size(); n++) {
            L[n] = sc.dry[n] + r.l[n] * g * send;
            R[n] = sc.dry[n] + r.r[n] * g * send;
            peak = fmaxf(peak, fmaxf(fabsf(L[n]), fabsf(R[n])));
        }
        Engine* e2 = en.make();
        const Measure m = measure(*e2, getenv("IR") ? outDir + "/ir_" + en.name + ".wav" : "");
        delete e2;
        printf("%-26s %8.2f %10.2f %10.2f %8.2f   %5.1f ns/sample, %.1fx the first\n", en.name.c_str(), m.t60, m.rough, m.corr, g, ns, ns / refNs);
        allL.push_back(L);
        allR.push_back(R);
    }
    // one common level for every file (the loudest peak at -1 dB), so that they stay comparable
    const float scale = 0.89f / peak;
    printf("peak before scaling %.2f, scale %.3f\n", peak, scale);
    for (size_t i = 0; i < allL.size(); i++) {
        for (size_t n = 0; n < allL[i].size(); n++) {
            allL[i][n] *= scale;
            allR[i][n] *= scale;
        }
        writeWav(outDir + "/" + entries[i].name + ".wav", allL[i], allR[i]);
    }
    return 0;
}
