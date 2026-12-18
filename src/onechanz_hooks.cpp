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
