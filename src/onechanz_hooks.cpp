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
// game moves the pen 16 per byte next; make the sum the run's proportional width.
REX_MIDASM_HOOK(TextRunAdvance, (PPCContext& c, u32 bytes)) {
  if (Proportional()) c.f31.f64 = float(c.f31.f64 + run_width - bytes * kCell);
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
