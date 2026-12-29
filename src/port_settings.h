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
  REX_SETTING(bool, english, true,
              "Use the English files in <game_root>\\English, if any; off plays the original Japanese");
  REX_SETTING(bool, proportional_text, true,
              "Space Latin letters by their width (the console gives every letter the same cell)");
  REX_SETTING(bool, mouse_camera, false,
              "The mouse turns the camera, when keyboard and mouse are on (hid.mnk_mode); restart to apply");
  REX_SETTING(i32, mouse_sensitivity, 100, "How far the mouse turns the camera, in percent",
              rex::Range{10, 400});
  REX_SETTING(i32, fov_scale, 100, "Field of view, in percent of the game's own", rex::Range{50, 150});
  REX_SETTING(bool, skip_intro, false, "Start at the title screen, without the logos and notices before it");
  REX_SETTING(bool, show_launcher, true,
              "Open the launcher at startup; off starts the game directly (hold Shift or pass "
              "--launcher to see it again)");
};

PortSettings& Settings();

// Adds the port's settings to the registry (TitleApp::OnConfigure).
rex::Result<void> RegisterSettings(rex::SettingsRegistry& registry);

}  // namespace onechanz
