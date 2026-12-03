// Host-side test of the autopan (Global/AutoPan.h): the position an LFO gives a pan, the gains between the whole steps, the master balance
// against the MIXER page's own table (read from Global.h), the slew and the song block.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "AutoPan.h"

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

static bool near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

static void testPosition() {
    CHECK(apanPosition(20, 0.5f, 1.0f) == 20.0f, "the middle of the LFO leaves the pan where it is");
    CHECK(apanPosition(20, 0.0f, 0.0f) == 20.0f && apanPosition(7, 1.0f, 0.0f) == 7.0f, "a depth of 0 leaves it");
    CHECK(apanPosition(20, 0.0f, 1.0f) == 0.0f && apanPosition(20, 1.0f, 1.0f) == 40.0f, "full depth around the centre sweeps wall to wall");
    CHECK(near(apanPosition(20, 1.0f, 0.5f), 30.0f, 1e-5f) && near(apanPosition(20, 0.0f, 0.25f), 15.0f, 1e-5f), "half and a quarter of the depth");
    CHECK(apanPosition(35, 1.0f, 1.0f) == 40.0f && apanPosition(5, 0.0f, 1.0f) == 0.0f, "kept between the walls");
    CHECK(apanPosition(35, 0.0f, 1.0f) == 15.0f, "around a pan that is not the centre: 35 - 20");
    CHECK(apanPosition(20, NAN, 1.0f) == 20.0f && apanPosition(20, 0.0f, INFINITY) == 20.0f, "a bad LFO value changes nothing");
    CHECK(apanPosition(NAN, 0.5f, 1.0f) == 20.0f && apanPosition(200, 0.5f, 1.0f) == 40.0f && apanPosition(-3, 0.5f, 1.0f) == 0.0f, "a bad base is brought into range");
    // Monotone in d, inside the walls, for every base and depth.
    for (int base = 0; base <= 40; base++) {
        for (float dep = 0.0f; dep <= 1.0f; dep += 0.125f) {
            float last = -1.0f;
            for (float d = 0.0f; d <= 1.0f; d += 0.0625f) {
                const float p = apanPosition(static_cast<float>(base), d, dep);
                CHECK(p >= 0.0f && p <= 40.0f && p >= last, "base %d depth %.3f d %.3f: %.3f", base, static_cast<double>(dep), static_cast<double>(d), static_cast<double>(p));
                last = p;
            }
        }
    }
}

static void testGains() {
    // At every whole step it is Pan.h's gain.
    for (uint8_t p = 0; p <= kPanMax; p++) {
        float l1, r1, l2, r2;
        panGains(p, l1, r1);
        apanGains(static_cast<float>(p), l2, r2);
        CHECK(near(l1, l2, 1e-5f) && near(r1, r2, 1e-5f), "step %u: %f %f against %f %f", p, static_cast<double>(l1), static_cast<double>(r1), static_cast<double>(l2), static_cast<double>(r2));
    }
    // Constant power everywhere between the steps, and no jump from one to the next at a step of 1/16.
    float lastL = 0, lastR = 0;
    bool first = true;
    for (float p = 0.0f; p <= 40.0f; p += 0.0625f) {
        float l, r;
        apanGains(p, l, r);
        CHECK(near(l * l + r * r, 2.0f, 1e-4f), "power at %.4f", static_cast<double>(p));
        if (!first) CHECK(std::fabs(l - lastL) < 0.05f && std::fabs(r - lastR) < 0.05f, "no jump at %.4f", static_cast<double>(p));
        lastL = l;
        lastR = r;
        first = false;
    }
    float l, r;
    apanGains(NAN, l, r);
    CHECK(near(l, 1.0f, 1e-5f) && near(r, 1.0f, 1e-5f), "a bad position is the centre");
    apanGains(-5.0f, l, r);
    CHECK(near(l, 1.41421356f, 1e-5f) && near(r, 0.0f, 1e-5f), "past the left wall is the wall");
}

// The MIXER page's PAN table, read from Global.h: the master balance must be that table at every whole step.
static void testBalanceTable() {
    std::ifstream in("../Drumboy-Pro-App-H723/Core/Library/Global/Global.h");
    CHECK(in.good(), "Global.h opens");
    std::stringstream all;
    all << in.rdbuf();
    const std::string text = all.str();
    const size_t at = text.find("kMixerPanDataLibrary[] = {");
    CHECK(at != std::string::npos, "the table is in Global.h");
    if (at == std::string::npos) return;
    const std::string body = text.substr(at, text.find("};", at) - at);
    std::vector<std::pair<int, int>> rows;
    std::istringstream lines(body);
    std::string line;
    while (std::getline(lines, line)) {
        int a = 0, b = 0;
        if (std::sscanf(line.c_str(), " {\"%*[^\"]\", %d, %d}", &a, &b) == 2) rows.push_back({a, b});
    }
    CHECK(rows.size() == static_cast<size_t>(kPanMax) + 1, "41 rows, found %zu", rows.size());
    for (size_t i = 0; i < rows.size() && i <= kPanMax; i++) {
        float l, r;
        apanBalanceIndex(static_cast<float>(i), l, r);
        CHECK(near(l, static_cast<float>(rows[i].first), 1e-4f) && near(r, static_cast<float>(rows[i].second), 1e-4f), "row %zu: %f %f against %d %d", i, static_cast<double>(l), static_cast<double>(r), rows[i].first, rows[i].second);
    }
    // Between the steps the indices are between those of the two steps, and move in one direction.
    float lastL = 101.0f, lastR = -1.0f;
    for (float p = 0.0f; p <= 40.0f; p += 0.125f) {
        float l, r;
        apanBalanceIndex(p, l, r);
        CHECK(l >= 0.0f && l <= 100.0f && r >= 0.0f && r <= 100.0f && l <= lastL && r >= lastR, "monotone at %.3f", static_cast<double>(p));
        lastL = l;
        lastR = r;
    }
    float l, r;
    apanBalanceIndex(NAN, l, r);
    CHECK(l == 100.0f && r == 100.0f, "a bad position is the centre");
}

static void testSlew() {
    CHECK(apanSlew(10.0f, 10.5f, 2.0f) == 10.5f && apanSlew(10.0f, 9.0f, 2.0f) == 9.0f, "a small move is taken at once");
    CHECK(apanSlew(10.0f, 40.0f, 2.0f) == 12.0f && apanSlew(10.0f, 0.0f, 2.0f) == 8.0f, "a jump is taken in steps");
    float v = 0.0f;
    int blocks = 0;
    while (v != 40.0f && blocks < 100) {
        v = apanSlew(v, 40.0f, kApanMasterSlew);
        blocks++;
    }
    CHECK(blocks == 20, "a jump across the whole range takes 20 blocks (15 ms): %d", blocks);
    CHECK(apanSlew(NAN, 7.0f, 2.0f) == 7.0f && apanSlew(5.0f, NAN, 2.0f) == 5.0f && apanSlew(NAN, NAN, 2.0f) == 20.0f, "bad values do not stay");
}

static void testBlock() {
    uint8_t assign[kApanDests], back[kApanDests], block[kApanFileSize];
    for (uint8_t i = 0; i < kApanDests; i++) assign[i] = static_cast<uint8_t>(i);
    apanWriteBlock(assign, block);
    CHECK(block[0] == 'A' && block[1] == 'P' && block[2] == 'N' && block[3] == 1 && kApanFileSize == 15, "the marker and the size");
    memset(back, 99, sizeof back);
    CHECK(apanReadBlock(back, block, kApanFileSize) && memcmp(back, assign, sizeof back) == 0, "a round trip");
    assign[3] = 11;
    assign[10] = 200;
    apanWriteBlock(assign, block);
    CHECK(block[4 + 3] == 0 && block[4 + 10] == 0, "a number out of range is written as none");
    block[4 + 5] = 77;
    CHECK(apanReadBlock(back, block, kApanFileSize) && back[5] == 0, "and read as none");
    memset(back, 55, sizeof back);
    CHECK(!apanReadBlock(back, block, kApanFileSize - 1) && back[0] == 55, "a short block is refused, nothing changed");
    block[3] = 2;
    CHECK(!apanReadBlock(back, block, kApanFileSize) && back[0] == 55, "another version is refused");
    block[3] = 1;
    block[1] = 'X';
    CHECK(!apanReadBlock(back, block, kApanFileSize) && back[0] == 55, "another marker is refused");
}

int main() {
    testPosition();
    testGains();
    testBalanceTable();
    testSlew();
    testBlock();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
