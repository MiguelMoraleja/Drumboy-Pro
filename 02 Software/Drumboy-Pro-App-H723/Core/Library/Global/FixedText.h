// Numbers with decimals as text, without printf's %f (V1.25). The firmware links newlib-nano without its float support (that would
// be "-u _printf_float": about 9 KB of flash and the dtoa code's heap), so "%.1f" printed nothing on the unit: the channel strip's
// values, the CHAIN page's lines and the LFO's frequency came out blank, while the PC tests (glibc) showed them. Everything that
// shows a number with decimals goes through here; test_fixedtext checks it against printf.
#ifndef __FIXEDTEXT_H
#define __FIXEDTEXT_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// v_ with decimals_ (0 to 3) after the point, rounded to nearest; plus_ puts a '+' before a number that is not negative (as "%+.1f");
// width_ pads on the left with spaces (as "%10.1f"). A value past +-1e9 (or not a number) shows as the limit.
// One copy for the whole firmware (it is called from many places).
__attribute__((noinline)) inline void fixedText(char* out_, size_t size_, float v_, uint8_t decimals_, bool plus_ = false, uint8_t width_ = 0) {
    if ((out_ == nullptr) || (size_ == 0)) return;
    static const uint32_t kScale[4] = {1u, 10u, 100u, 1000u};
    const uint8_t dec = (decimals_ > 3) ? 3 : decimals_;
    float v = v_;
    if (!(v > -1.0e9f)) v = -1.0e9f;  // (NaN ends here too)
    if (v > 1.0e9f) v = 1.0e9f;
    const bool negative = v < 0.0f;
    const double a = negative ? -static_cast<double>(v) : static_cast<double>(v);
    const uint64_t n = static_cast<uint64_t>(a * static_cast<double>(kScale[dec]) + 0.5);
    const uint64_t whole = n / kScale[dec], frac = n % kScale[dec];
    const char* sign = (negative && (n > 0)) ? "-" : (plus_ ? "+" : "");
    char body[24];
    if (dec == 0) snprintf(body, sizeof body, "%s%lu", sign, static_cast<unsigned long>(whole));
    else snprintf(body, sizeof body, "%s%lu.%0*lu", sign, static_cast<unsigned long>(whole), static_cast<int>(dec), static_cast<unsigned long>(frac));
    size_t len = 0;
    while (body[len] != 0) len++;
    size_t o = 0;
    for (size_t pad = (width_ > len) ? width_ - len : 0; (pad > 0) && (o + 1 < size_); pad--) out_[o++] = ' ';
    for (size_t i = 0; (i < len) && (o + 1 < size_); i++) out_[o++] = body[i];
    out_[o] = 0;
}

#endif
