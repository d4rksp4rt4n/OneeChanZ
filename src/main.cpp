// onechanz - ReXGlue Recompiled Project

#include <array>
#include <chrono>
#include <thread>
#include <utility>
#include <vector>

#include <rex/app/title_app.h>
#include <rex/kernel/title_runtime.h>
#include <rex/hid/input_system.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>
#include <rex/platform.h>
#include <rex/settings_registry.h>
#include <rex/xam/achievement_manager.h>
#include <rl_achievements.h>
#if REX_PLATFORM_WIN32
#include <windows.h>  // GetAsyncKeyState
#endif

#include "generated/default/onechanz_init.h"
#include "english.h"
#include "launcher.h"
#include "port_settings.h"
#include "save_backup.h"
#include "shader_list.h"

class OnechanZApp : public rex::app::TitleApp {
 public:
  OnechanZApp() : TitleApp("onechanz", kPPCImageConfig) {}

  bool skip_launcher = false, force_launcher = false;

 protected:
  // Defaults for a fresh folder with no config file; onechanz.toml overrides each one.
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
    settings_ = &settings;
    static constexpr std::pair<const char*, const char*> kDefaults[] = {
        {"gpu.resolution_scale_x", "2"},
        {"gpu.resolution_scale_y", "2"},
        {"gpu.anisotropic_override", "5"},             // 16x
        {"gpu.xenos.generate_missing_mips", "true"},   // the game ships textures without mips
        // Draws whose pipeline is still compiling are skipped; with an empty shader cache that
        // left geometry missing for the rest of a mission. Compile in place instead.
        {"gpu.xenos.async_shader_compilation", "false"},
        // The game reads GPU-written data on the CPU (HDR exposure): without it the 3D is near black.
        // Xenia compat issue 984. "full" and "fast" light the scene; "some" does not. "fast" is quicker.
        {"gpu.xenos.readback_resolve", "fast"},
        // It reads only a 32x32 picture for that, 4 KB, so skip the other 40-80 MB a frame (SDK patch 0011).
        {"gpu.xenos.readback_resolve_max_length", "4096"},
        // Textures with their own mips sample this many levels blurrier: the floor and fences
        // shimmered in the distance even at 3x. Mip-less UI art is left alone (SDK patch 0002).
        {"gpu.xenos.texture_lod_bias", "2.2"},
        // The shadow filter shrinks with the internal resolution, which leaves hard edges. Keep the
        // console's width, smoothed (SDK patch 0009).
        {"gpu.xenos.shadow_softness", "1"},
        {"hid.drivers", "xinput,sdl3"},                // XInput keeps the pad after alt-tab
        {"kernel.license_mask", "4294967295"},         // installed DLC counts as owned
    };
    if (auto r = onechanz::RegisterSettings(settings); !r) return r;
    for (const auto& [name, value] : kDefaults)
      if (auto r = settings.SetText(rex::SettingLayer::kTitle, name, value); !r) return r;
    return {};
  }

  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    if (auto r = onechanz::ApplyLanguage(title); !r) return r;
    if (auto done = onechanz::AddKnownShaders(title.GetGuestMemory(), REX_PATHS().cache_root.Get()); !done.empty())
      REXLOG_INFO("{}", done);
    // After the language: the launcher gets the achievements' texts as the game shows them.
    StartAchievements(title.GetAchievementManager());
    // The mouse camera reads the mouse's motion, which needs the pointer held in the window. From here
    // on, so that the launcher keeps its pointer.
    if (GetInput().GetSettings().mnk_mode.Get() && onechanz::Settings().mouse_camera.Get())
      GetInput().SetPointerMode(rex::PointerMode::kLocked);
    return {};
  }

  std::span<const rex::CLIAction> GetActions() const override { return kActions; }

  rex::Result<void> OnAction(const rex::CLIActionHit& hit) override {
    if (hit.action.name == "play") skip_launcher = true;
    if (hit.action.name == "launcher") force_launcher = true;
    return {};
  }

 private:
  // Recomp Achievements: started by RecompLauncher, hands it the game's achievements and each
  // unlock as it happens. Outside the launcher rl_ach_init returns 0 and nothing else runs.
  void StartAchievements(rex::xam::IAchievementManager& manager) {
    const auto list = manager.ListAchievements();
    for (const auto& a : list)
      rl_ach_native_define(a.id, a.label.c_str(), a.description.c_str(), a.gamerscore);
    if (!rl_ach_init("x360", nullptr, nullptr)) return;
    REXLOG_INFO("Recomp Achievements: connected, {} achievements", list.size());
    for (const auto& a : list)  // saved before this session: kept as earlier, not Ranked
      if (manager.IsUnlocked(a.id)) rl_ach_native_earlier(a.id);
    achievement_listener_ = manager.RegisterNotificationCallback(
        [](const rex::xam::AchievementEvent& e) { rl_ach_native(e.achievement.id); });
    // Launcher messages, such as asking to hide ReXGlue's toast while it shows its own.
    std::thread([settings = settings_] {
      int quiet = -1;
      while (!rex::app::IsShutdownRequested()) {
        rl_ach_frame();
        if (int q = rl_ach_quiet_toasts(); q != quiet) {
          quiet = q;
          (void)settings->SetText(rex::SettingLayer::kRuntime, "ui.achievement_toasts",
                                  q ? "false" : "true");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
      }
    }).detach();
  }

  rex::ScopeGuard achievement_listener_;
  rex::SettingsRegistry* settings_ = nullptr;
  static constexpr std::array<rex::CLIAction, 2> kActions = {
      REX_CLI_ACTION(play, "Skips the launcher and starts the game."),
      REX_CLI_ACTION(launcher, "Opens the launcher even when it is turned off.")};
};

int OnechanZMain(OnechanZApp& app, const rex::CLIArgList& args) {
  if (app.Init(args) && !rex::app::IsShutdownRequested()) {
    // onechanz.show_launcher off skips it too, unless --launcher or Shift held at startup.
    bool show = !app.skip_launcher && onechanz::Settings().show_launcher.Get();
#if REX_PLATFORM_WIN32
    show |= (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
#endif
    show |= app.force_launcher;
    if (!show || onechanz::RunLauncher(app)) {
      if (auto done = onechanz::BackUpSaves(REX_PATHS().user_root.Get()); !done.empty())
        REXLOG_INFO("{}", done);
      if (app.LaunchTitle()) app.Run();
    } else if (!rex::app::IsShutdownRequested()) {
      rex::app::RequestShutdown(0);
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(OnechanZApp, OnechanZMain)
