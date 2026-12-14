// Host-side test of FixedText.h: numbers with decimals as text without printf's %f, which the firmware's newlib-nano does not have
// (it printed nothing). The text must be what printf gives here; and no firmware source may use a float conversion again.

#include <dirent.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "FixedText.h"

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

static uint32_t rngState = 99;
static float rnd() {  // 0 .. 1
    rngState = rngState * 1664525u + 1013904223u;
    return static_cast<float>(rngState >> 8) * (1.0f / 16777216.0f);
}

// True when v sits so near a rounding tie at d decimals that printf (round half to even on the exact binary value) and a rounding
// to nearest may differ.
static bool nearTie(float v, int d) {
    const double s = std::fabs(static_cast<double>(v)) * std::pow(10.0, d);
    return std::fabs(s - std::floor(s) - 0.5) < 1e-4;
}

static void testAgainstPrintf() {
    const float fixed[] = {0.0f, 1.0f, -1.0f, 9.99f, 10.0f, 999.4f, 1234.5678f, -0.04f, 0.04f, 12.0f, 100.0f, -60.0f, 3.14159f, 0.001f, 25000.0f};
    for (int d = 0; d <= 3; d++) {
        for (int k = 0; k < 4000; k++) {
            float v;
            if (k < static_cast<int>(sizeof fixed / sizeof fixed[0])) v = fixed[k];
            else v = (rnd() - 0.5f) * ((k % 3 == 0) ? 2.0f : ((k % 3 == 1) ? 200.0f : 40000.0f));
            if (nearTie(v, d)) continue;
            for (int plus = 0; plus <= 1; plus++) {
                char fmt[16], want[48], got[48];
                snprintf(fmt, sizeof fmt, plus ? "%%+.%df" : "%%.%df", d);
                snprintf(want, sizeof want, fmt, static_cast<double>(v));
                fixedText(got, sizeof got, v, static_cast<uint8_t>(d), plus != 0);
                // printf writes -0.0 for a small negative number; the unit shows 0.0 (+0.0): both are fine to read
                if ((want[0] == '-') && (std::strspn(want + 1, "0.") == std::strlen(want + 1))) continue;
                CHECK(std::strcmp(want, got) == 0, "%g with %d decimals%s: printf '%s', fixedText '%s'", static_cast<double>(v), d, plus ? " and a sign" : "", want, got);
            }
        }
    }
    char got[24];
    fixedText(got, sizeof got, 1.25f, 1, false, 10);
    CHECK(std::strcmp(got, "       1.3") == 0 || std::strcmp(got, "       1.2") == 0, "width: '%s'", got);
    fixedText(got, sizeof got, 4.47f, 1, false, 10);
    CHECK(std::strcmp(got, "       4.5") == 0, "width 10: '%s'", got);
    fixedText(got, sizeof got, -0.0004f, 1, true);
    CHECK(std::strcmp(got, "+0.0") == 0, "a small negative number is +0.0: '%s'", got);
    fixedText(got, sizeof got, NAN, 1);
    CHECK(std::strcmp(got, "-1000000000.0") == 0, "not a number: '%s'", got);
    fixedText(got, sizeof got, 2.0e12f, 0);
    CHECK(std::strcmp(got, "1000000000") == 0, "the limit: '%s'", got);
    char small[4];
    fixedText(small, sizeof small, 123.456f, 2);
    CHECK(std::strcmp(small, "123") == 0, "cut to the buffer: '%s'", small);
}

// No float conversion in a format string of the firmware's code (comments aside).
static void scanFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) return;
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        n++;
        const size_t comment = line.find("//");
        std::string code = (comment == std::string::npos) ? line : line.substr(0, comment);
        // only what is inside string literals
        std::string lit;
        bool inside = false;
        for (size_t i = 0; i < code.size(); i++) {
            if (code[i] == '\\' && inside) {
                i++;
                continue;
            }
            if (code[i] == '"') {
                inside = !inside;
                lit += ' ';
                continue;
            }
            if (inside) lit += code[i];
        }
        for (size_t p = 0; p < lit.size(); p++) {
            if (lit[p] != '%') continue;
            if ((p + 1 < lit.size()) && (lit[p + 1] == '%')) {
                p++;
                continue;
            }
            size_t q = p + 1;
            while ((q < lit.size()) && std::strchr("-+ #0", lit[q]) && lit[q]) q++;
            while ((q < lit.size()) && (std::isdigit(static_cast<unsigned char>(lit[q])) || lit[q] == '*')) q++;
            bool precision = false;
            if ((q < lit.size()) && (lit[q] == '.')) {
                precision = true;
                q++;
                while ((q < lit.size()) && (std::isdigit(static_cast<unsigned char>(lit[q])) || lit[q] == '*')) q++;
            }
            while ((q < lit.size()) && std::strchr("lLh", lit[q]) && lit[q]) q++;
            if (q >= lit.size()) continue;
            const char c = lit[q];
            if ((c == 'f') || (precision && std::strchr("FeEgG", c))) {
                CHECK(false, "%s:%d uses '%s', which prints nothing on the unit: use fixedText (FixedText.h)", path.c_str(), n, lit.substr(p, q - p + 1).c_str());
            }
        }
    }
}

static void scanDir(const std::string& dir, const char* ext1, const char* ext2) {
    DIR* d = opendir(dir.c_str());
    CHECK(d != nullptr, "the folder %s", dir.c_str());
    if (d == nullptr) return;
    int files = 0;
    while (dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        const auto ends = [&name](const char* x) { const size_t l = std::strlen(x); return (name.size() > l) && (name.compare(name.size() - l, l, x) == 0); };
        if (ends(ext1) || ends(ext2)) {
            scanFile(dir + "/" + name);
            files++;
        }
    }
    closedir(d);
    CHECK(files > 0, "files in %s", dir.c_str());
}

int main() {
    testAgainstPrintf();
    const std::string app = "../Drumboy-Pro-App-H723/Core";
    scanDir(app + "/Library/Global", ".h", ".hpp");
    scanDir(app + "/Library/Controller", ".cpp", ".h");
    scanDir(app + "/Library/Lcd", ".cpp", ".h");
    scanDir(app + "/Library/Dac", ".cpp", ".h");
    scanDir(app + "/Src", ".cpp", ".c");
    std::printf("test_fixedtext: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
