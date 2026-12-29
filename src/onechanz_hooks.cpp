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
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <utility>
#include <rex/app/app.h>
#include <rex/hid/input_system.h>
#include <rex/kernel/heap.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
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

// onechanz.mouse_camera: the mouse's motion goes on top of the right stick's value, after the game
// has read a controller, taken off its dead zone and scaled the rest to 1. The camera turns in
// proportion to it, about 3 degrees a tick at 1, and takes more than 1 from the mouse.
// Only for the first controller, which is always the keyboard's.
REX_MIDASM_HOOK(MouseCamera, (void* r31)) {
  struct Pad {  // big-endian, as the game's
    u8 a[48];
    u32 right_x, right_y;
    u8 b[180 - 56];
    u32 user;
  };
  constexpr float kStickPerCount = 0.028f;  // 0.085 degrees
  constexpr float kLeast = 0.102f;  // the camera ignores 0.1 and less: slow motion adds up first
  auto* pad = static_cast<Pad*>(r31);
  if (pad->user != 0 || !onechanz::Settings().mouse_camera.Get()) return;
  auto* input = REX_INTERFACE(rex::hid::IInputSystem);
  if (!input || input->GetPointerModeToApply() != rex::PointerMode::kLocked) return;
  const rex::PointerDelta moved = input->TakeMotion();
  const float turn = kStickPerCount * onechanz::Settings().mouse_sensitivity.Get() / 100;
  static float held[2];
  auto add = [](u32& stick, float& waiting, float by) {
    waiting += by;
    if (std::abs(waiting) < kLeast) return;
    stick = std::byteswap(std::bit_cast<u32>(std::bit_cast<float>(std::byteswap(stick)) + waiting));
    waiting = 0;
  };
  add(pad->right_x, held[0], moved.dx * turn);
  add(pad->right_y, held[1], -moved.dy * turn);
}
REX_MIDASM_AT(MouseCamera, 0x82577D28, before, r31);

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

// QUIT in the main menu. The menu (guest object M) has six entries of 2080 bytes at M + 64, the cursor at
// M + 19520, its state at M + 48 (5: choosing, 7: message box open) and a message box at M + 12544, right
// behind the entries. QUIT is a seventh entry in memory of its own, a copy of OPTION updated and drawn
// after the others; while it is selected the game's cursor stays on the entry it came from.
namespace quit_menu {
constexpr u32 kItems = 64, kItemSize = 2080, kState = 48, kBox = 12544, kAskAnswer = 18416, kAnswer = 18420, kCursor = 19520;
constexpr u32 kSprites = 0x82CA1E00, kSpriteSize = 148;  // Menu\mainmenu.cat's sprites: 4 vertices of 9 floats, texture
constexpr u32 kFirst = 34, kLast = 39, kSpare = 53;      // STORY to OPTION; one the game leaves blank
constexpr u32 kHelpShown = 0x82C9D1FC, kHelpNext = 0x82C9D200, kHelpState = 0x82C9D210;
constexpr float kTop = 57, kStep = 56;                   // rows are 67 apart; closer, seven fit in the same space

bool ready;       // the QUIT letters are in the menu's textures
bool selected;    // the cursor is on QUIT
bool pending;     // its question is open
u32 item;         // guest address of QUIT's entry, then its texts
u32 help_text, question_text;

u32 Load(const u8* base, u32 a) { return u32(base[a]) << 24 | base[a + 1] << 16 | base[a + 2] << 8 | base[a + 3]; }
void Store(u8* base, u32 a, u32 v) { base[a] = u8(v >> 24), base[a + 1] = u8(v >> 16), base[a + 2] = u8(v >> 8), base[a + 3] = u8(v); }
float LoadF(const u8* base, u32 a) { return std::bit_cast<float>(Load(base, a)); }
void StoreF(u8* base, u32 a, float v) { Store(base, a, std::bit_cast<u32>(v)); }

void Call(const PPCContext& c, u8* base, void (*fn)(PPCContext&, u8*), u32 r3, u32 r4 = 0, u32 r5 = 0, u32 r6 = 0) {
  PPCContext call = c;
  call.r3.u64 = r3, call.r4.u64 = r4, call.r5.u64 = r5, call.r6.u64 = r6;
  fn(call, base);
}
void Sound(const PPCContext& c, u8* base, u32 id) { Call(c, base, sub_822F1560, 0x10000 | id); }

// As the game does when the cursor moves.
void Mark(u8* base, u32 entry, bool on) {
  StoreF(base, entry + 2008, 0);
  base[entry + 2069] = on;
}

// Moves a sprite to `top`.
void Place(u8* base, u32 sprite, float top) {
  const u32 at = kSprites + sprite * kSpriteSize;
  float old = LoadF(base, at + 4);
  for (u32 v = 1; v < 4; ++v) old = std::min(old, LoadF(base, at + 36 * v + 4));
  for (u32 v = 0; v < 4; ++v) StoreF(base, at + 36 * v + 4, LoadF(base, at + 36 * v + 4) - old + top);
}

// Offset of a 4x4 block in a tiled 512x512 DXT5 texture.
u32 Tiled(u32 x, u32 y) {
  const u32 macro = ((x >> 5) + (y >> 5) * 4) << 11, micro = ((x & 7) + ((y & 6) << 2)) << 4;
  const u32 o = macro + ((micro & ~15u) << 1) + (micro & 15) + ((y & 8) << (3 + 4)) + ((y & 1) << 4);
  return ((o & ~511u) << 3) + ((o & 448) << 2) + (o & 63) + ((y & 16) << 7) + ((((y & 8) >> 2) + (x >> 3) & 3) << 6);
}

// Puts QUIT together in the empty 15th row of a word texture: Q and U of QUEST, I of MISSION, T of QUEST.
// Whole blocks are copied, so nothing is compressed again.
bool PaintWord(u8* tex) {
  struct Part { u32 row, from, to; };
  constexpr Part kParts[] = {{3, 144, 232}, {1, 276, 304}, {3, 316, 364}};
  const u8* empty = tex + Tiled(0, 14 * 8);
  for (u32 y = 0; y < 8; ++y)
    for (u32 x = 0; x < 128; ++x)
      if (std::memcmp(tex + Tiled(x, 14 * 8 + y), empty, 16)) return false;  // not an empty row: other art
  u32 out = 174 / 4;
  for (const Part& p : kParts)
    for (u32 x = p.from / 4; x < p.to / 4; ++x, ++out)
      for (u32 y = 0; y < 8; ++y)
        if (x != 316 / 4 || y < 3)  // below T's bar there is a bit of the S
          std::memcpy(tex + Tiled(out, 14 * 8 + y), tex + Tiled(x, p.row * 8 + y), 16);
  return true;
}
}  // namespace quit_menu

// Menu\mainmenu.cat is in memory (r11 + 28: the file, + 20: its texture data), not drawn yet.
REX_MIDASM_HOOK(QuitArt, (PPCContext& c, void* r13)) {
  using namespace quit_menu;
  ready = false;
  if (!(c.r3.u32 & 0xFF)) return;
  u8* base = static_cast<u8*>(r13) - c.r13.u32;
  u8* data = base + Load(base, 0x82CB280C + 20);
  ready = PaintWord(data + 0x4C0000) && PaintWord(data + 0x500000);  // menutitle05a (silver), 05b (selected)
  if (!ready) REXLOG_WARN("Main menu: QUIT left out, the menu's pictures are not as expected");
}
REX_MIDASM_AT(QuitArt, 0x823118F4, before, ctx, r13);

// The menu is about to create its entries.
REX_MIDASM_HOOK(QuitPlaceRows, (PPCContext& c, void* r31)) {
  using namespace quit_menu;
  selected = pending = false;
  if (!ready) return;
  u8* base = static_cast<u8*>(r31) - c.r31.u32;
  for (u32 i = kFirst; i <= kLast; ++i) Place(base, i, kTop + kStep * (i - kFirst));
}
REX_MIDASM_AT(QuitPlaceRows, 0x8231972C, before, ctx, r31);

// The entries exist (r31: 2080 bytes before the first).
REX_MIDASM_HOOK(QuitCreate, (PPCContext& c, void* r31)) {
  using namespace quit_menu;
  if (!ready) return;
  u8* base = static_cast<u8*>(r31) - c.r31.u32;
  if (!item) {
    constexpr char kHelp[] = "Quit the game and return to Windows.", kQuestion[] = "Quit the game?";
    constexpr char kHelpJp[] = "\x83\x51\x81\x5b\x83\x80\x82\xf0\x8f\x49\x97\xb9\x82\xb5\x82\xdc\x82\xb7\x81\x42";
    constexpr char kQuestionJp[] = "\x83\x51\x81\x5b\x83\x80\x82\xf0\x8f\x49\x97\xb9\x82\xb5\x82\xdc\x82\xb7\x82\xa9\x81\x48";
    const u32 memory = REX_RUNTIME()->GetGuestHeap().SystemHeapAlloc(kItemSize + 256, 16);
    if (!memory) {
      ready = false;
      return;
    }
    const bool english = onechanz::Settings().english.Get();
    help_text = memory + kItemSize, question_text = help_text + 128;
    std::snprintf(reinterpret_cast<char*>(base + help_text), 128, "%s", english ? kHelp : kHelpJp);
    std::snprintf(reinterpret_cast<char*>(base + question_text), 128, "%s", english ? kQuestion : kQuestionJp);
    item = memory;
  }
  std::memcpy(base + item, base + c.r31.u32 + 6 * kItemSize, kItemSize);
  const u32 from = kSprites + kLast * kSpriteSize, to = kSprites + kSpare * kSpriteSize;
  std::memcpy(base + to, base + from, kSpriteSize);
  Place(base, kSpare, kTop + kStep * 6);
  for (u32 v = 0; v < 4; ++v) StoreF(base, to + 36 * v + 16, LoadF(base, to + 36 * v + 16) + 9 * 32 / 512.f);  // row 5 -> 14
  Call(c, base, sub_82308F70, item, kSpare);
}
REX_MIDASM_AT(QuitCreate, 0x82319754, before, ctx, r31);

// The menu opens, on one of the game's entries.
REX_MIDASM_HOOK(QuitOpen, (PPCContext& c, void* r30)) {
  using namespace quit_menu;
  selected = pending = false;
  if (!ready || !item) return;
  u8* base = static_cast<u8*>(r30) - c.r30.u32;
  Mark(base, item, false);
  StoreF(base, item + 2024, 0);
}
REX_MIDASM_AT(QuitOpen, 0x8231997C, before, ctx, r30);

// Each frame after the game's own entries: update, copy for drawing, draw.
REX_MIDASM_HOOK(QuitUpdate, (PPCContext& c, void* r30)) {
  using namespace quit_menu;
  if (!ready || !item) return;
  u8* base = static_cast<u8*>(r30) - c.r30.u32;
  Call(c, base, sub_823066C8, item, Load(base, 0x82C8893C));
}
REX_MIDASM_AT(QuitUpdate, 0x82319A1C, before, ctx, r30);
REX_MIDASM_HOOK(QuitCopy, (PPCContext& c, void* r29)) {
  using namespace quit_menu;
  if (ready && item) Call(c, static_cast<u8*>(r29) - c.r29.u32, sub_82309750, item);
}
REX_MIDASM_AT(QuitCopy, 0x8231A28C, before, ctx, r29);
REX_MIDASM_HOOK(QuitDraw, (PPCContext& c, void* r29)) {
  using namespace quit_menu;
  if (ready && item) Call(c, static_cast<u8*>(r29) - c.r29.u32, sub_82309810, item);
}
REX_MIDASM_AT(QuitDraw, 0x8231A2E0, before, ctx, r29);

// Choosing (r26 pressed buttons, r25 repeating up 1 / down 2). QUIT follows OPTION and wraps to STORY.
REX_MIDASM_BRANCH(QuitChoose, (PPCContext& c, void* r30)) {
  using namespace quit_menu;
  if (!ready || !item) return false;
  const u32 menu = c.r30.u32, cursor = menu + kCursor;
  u8* base = static_cast<u8*>(r30) - menu;
  const bool ok = c.r26.u32 & 0x1010, back = c.r26.u32 & 0x2000, up = c.r25.u32 & 1, down = c.r25.u32 & 2;
  if (!selected) {
    if (ok || back || !(up ? Load(base, cursor) == 0 : down && Load(base, cursor) == 5)) return false;
    Sound(c, base, 1);
    Mark(base, menu + kItems + kItemSize * Load(base, cursor), false);
    Mark(base, item, true);
    selected = true;
    return true;
  }
  // The help line, changed as sub_8230F5A0 does it: hidden (0) at once, else queued behind the old one's
  // fade (5). Text 0 stands for QUIT's; QuitHelp puts it in.
  const u32 shown = Load(base, kHelpState);
  if (!shown && Load(base, kHelpShown)) {
    Store(base, kHelpShown, 0);
    Call(c, base, sub_8230F4D0, help_text);
  } else if (shown && Load(base, kHelpShown) && !(shown == 5 && !Load(base, kHelpNext))) {
    Store(base, kHelpNext, 0);
    Store(base, kHelpState, 5);
  }
  if (ok) {
    Store(base, menu + kState, 7);
    Call(c, base, sub_822F26B8, menu + kBox, question_text, 3, 0);
    Store(base, menu + kAskAnswer, 1);
    Sound(c, base, 6);
    pending = true;
  } else if (back) {
    return false;  // the game's "Return to the title screen?"
  } else if (up || down) {
    Sound(c, base, 1);
    Mark(base, item, false);
    Store(base, cursor, up ? 5 : 0);
    Mark(base, menu + kItems + kItemSize * Load(base, cursor), true);
    selected = false;
  }
  return true;
}
REX_MIDASM_AT(QuitChoose, 0x82319DEC, before, 0x8231A22C, ctx, r30);

// The queued help text comes up.
REX_MIDASM_HOOK(QuitHelp, (PPCContext& c, void* r31)) {
  using namespace quit_menu;
  u8* base = static_cast<u8*>(r31) - c.r31.u32;
  if (selected && !Load(base, kHelpShown)) c.r3.u64 = help_text;
}
REX_MIDASM_AT(QuitHelp, 0x8230EFC8, before, ctx, r31);

// The question is answered (1: yes). Either way close the box as for a "no" to the title screen.
REX_MIDASM_BRANCH(QuitAnswer, (PPCContext& c, void* r30)) {
  using namespace quit_menu;
  if (!pending) return false;
  pending = false;
  if (Load(static_cast<u8*>(r30) - c.r30.u32, c.r30.u32 + kAnswer) == 1) rex::app::RequestShutdown(0);
  return true;
}
REX_MIDASM_AT(QuitAnswer, 0x8231A16C, before, 0x8231A1C4, ctx, r30);

// The sparks on the selected entry.
REX_MIDASM_BRANCH(QuitSparks, (PPCContext& c, void* r30)) {
  using namespace quit_menu;
  if (!selected) return false;
  Call(c, static_cast<u8*>(r30) - c.r30.u32, sub_823095F0, item);
  return true;
}
REX_MIDASM_AT(QuitSparks, 0x8231A22C, before, 0x8231A240, ctx, r30);

// Vlad's head and body models both hold his cap: the same two parts (906 indices of trim, 1452 of cap and
// star), with the head's drawn first. The game places the two models with different matrix math, so the
// depths differ by rounding and the copies flicker through each other. Draw only the body's, and the
// head's when the body's has not been drawn since the last time.
// sub_8251F6B8 draws a part from first index r6 with r7 indices.
REX_MIDASM_BRANCH(SkipSecondCap, (PPCRegister& r6, PPCRegister& r7)) {
  static bool body_drawn[2];
  const int part = r7.u32 == 906 ? 0 : r7.u32 == 1452 ? 1 : -1;
  if (part < 0) return false;
  if (r6.u32 == (part ? 9534u : 8628u)) body_drawn[part] = true;
  if (r6.u32 != (part ? 31272u : 30366u)) return false;
  return std::exchange(body_drawn[part], false);
}
REX_MIDASM_AT(SkipSecondCap, 0x8251F734, before, 0x8251F738, r6, r7);

// Field of view: sub_825806F0 builds every camera's projection matrix (vertical FOV f1, aspect f2, near f3,
// far f4). Scale the angle's tangent, so the game's own zooms keep their proportions.
REX_MIDASM_HOOK(FovScale, (PPCRegister& f1)) {
  const int percent = std::clamp(onechanz::Settings().fov_scale.Get(), 50, 150);
  if (percent != 100) f1.f64 = float(2 * std::atan(std::tan(f1.f64 / 2) * percent / 100));
}
REX_MIDASM_AT(FovScale, 0x8258074C, before, f1);

// onechanz.skip_intro: the menus' screens (sub_8230E008) go 1 D3 logo, 2 Tamsoft logo, 3 and 4 notices, 5 title.
// At startup, go to the title the way the game does after a mission.
REX_MIDASM_BRANCH(SkipIntro, ()) { return onechanz::Settings().skip_intro.Get(); }
REX_MIDASM_AT(SkipIntro, 0x8230E308, before, 0x8230E2CC);
