// onechanz - ReXGlue Recompiled Project

#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <rex/app/title_app.h>
#include <rex/filesystem/file_system.h>
#include <rex/kernel/title_paths.h>
#include <rex/kernel/title_runtime.h>
#include <rex/path_settings.h>
#include <rex/platform.h>
#include <rex/settings_registry.h>
#if REX_PLATFORM_WIN32
#include <windows.h>  // GetAsyncKeyState
#endif

#include "generated/default/onechanz_init.h"
#include "launcher.h"
#include "port_settings.h"

namespace fs = std::filesystem;

std::vector<char> ReadAll(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// The translation lives in <game_root>\English, laid out like the game folder; the game's own files
// stay as they are. Each file there is linked over the original of the same path.
rex::Result<void> LinkEnglishFiles(rex::filesystem::IFileSystem& files, const fs::path& english) {
  constexpr const char* kGame = "\\Device\\Harddisk0\\Partition1\\";  // what game: and d: point to
  constexpr const char* kEnglish = "\\Device\\English";
  if (auto r = files.Mount({kEnglish, rex::filesystem::ProviderType::kHostDirectory, english, {}, {}}); !r)
    return r;
  std::error_code ec;
  for (const auto& e : fs::recursive_directory_iterator(english, ec)) {
    const fs::path rel = e.path().lexically_relative(english);
    if (!e.is_regular_file() || *rel.begin() == "DLC") continue;
    std::string guest = rel.string();
    if (auto r = files.Link(kGame + guest, std::string(kEnglish) + "\\" + guest); !r) return r;
  }
  return {};
}

// DLC names come from info*.txt in each installed package. English\DLC\<package>\ holds the English
// ones; the original is kept next to the installed file as .jp and put back for Japanese.
void SelectDlcNames(const fs::path& english, const fs::path& content, bool use_english) {
  std::error_code ec;
  for (const auto& e : fs::recursive_directory_iterator(english / "DLC", ec)) {
    if (!e.is_regular_file()) continue;
    const fs::path installed = content / e.path().lexically_relative(english / "DLC");
    fs::path original = installed;
    original += ".jp";
    if (!fs::exists(installed, ec)) continue;
    if (!fs::exists(original, ec) && !fs::copy_file(installed, original, ec)) continue;
    const fs::path& wanted = use_english ? e.path() : original;
    if (ReadAll(wanted) != ReadAll(installed))
      fs::copy_file(wanted, installed, fs::copy_options::overwrite_existing, ec);
  }
}

class OnechanZApp : public rex::app::TitleApp {
 public:
  OnechanZApp() : TitleApp("onechanz", kPPCImageConfig) {}

  bool skip_launcher = false, force_launcher = false;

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

  // The language, then the text patch for strings baked into the executable: English\Sys\exe_text.bin, records of
  // [u32 BE guest address][u32 BE length][original bytes][new bytes]. A record whose original bytes
  // don't match (other game version) is skipped. No file, no change.
  rex::Result<void> OnTitleLaunch(rex::kernel::TitleRuntime& title) override {
    const fs::path english = title.GetTitlePaths().game_root.Get() / "English";
    std::error_code ec;
    if (!fs::is_directory(english, ec)) return {};
    const bool use_english = onechanz::Settings().english.Get();
    SelectDlcNames(english, REX_PATHS().user_root.Get() / "0000000000000000" / "445007F4" / "00000002",
                   use_english);
    if (!use_english) return {};
    if (auto r = LinkEnglishFiles(title.GetFileSystem(), english); !r) return r;
    const std::vector<char> text = ReadAll(english / "Sys" / "exe_text.bin");
    const std::vector<uint8_t> d(text.begin(), text.end());
    auto be = [&](size_t p) { return uint32_t(d[p]) << 24 | d[p + 1] << 16 | d[p + 2] << 8 | d[p + 3]; };
    for (size_t p = 0; p + 8 <= d.size();) {
      uint32_t addr = be(p), len = be(p + 4);
      if (len > 0x10000 || p + 8 + 2 * size_t(len) > d.size() || addr < 0x82000000u) break;
      uint8_t* host = title.GetMembase().TranslateVirtual(addr);
      if (std::memcmp(host, &d[p + 8], len) == 0) {
#if REX_PLATFORM_WIN32
        DWORD old;
        VirtualProtect(host, len, PAGE_READWRITE, &old);
        std::memcpy(host, &d[p + 8 + len], len);
        VirtualProtect(host, len, old, &old);
#endif
      }
      p += 8 + 2 * size_t(len);
    }
    return {};
  }

  std::span<const rex::CLIAction> GetActions() const override { return kActions; }

  rex::Result<void> OnAction(const rex::CLIActionHit& hit) override {
    if (hit.action.name == "play") skip_launcher = true;
    if (hit.action.name == "launcher") force_launcher = true;
    return {};
  }

 private:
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
      if (app.LaunchTitle()) app.Run();
    } else if (!rex::app::IsShutdownRequested()) {
      rex::app::RequestShutdown(0);
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(OnechanZApp, OnechanZMain)
