// Host-side tests for the step edit screen geometry (NoteView.h).

#include <cstdio>
#include <vector>

#include "NoteView.h"
#include "fakelcd.h"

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

int main() {
    // The band of the edit cursor and the play position: below the condition dots and the rows of the beats, above the tallest velocity bar.
    CHECK(kNoteViewBandY > kNoteViewDotY + 3 + 1, "the band is below the dots: %u", kNoteViewBandY);
    CHECK(kNoteViewBandY + kNoteViewBandHeight < kNoteViewVelBase - kNoteViewVelHeight, "the band is above the velocity bars");
    CHECK(kNoteViewBandY + kNoteViewBandHeight <= kNoteViewVelBase - kNoteViewVelHeight - 2, "and clear of them by two rows");
    CHECK(kNoteViewBlockY + kNoteViewBlockHeight < kNoteViewBandY && kNoteViewDotY + 4 <= kNoteViewBandY, "and clear of the blocks and the dots (the clearing stops at the dots' bottom)");
    CHECK(4 + kNoteViewCursorHeight <= kNoteViewBandHeight, "the triangle, 4 rows down in the band, fits");
    {
        uint16_t width = 0;
        for (uint16_t r = 0; r < kNoteViewCursorHeight; r++) {
            const uint16_t w = static_cast<uint16_t>(2 * noteViewCursorHalfWidth(r) + 1);
            CHECK(w >= width && w <= 9 && (w % 2) == 1, "row %u is %u px", r, w);
            width = w;
        }
        CHECK(noteViewCursorHalfWidth(0) == 0 && noteViewCursorHalfWidth(kNoteViewCursorHeight - 1) == 4, "from a point to nine pixels");
    }
    // The band drawn on a pixel buffer: only inside the band, the cursor at its point, the play line over it, and redrawing clears the old ones.
    {
        const uint32_t song = 6400;
        for (uint32_t at : {0u, 1u, 800u, 3200u, 6399u}) {
            FakeLcd lcd;
            lcd.dirtyArea();
            const int32_t cx = noteViewX(at, song), px = noteViewX((at + 1600) % song, song);
            noteViewDrawBand(lcd, 0x0000, cx, 0xFFFF, px, 0xFFE0);
            int outside = 0, inside = 0;
            for (int y = 0; y < FakeLcd::H; y++) {
                for (int x = 0; x < FakeLcd::W; x++) {
                    if (!lcd.touched[y * FakeLcd::W + x]) continue;
                    const bool in = (x >= kNoteViewX - 8) && (x < kNoteViewX + kNoteViewWidth + 8) && (y >= kNoteViewBandY) && (y < kNoteViewBandY + kNoteViewBandHeight);
                    (in ? inside : outside)++;
                }
            }
            CHECK(outside == 0 && inside > 0, "at %u: %d pixels outside the band", at, outside);
            CHECK(lcd.pixels[(kNoteViewBandY + 4 + kNoteViewCursorHeight - 1) * FakeLcd::W + cx] == 0xFFFF, "the triangle's base is white at the cursor (%u)", at);
            CHECK(lcd.pixels[(kNoteViewBandY + 4) * FakeLcd::W + cx] == 0xFFFF && lcd.pixels[(kNoteViewBandY + 1) * FakeLcd::W + cx] == 0xFFFF, "the tip and the stem");
            CHECK(lcd.pixels[(kNoteViewBandY + 2) * FakeLcd::W + px] == 0xFFE0 || px == cx || px == cx - 1, "the play line is yellow at its point");
            CHECK(lcd.offscreen == 0 && lcd.outsideArea == 0, "inside the lane area");
            // Drawn again with the cursor moved and no play line: nothing is left of the first drawing (the band equals a fresh drawing of the second).
            noteViewDrawBand(lcd, 0x0000, noteViewX(4000, song), 0xFFFF, -1, 0xFFE0);
            FakeLcd fresh;
            fresh.dirtyArea();
            noteViewDrawBand(fresh, 0x0000, noteViewX(4000, song), 0xFFFF, -1, 0xFFE0);
            bool same = true;
            for (int y = kNoteViewBandY; y < kNoteViewBandY + kNoteViewBandHeight; y++) {
                for (int x = kNoteViewX - 8; x < kNoteViewX + kNoteViewWidth + 8; x++) same = same && (lcd.pixels[y * FakeLcd::W + x] == fresh.pixels[y * FakeLcd::W + x]);
            }
            CHECK(same, "redrawing leaves no trace of the old cursor or play line (%u)", at);
            if (at == 800) {
                FakeLcd pic;
                pic.dirtyArea();
                noteViewDrawBand(pic, 0x0000, noteViewX(800, song), 0xFFFF, px, 0xFFE0);
                pic.dump("noteview_band");
            }
        }
        // No cursor, no play line: the band is clear.
        FakeLcd e;
        e.dirtyArea();
        noteViewDrawBand(e, 0x0000, -1, 0xFFFF, -1, 0xFFE0);
        int lit = 0;
        for (int x = kNoteViewX; x < kNoteViewX + kNoteViewWidth; x++) lit += (e.pixels[(kNoteViewBandY + 8) * FakeLcd::W + x] != 0x0000) ? 1 : 0;
        CHECK(lit == 0, "an empty band is black");
    }
    // The automation rows: between the velocity lane's baseline and the chance lane's top, inside the lane area, three rows that do not touch.
    {
        CHECK(kNoteViewAutoY > kNoteViewVelBase + 2, "the rows are below the velocity baseline: %u", kNoteViewAutoY);
        CHECK(noteViewAutoRowY(2) + kNoteViewAutoRowHeight + 1 < kNoteViewChanceBase - kNoteViewChanceHeight, "and above the chance lane's top bar");
        CHECK(noteViewAutoRowY(1) - noteViewAutoRowY(0) == kNoteViewAutoRowStep && kNoteViewAutoRowStep >= kNoteViewAutoRowHeight + 3, "three rows with room for their frames");
        const uint32_t song = 6400;
        AutoLaneData lanes[3];
        for (auto& l : lanes) autoClearLane(l);
        autoAdd(lanes[0], 800, 1600, song);        // DROP: a half note
        autoAdd(lanes[1], 3200, 3201, song);       // ECHO: one interval, still visible
        autoAdd(lanes[1], 6000, 6400, song);       // ECHO: up to the end
        autoAdd(lanes[2], 0, 6400, song);          // REVERB: the whole song
        const uint16_t colors[3] = {0xF800, 0xFFE0, 0x07E0};
        FakeLcd lcd;
        lcd.dirtyArea();
        noteViewDrawAuto(lcd, 0x0000, lanes, song, 1, 0x4208, 0x07FF, colors);
        int outside = 0, inside = 0;
        const int top = kNoteViewAutoY - 2, bottom = kNoteViewAutoY - 2 + 3 * kNoteViewAutoRowStep;
        for (int y = 0; y < FakeLcd::H; y++) {
            for (int x = 0; x < FakeLcd::W; x++) {
                if (!lcd.touched[y * FakeLcd::W + x]) continue;
                const bool in = (x >= kNoteViewX - 4) && (x < kNoteViewX + kNoteViewWidth + 4) && (y >= top) && (y < bottom);
                (in ? inside : outside)++;
            }
        }
        CHECK(outside == 0 && inside > 0 && lcd.offscreen == 0 && lcd.outsideArea == 0, "the rows are drawn inside their strip (%d outside)", outside);
        auto px = [&lcd](int x, int y) { return lcd.pixels[y * FakeLcd::W + x]; };
        const int y0 = noteViewAutoRowY(0), y1 = noteViewAutoRowY(1), y2 = noteViewAutoRowY(2);
        CHECK(px(noteViewX(800, song) + 3, y0 + 4) == 0xF800 && px(noteViewX(1600, song) + 3, y0 + 4) == 0x0000, "a DROP event is red where it is and not after its end");
        CHECK(px(noteViewX(3200, song), y1 + 4) == 0xFFE0 && px(noteViewX(3200, song) + 2, y1 + 4) == 0xFFE0, "an event of one interval is three pixels wide");
        CHECK(px(kNoteViewX + kNoteViewWidth - 2, y1 + 4) == 0xFFE0, "an event up to the song end reaches the plot's right edge");
        CHECK(px(kNoteViewX + 100, y2 + 4) == 0x07E0 && px(kNoteViewX + kNoteViewWidth - 3, y2 + 4) == 0x07E0, "the REVERB lane is green all along");
        CHECK(px(kNoteViewX + 300, y0 + 4) == 0x0000 && px(kNoteViewX + 300, y1 + 4) == 0x0000, "empty places are black");
        CHECK(px(kNoteViewX + 300, y1 - 1) == 0x07FF && px(kNoteViewX + 300, y0 - 1) == 0x4208 && px(kNoteViewX + 300, y2 + kNoteViewAutoRowHeight) == 0x4208, "the selected lane has the bright frame, the others the dim one");
        {   // a picture to look at: the three rows with the cursor and the play line
            noteViewDrawBand(lcd, 0x0000, noteViewX(800, song), 0xFFFF, noteViewX(2400, song), 0xFFE0);
            lcd.dump("noteview_auto");
        }
        // Redrawing with another selection leaves no trace of the first.
        noteViewDrawAuto(lcd, 0x0000, lanes, song, 2, 0x4208, 0x07FF, colors);
        CHECK(px(kNoteViewX + 300, y1 - 1) == 0x4208 && px(kNoteViewX + 300, y2 - 1) == 0x07FF, "the frame moved with the selection");
        // No lane selected, no events: only the frames.
        AutoLaneData none[3];
        for (auto& l : none) autoClearLane(l);
        noteViewDrawAuto(lcd, 0x0000, none, song, -1, 0x4208, 0x07FF, colors);
        CHECK(px(noteViewX(800, song) + 3, y0 + 4) == 0x0000 && px(kNoteViewX + 300, y2 - 1) == 0x4208, "no events: black rows in dim frames");
    }
    // x positions
    CHECK(noteViewX(0, 3200) == kNoteViewX && noteViewX(3199, 3200) == kNoteViewX + 850, "x ends: %u", noteViewX(3199, 3200));
    CHECK(noteViewX(1600, 3200) == kNoteViewX + 425 && noteViewX(99999, 3200) == noteViewX(3199, 3200) && noteViewX(5, 0) == kNoteViewX, "x middle");
    uint16_t prev = 0;
    for (uint32_t i = 0; i < 3200; i += 7) {
        CHECK(noteViewX(i, 3200) >= prev && noteViewX(i, 3200) < kNoteViewX + kNoteViewWidth, "monotonic at %u", i);
        prev = noteViewX(i, 3200);
    }
    // 64 beats on a loop: no two beats of a 1/32 grid share a pixel column of their bars.
    const uint32_t song = 6400;  // two bars
    for (uint32_t k = 1; k < 64; k++) {
        const uint16_t a = noteViewX((k - 1) * song / 64, song), b = noteViewX(k * song / 64, song);
        CHECK(b - a >= 13, "step %u is %u px", k, b - a);
    }
    CHECK(kNoteViewBarWidth < 13 && kNoteViewBlockWidth < 13, "bars fit a 1/32 step");
    // Blocks
    CHECK(noteViewBlockWidth(false, 0, 0, 3200) == kNoteViewBlockWidth, "plain beat");
    CHECK(noteViewBlockWidth(true, 0, 1600, 3200) == noteViewX(1600, 3200) - noteViewX(0, 3200), "a fill lasts");
    CHECK(noteViewBlockWidth(true, 100, 100, 3200) == kNoteViewBlockWidth && noteViewBlockWidth(true, 100, 105, 3200) == kNoteViewBlockWidth, "a tiny fill is not narrower than a beat");
    uint16_t from, to;
    noteViewSpan(kNoteViewX, kNoteViewBlockWidth, from, to);
    CHECK(from == kNoteViewX - 2 && to == kNoteViewX + kNoteViewBlockWidth + 1, "span at the left edge: %u..%u", from, to);
    noteViewSpan(kNoteViewX + kNoteViewWidth - 1, kNoteViewBlockWidth, from, to);
    CHECK(to == kNoteViewX + kNoteViewWidth + 3 && from < to, "span at the right edge: %u..%u", from, to);
    // Heights
    CHECK(noteViewVelHeight(0) == 0 && noteViewVelHeight(1) == 1 && noteViewVelHeight(127) == 100 && noteViewVelHeight(200) == 100 && noteViewVelHeight(64) == 50, "velocity bars: %u %u", noteViewVelHeight(1), noteViewVelHeight(64));
    CHECK(noteViewChanceHeight(0) == 0 && noteViewChanceHeight(100) == 60 && noteViewChanceHeight(50) == 30 && noteViewChanceHeight(255) == 60, "chance bars");
    uint16_t last = 0;
    for (int v = 0; v <= 127; v++) {
        CHECK(noteViewVelHeight(static_cast<uint8_t>(v)) >= last, "velocity monotonic at %d", v);
        last = noteViewVelHeight(static_cast<uint8_t>(v));
    }
    // Rows fit the lane area and do not overlap.
    CHECK(kNoteViewTitleY >= 131 && kNoteViewRulerY > kNoteViewTitleY + 9 && kNoteViewTickY > kNoteViewRulerY + 7 && kNoteViewBlockY > kNoteViewTickY + kNoteViewTickHeight, "top rows");
    CHECK(kNoteViewDotY > kNoteViewBlockY + kNoteViewBlockHeight && kNoteViewVelBase - kNoteViewVelHeight > kNoteViewDotY + 3, "dots above the velocity lane");
    CHECK(kNoteViewChanceBase - kNoteViewChanceHeight > kNoteViewVelBase + 2 && kNoteViewChanceBase < 440 && kNoteViewX + kNoteViewWidth < 936, "lanes fit");
    // Ruler
    std::vector<int> ticks, bars;
    const uint16_t n = noteViewRuler(6400, 3200, 800, [&](uint16_t x, bool bar, uint16_t number) {
        ticks.push_back(x);
        if (bar) bars.push_back(number);
    });
    CHECK(n == 8 && ticks.size() == 8 && bars.size() == 2 && bars[0] == 1 && bars[1] == 2, "ruler: %u ticks, %zu bars", n, bars.size());
    CHECK(noteViewRuler(0, 3200, 800, [](uint16_t, bool, uint16_t) {}) == 0 && noteViewRuler(3200, 3200, 0, [](uint16_t, bool, uint16_t) {}) == 0, "empty ruler");
    CHECK(noteViewRuler(3200, 0, 400, [](uint16_t, bool, uint16_t) {}) == 8, "no bar length still ticks");
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
