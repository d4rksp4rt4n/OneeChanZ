// onechanz - ReXGlue Recompiled Project

#include <array>
#include <utility>

#include <rex/app/title_app.h>
#include <rex/settings_registry.h>

#include "generated/default/onechanz_init.h"
#include "launcher.h"
#include "port_settings.h"

class OnechanZApp : public rex::app::TitleApp {
 public:
  OnechanZApp() : TitleApp("onechanz", kPPCImageConfig) {}

  bool skip_launcher = false;

 protected:
  // Defaults for a fresh folder with no config file; onechanz.toml overrides each one.
  rex::Result<void> OnConfigure(rex::SettingsRegistry& settings) override {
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
        // Textures with their own mips sample this many levels blurrier: the floor and fences
        // shimmered in the distance even at 3x. Mip-less UI art is left alone (SDK patch 0002).
        {"gpu.xenos.texture_lod_bias", "2.2"},
        {"hid.drivers", "xinput,sdl3"},                // XInput keeps the pad after alt-tab
        {"kernel.license_mask", "4294967295"},         // installed DLC counts as owned
    };
    if (auto r = onechanz::RegisterSettings(settings); !r) return r;
    for (const auto& [name, value] : kDefaults)
      if (auto r = settings.SetText(rex::SettingLayer::kTitle, name, value); !r) return r;
    return {};
  }

  std::span<const rex::CLIAction> GetActions() const override { return kActions; }

  rex::Result<void> OnAction(const rex::CLIActionHit& hit) override {
    if (hit.action.name == "play") skip_launcher = true;
    return {};
  }

 private:
  static constexpr std::array<rex::CLIAction, 1> kActions = {
      REX_CLI_ACTION(play, "Skips the launcher and starts the game.")};
};

int OnechanZMain(OnechanZApp& app, const rex::CLIArgList& args) {
  if (app.Init(args) && !rex::app::IsShutdownRequested()) {
    if (app.skip_launcher || onechanz::RunLauncher(app)) {
      if (app.LaunchTitle()) app.Run();
    } else if (!rex::app::IsShutdownRequested()) {
      rex::app::RequestShutdown(0);
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(OnechanZApp, OnechanZMain)
