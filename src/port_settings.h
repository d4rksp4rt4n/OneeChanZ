// onechanz - the port's own settings, [onechanz] in onechanz.toml.
#pragma once

#include <rex/setting.h>
#include <rex/settings_registry.h>

namespace onechanz {

class PortSettings final : public rex::SettingOwner {
 public:
  PortSettings() : SettingOwner("onechanz") {}

  REX_SETTING(bool, frame_pacing, true, "Keep the game's 60 Hz ticks on a fixed schedule (60 FPS instead of 57)",
              rex::kInitOnly);
  REX_SETTING(bool, show_launcher, true,
              "Open the launcher at startup; off starts the game directly (hold Shift or pass "
              "--launcher to see it again)");
};

PortSettings& Settings();

// Adds the port's settings to the registry (TitleApp::OnConfigure).
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry);

}  // namespace onechanz
