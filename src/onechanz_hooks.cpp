// onechanz - ReXGlue Recompiled Project
// Game-specific hooks go here. The old game's hooks (addresses of another binary) were dropped.

#include "generated/default/onechanz_funcs.h"
#include "port_settings.h"

namespace onechanz {
PortSettings& Settings() {
  static PortSettings settings;
  return settings;
}
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry) { return registry.Register(Settings()); }
}  // namespace onechanz

// Frame pacing. Two game threads (their timer arms at 0x825741F8 and 0x8257C650, title update 0.0.2.3) re-arm a
// one-shot timer for 1/60 s *after* each tick, so every frame also pays the host's timer wake-up
// latency (~0.8 ms) and settles at 17.5 ms frames, 57 FPS. Hand the timer the time left to a
// fixed schedule instead, so latency doesn't accumulate. Ticks stay at least a period minus 1 ms
// apart (the console never ticks closer than a period); a late tick restarts the schedule.
// Limitation: game logic advances a fixed step per tick, so a faster tick only speeds the game up.
#include <algorithm>
#include <chrono>
#include <iterator>
#include <rex/ppc/midasm.h>
namespace {
void PaceTimer(std::chrono::steady_clock::time_point& next, PPCRegister& r4) {
  if (r4.s64 <= 0 || !onechanz::Settings().frame_pacing.Get()) return;  // <= 0: the game's own no-wait mode
  using Clock = std::chrono::steady_clock;
  using std::chrono::milliseconds, std::chrono::nanoseconds;
  const nanoseconds period(r4.s64 * 100);  // due time, 100 ns units
  const nanoseconds shortest = period - milliseconds(1);
  const auto now = Clock::now();
  next += period;
  nanoseconds due = std::chrono::duration_cast<nanoseconds>(next - now);
  if (due < shortest || due > period) {
    due = std::clamp(due, shortest, period);
    next = now + due;
  }
  r4.s64 = due.count() / 100;
}
}  // namespace
REX_MIDASM_HOOK(FrameTickA, (PPCRegister& r4)) {
  static std::chrono::steady_clock::time_point next;
  PaceTimer(next, r4);
}
REX_MIDASM_AT(FrameTickA, 0x825741F8, before, r4);
REX_MIDASM_HOOK(FrameTickC, (PPCRegister& r4)) {
  static std::chrono::steady_clock::time_point next;
  PaceTimer(next, r4);
}
REX_MIDASM_AT(FrameTickC, 0x8257C650, before, r4);

// Proportional text. Latin runs are drawn from the half-width font (font00.xpr hnk_00, 16x32-texel
// cells) with every character a whole cell apart, so "title" reads "t i t l e". sub_8257A6E0 splits a
// string into Shift-JIS and Latin runs; sub_8257A510 gives each Latin character a column and row byte,
// and sub_82579770 builds its quad at x = column * 16. Instead: record a per-character offset that
// starts the glyph at its ink's left edge and advances by its ink width plus kTextGap, and fix the
// pen after the run and the width the renderer centers with. Ink columns from hnk_00's alpha > 48.
namespace {
struct Ink {
  u8 left, right;  // ink columns [left, right) of the 16-texel cell
};
constexpr Ink kInk[] = {  // characters 33..126
    {7, 10}, {5, 10}, {3, 14}, {3, 14}, {1, 15}, {2, 14}, {4, 7}, {4, 10}, {6, 11}, {4, 11}, {3, 14}, {6, 9},
    {5, 12}, {5, 8}, {5, 12}, {3, 13}, {4, 10}, {3, 13}, {3, 13}, {3, 13}, {4, 13}, {3, 13}, {4, 13}, {3, 14},
    {3, 14}, {5, 8}, {6, 10}, {3, 13}, {2, 13}, {3, 13}, {3, 13}, {0, 15}, {1, 15}, {3, 15}, {2, 15}, {3, 15},
    {3, 14}, {2, 11}, {1, 15}, {3, 14}, {6, 9}, {3, 13}, {3, 14}, {3, 13}, {1, 15}, {3, 14}, {1, 15}, {2, 14},
    {1, 15}, {2, 15}, {1, 13}, {2, 14}, {2, 13}, {2, 15}, {1, 15}, {2, 14}, {1, 14}, {3, 14}, {5, 11}, {5, 12},
    {5, 11}, {3, 11}, {3, 14}, {5, 10}, {3, 14}, {3, 14}, {3, 13}, {2, 13}, {2, 13}, {5, 11}, {2, 13}, {3, 12},
    {6, 9}, {6, 10}, {4, 13}, {6, 8}, {2, 15}, {3, 13}, {3, 14}, {3, 13}, {3, 14}, {5, 12}, {3, 13}, {5, 11},
    {3, 12}, {3, 13}, {1, 15}, {4, 13}, {3, 13}, {3, 12}, {5, 10}, {7, 10}, {6, 11}, {3, 14},
};
static_assert(std::size(kInk) == 127 - 33);
constexpr float kCell = 16, kTextGap = 2, kTextSpace = 6;

bool Proportional() { return onechanz::Settings().proportional_text.Get(); }
float Advance(u32 ch) {  // texels; a cell for anything not in the table
  if (ch == ' ') return kTextSpace;
  if (ch > 32 && ch < 127) return kInk[ch - 33].right - kInk[ch - 33].left + kTextGap;
  return kCell;
}
float LeftBearing(u32 ch) { return ch > 32 && ch < 127 ? kInk[ch - 33].left : 0; }

// Per draw: x offset of each (row, column) quad from its cell, and the pen of each row.
thread_local float glyph_offset[256][256];
thread_local float row_pen[256];
thread_local float run_width;  // width of the row last laid out
thread_local const u8* measured;
}  // namespace

// sub_8257A510, per Latin character (r11), before it becomes column r29 of row r28.
REX_MIDASM_HOOK(TextLayoutChar, (u32 ch, u32 row, u32 col)) {
  row &= 0xff, col &= 0xff;
  if (col == 0) row_pen[row] = 0;
  glyph_offset[row][col] = row_pen[row] - LeftBearing(ch) - col * kCell;
  row_pen[row] += Advance(ch);
  run_width = row_pen[row];
}
REX_MIDASM_AT(TextLayoutChar, 0x8257A5A4, before, r11, r28, r29);

// sub_82579770, each quad corner: x (f0, already column * 16 * scale f31) before it is stored.
REX_MIDASM_HOOK(TextGlyphX, (PPCContext& c, u8* entry)) {
  if (Proportional()) c.f0.f64 = float(c.f0.f64 + glyph_offset[entry[1]][entry[0]] * c.f31.f64);
}
REX_MIDASM_AT(TextGlyphX, 0x825799A4, before, ctx, r30);

// sub_8257A6E0, after a Latin run (r31 bytes) that a Shift-JIS run follows on the same line: the
// game moves the pen 16 per byte next; make the sum the run's proportional width. The run is empty
// when a line starts with Shift-JIS (an indent), and run_width is then still an earlier line's.
REX_MIDASM_HOOK(TextRunAdvance, (PPCContext& c, u32 bytes)) {
  if (Proportional() && bytes) c.f31.f64 = float(c.f31.f64 + run_width - bytes * kCell);
}
REX_MIDASM_AT(TextRunAdvance, 0x8257A910, before, ctx, r31);

// sub_82578C90 measures the widest line as 16 per byte (times scale f1) for centering and right
// alignment. Remember the string, then swap in the proportional width before the scale.
REX_MIDASM_HOOK(TextMeasureStart, (u8* text)) { measured = text; }
REX_MIDASM_AT(TextMeasureStart, 0x82578C90, before, r3);
REX_MIDASM_HOOK(TextMeasureWidth, (PPCContext& c)) {
  if (!Proportional() || !measured) return;
  float line = 0, widest = 0;
  for (const u8* p = measured; *p; ++p) {
    if (*p == '\n') {
      widest = std::max(widest, line), line = 0;
    } else if ((*p >= 0x81 && *p <= 0x9F) || (*p >= 0xE0 && *p <= 0xEF)) {
      line += 2 * kCell;  // a Shift-JIS character
      if (p[1]) ++p;
    } else {
      line += Advance(*p);
    }
  }
  c.f0.f64 = std::max(widest, line);
}
REX_MIDASM_AT(TextMeasureWidth, 0x82578CF4, before, ctx);

// The other text path: sub_8257A440 -> sub_82579E90 draws Shift-JIS runs, and also whole strings for
// some screens (the in-game item menu, sub_822F74E8), where sub_82579AA0 swaps Latin characters for
// their full-width glyphs (32-texel cells, font pages f8140/f8240). Same idea with that font: offset
// each quad from its cell in sub_82578FA8, which other drawers share, so only inside sub_82579E90.
namespace {
constexpr Ink kWideInk[] = {  // characters 33..126 as drawn full-width; {0, 0}: no glyph (a space)
    {9, 25}, {0, 0}, {4, 28}, {3, 23}, {0, 0}, {4, 30}, {10, 21}, {17, 27}, {7, 17}, {7, 25}, {2, 30}, {2, 6},
    {1, 31}, {4, 9}, {1, 31}, {6, 28}, {8, 19}, {6, 28}, {5, 26}, {4, 28}, {5, 27}, {5, 27}, {3, 26}, {4, 28},
    {5, 27}, {13, 17}, {13, 17}, {2, 29}, {2, 30}, {3, 30}, {6, 27}, {2, 30}, {2, 28}, {5, 28}, {5, 27}, {5, 29},
    {7, 27}, {6, 25}, {3, 27}, {6, 28}, {14, 16}, {4, 24}, {5, 26}, {6, 26}, {2, 30}, {6, 28}, {3, 29}, {7, 29},
    {1, 27}, {5, 27}, {4, 28}, {3, 29}, {5, 27}, {4, 30}, {1, 31}, {2, 28}, {3, 29}, {4, 28}, {19, 29}, {4, 28},
    {3, 13}, {11, 23}, {1, 31}, {0, 0}, {6, 25}, {6, 25}, {6, 24}, {5, 24}, {6, 26}, {10, 23}, {7, 25}, {7, 25},
    {14, 18}, {9, 19}, {10, 27}, {15, 17}, {3, 31}, {8, 26}, {7, 27}, {7, 26}, {7, 25}, {12, 26}, {7, 26}, {10, 23},
    {8, 26}, {7, 27}, {1, 31}, {6, 26}, {6, 26}, {7, 26}, {21, 27}, {15, 17}, {5, 11}, {0, 0},
};
static_assert(std::size(kWideInk) == 127 - 33);
constexpr float kWideCell = 32, kWideGap = 4, kWideSpace = 12;
// Latin letters are drawn this much smaller than the full-width cell (the font's Latin is large,
// and boxes sized for Japanese overflow), centered on the line.
constexpr float kWideLatinScale = 0.8f;
thread_local float wide_left[256][256];
thread_local float wide_scale[256][256];
thread_local float wide_pen[256];
thread_local bool wide_active;
}  // namespace

REX_MIDASM_HOOK(WideTextBegin, ()) { wide_active = true; }
REX_MIDASM_AT(WideTextBegin, 0x82579E90, before);
REX_MIDASM_HOOK(WideTextEnd, ()) { wide_active = false; }
REX_MIDASM_AT(WideTextEnd, 0x8257A0D0, before);

// sub_82579E90, per character (at r29) after sub_82579AA0 typed it (r3: 1 newline, 2 Latin, 3 space
// or no glyph, 6 Shift-JIS, 7 full-width space); it becomes column r28 of row r27.
REX_MIDASM_HOOK(WideLayoutChar, (u32 type, u32 row, u32 col, u8* text)) {
  if (type == 1) return;
  row &= 0xff, col &= 0xff;
  if (col == 0) wide_pen[row] = 0;
  float left = 0, advance = kWideCell, scale = 1;
  if (type == 2 || type == 3) {
    const u32 ch = text[0];
    const Ink ink = ch > 32 && ch < 127 ? kWideInk[ch - 33] : Ink{0, 0};
    scale = kWideLatinScale;
    if (ink.right) left = ink.left, advance = ink.right - ink.left + kWideGap;
    else advance = kWideSpace;
  }
  wide_left[row][col] = wide_pen[row] - left * scale;  // where the scaled cell starts
  wide_scale[row][col] = scale;
  wide_pen[row] += advance * scale;
}
REX_MIDASM_AT(WideLayoutChar, 0x82579F44, before, r3, r27, r28, r29);

// sub_82578FA8, each quad corner: x (f0, a cell edge: column * 32 times scale f31) before it is
// stored, then y (f0, row * 32 times scale f30).
REX_MIDASM_HOOK(WideGlyphX, (PPCContext& c, u8* entry)) {
  if (!wide_active || !Proportional() || c.f31.f64 == 0) return;
  const u32 col = entry[0], row = entry[1];
  const double edge = c.f0.f64 / c.f31.f64 - col * kWideCell;  // 0 or 32
  c.f0.f64 = float((wide_left[row][col] + edge * wide_scale[row][col]) * c.f31.f64);
}
REX_MIDASM_AT(WideGlyphX, 0x825791C8, before, ctx, r30);
REX_MIDASM_HOOK(WideGlyphY, (PPCContext& c, u8* entry)) {
  if (!wide_active || !Proportional() || c.f30.f64 == 0) return;
  const u32 col = entry[0], row = entry[1];
  const double edge = c.f0.f64 / c.f30.f64 - row * kWideCell - kWideCell / 2;  // -16 or 16
  c.f0.f64 = float((row * kWideCell + kWideCell / 2 + edge * wide_scale[row][col]) * c.f30.f64);
}
REX_MIDASM_AT(WideGlyphY, 0x82579200, before, ctx, r30);

// sub_82579BE0 (via sub_8257A388), the twin of sub_82579E90 the in-game item menu draws with; its
// batches go through sub_82579320 to the same quad builder.
REX_MIDASM_HOOK(WideTextBegin2, ()) { wide_active = true; }
REX_MIDASM_AT(WideTextBegin2, 0x82579BE0, before);
REX_MIDASM_HOOK(WideTextEnd2, ()) { wide_active = false; }
REX_MIDASM_AT(WideTextEnd2, 0x82579DFC, before);
REX_MIDASM_AT(WideLayoutChar, 0x82579C88, before, r3, r27, r28, r29);


// Worker tasks (character physics, among others): the thread loop sub_8238A168 waits for the task's
// request event (task + 4), clears its done event (task + 12), works, then sets it again. The main
// thread signals a request and later waits for done, but done stays set from the previous request
// until the worker has woken up. The console's worker wakes at once on its own hardware thread; a
// host thread can take longer, and then the wait passes early and the game reads characters in the
// middle of their physics: the ground check lifts them 98 units for some 60 us, so they jump, land
// and stretch while standing still. Clear done before each request (r3: the request event).
REX_MIDASM_HOOK(TaskClearDone, (PPCContext& c, void* r3)) {
  PPCContext call = c;  // the request's own registers stay as they are
  call.r3.u64 = c.r3.u32 + 8;
  sub_825801A8(call, static_cast<u8*>(r3) - c.r3.u32);
}
REX_MIDASM_AT(TaskClearDone, 0x822F4100, before, ctx, r3);
REX_MIDASM_AT(TaskClearDone, 0x82337EBC, before, ctx, r3);
REX_MIDASM_AT(TaskClearDone, 0x8234FE44, before, ctx, r3);
REX_MIDASM_AT(TaskClearDone, 0x8234FE9C, before, ctx, r3);
REX_MIDASM_AT(TaskClearDone, 0x8234FF04, before, ctx, r3);

// Storage boxes. sub_82386FA8 moves the save screens (r9: 0 new game data, 1 boot load, 2 load) to
// state r3. Go from "No storage device selected ... Select a storage device?" straight to the state
// that opens the device selector, which has a single device on PC and answers without a screen. The
// boot also ends with "Loading complete" and an OK button: skip it once the "Loading" box, which the
// game closes first, is gone (the message box r31 is idle in status 0 or 8). Errors still show.
REX_MIDASM_HOOK(SkipStorageBoxes, (PPCRegister& r3, PPCRegister& r9, void* r31)) {
  if ((r9.u32 <= 1 && r3.u32 == 5) || (r9.u32 == 2 && r3.u32 == 1)) {
    ++r3.u64;
  } else if (r9.u32 == 1 && r3.u32 == 13) {
    const u8* status = static_cast<const u8*>(r31) + 5856;
    if (!status[0] && !status[1] && !status[2] && (status[3] == 0 || status[3] == 8)) r3.u64 = 14;
  }
}
REX_MIDASM_AT(SkipStorageBoxes, 0x82386FE0, before, r3, r9, r31);

// The message box r31 can't close until a timer runs out: sub_82386FA8 gives every box 180 frames,
// but the boot load takes half a second. Let its "Loading" box (save screen 1, kept at r31 + 6976)
// close when the load is done. Boxes with buttons ignore the timer; the other save screens keep it.
REX_MIDASM_HOOK(ShortBootLoadingBox, (PPCContext& c, void* r31)) {
  if (static_cast<const u8*>(r31)[6976 + 3] == 1) c.f0.f64 = 1.0;
}
REX_MIDASM_AT(ShortBootLoadingBox, 0x82387088, before, ctx, r31);
