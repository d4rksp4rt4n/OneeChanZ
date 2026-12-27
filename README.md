# OneeChanZ
<img width="1920" height="620" alt="oneechanz-header" src="https://github.com/user-attachments/assets/88d9a934-e06e-428c-add2-d2b52654d50d" />
<a href="https://recomplauncher.com/game/oneechanz"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A native PC port of the Xbox 360 game *Onechanbara Z Kagura* (title ID `445007F4`), built by statically
recompiling the game's executable with the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk), and
playable in English.

This repository holds only the port's own code and the translation. It contains no game code: you need your
own copy of the game. The C++ that ReXGlue generates from `default.xex` is a translation of the game
and is git-ignored (`generated/`); never commit or share it, or anything from the disc or the DLC.

> **This is the Xbox 360 version.** The extras from the PS3 release, *Onechanbara Z Kagura with NoNoNo!* (NoNoNo as a
> playable character and her outfits), are not included and not planned: that version uses a different engine and file formats.

## Features & Improvements

OneeChanZ improves the original Xbox 360 release with an English translation, better graphics, a steady
frame rate, fixes for glitches, and options that make sense on a PC.

### English Translation
- **Text:** Menus, items, costumes, skills, DLC names, system messages and the subtitles of the cutscenes
  are in English. The voices stay Japanese.
- **Pictures:** Text drawn into pictures is redrawn in English too: chapter titles, quest and skill names,
  weapon and ring names, the status screen and the catalog.
- **Proportional text spacing:** Spaces Latin letters by their real widths. The game gives every letter the same
  width, which makes English hard to read.
- **Achievements:** All 60 names and descriptions, in the achievement list (F7) and the unlock message. Text drawn in
  their icons stays Japanese.
- **Switch at any time:** Choose English or the original Japanese in the setup or the launcher. The game's own
  files are never changed.

### Visual Improvements
- **Higher rendering resolutions:** 1440p and 2160p internal resolutions, beyond the original 720p.
- **AMD FSR 1 and CAS upscaling:** Scales the picture to your screen with sharp edges and adjustable
  sharpness, so the lighter 720p mode looks better on a larger screen.
- **Missing mipmap generation:** Creates the smaller versions of textures that the game ships without, so
  distant surfaces shimmer less.
- **Distance blur control:** Softens distant floors and fences that would still shimmer, by an amount you choose.
- **Anisotropic filtering:** Up to 16x, for clear textures at steep viewing angles.
- **Anti-aliasing:** Optional FXAA or FXAA extreme.

### Performance Improvements
- **Consistent 60 FPS:** Better frame pacing removes the small timer delays that added up and held the game at about 57 FPS,
  below its intended 60.
- **Less GPU work:** The SDK no longer copies parts of the frame that the game is about to overwrite.

### Glitch Fixes
- **No twitching characters:** Characters no longer jump, land or stretch while standing still, a timing glitch
  that also shows in Xenia Canary.
- **Correct character textures:** Saaya as player 1 is no longer drawn with parts of Kagura's hair and face.
- **Correct lighting:** The 3D is fully lit, instead of nearly black with red outlines.

### Quality of Life
- **Faster start:** Skips the storage device question and the "Loading complete" box, and closes the "Loading"
  box as soon as the save is loaded instead of after at least 3 seconds.
- **Quit from the main menu:** A new QUIT option below OPTION closes the game, after asking first.
- **Launcher:** Installs the game files and DLC and changes every option before the game starts. It can be turned off
  to start the game directly.
- **DLC support:** Aya & Saki, costumes and accessories work, installed from your own packages.
- **Controller or keyboard:** Xbox controllers work as they are, and the keyboard can act as a controller, with
  keys you can change.
- **PC wording:** In English, messages say "this PC" instead of "the Xbox 360 console".
- **Recomp Achievements:** Started from RecompLauncher, the game hands it its achievements and each unlock as it
  happens, through the [Recomp Achievements](https://github.com/elripalda/RecompAchievements) library. Outside the
  launcher it does nothing.

## What you need
- Windows 10/11 x64 with about 22 GB free, and a GPU with Direct3D 12.
- The build tools. The setup downloads a portable set for you: no Visual Studio is needed.
- Your own copy of the game: the disc image (`.iso`), or its files already extracted (`default.xex`, `Sys\`, `Menu\`, ...; `$SystemUpdate` is not needed).
- Optional: your DLC packages in a folder named `445007F4` or containing `dlc`.
- The game's title update, version 0.0.2.3 (a file named `TU_...`). The port is built for it and doesn't work without it.

The setup installs both. For a manual build, extract `default.xexp` from the title update with
`rexglue vfs dump <TU file> <folder>` and put it next to `default.xex` in `..\Game\GAME` *before* running `build.ps1`:
ReXGlue applies it both when recompiling and at runtime.

## Setup
Build `setup\OneeChanZSetup.exe` with `setup\build.bat` (or take it from Releases), put it in an empty folder and run it.
It fetches the source and the patched SDK (`build-sdk.ps1`), extracts the game, recompiles and builds it.

On the *Setup* page, if *Build tools* doesn't show a green check, press **Install tools**. It downloads a portable toolchain
(about 1.6 GB, 1.4 GB on disk) into `tools\toolchain`, without administrator rights and without
touching the rest of your system:

- LLVM 22 (Clang and lld), CMake, Ninja, Python and MinGit;
- the MSVC C++ runtime libraries and Windows SDK, fetched from Microsoft with
  [xwin](https://github.com/Jake-Shadle/xwin). They come under
  [Microsoft's license](https://go.microsoft.com/fwlink/?LinkId=2086102), which the setup asks you to accept first.

If your PC lacks a recent Visual C++ runtime, which the game needs, it installs that too, and Windows
asks you to allow it.

On the *Play* page, **Open the game launcher** opens the game's own launcher with the same options. **Desktop shortcut** puts an
OneeChanZ icon on your desktop that starts the game.

### With RecompLauncher

[RecompLauncher](https://recomplauncher.com) runs the same setup without its window (`OneeChanZSetup.exe --prepare`):
pick your disc image or extracted folder, the title update, and one DLC package if you have any (the others in
its folder are added too), tick Microsoft's
license for the build tools, and it builds the source of that release (its `setup-v` tag). It needs the
[Visual C++ runtime](https://aka.ms/vc14/vc_redist.x64.exe) installed first, since its installer asks for administrator
rights. Play starts the game through `OneeChanZSetup.exe --play`, and the options below are on the launcher's page for
the game. Windows only: the build uses PowerShell and Windows tools.

`setup\package.ps1` builds the setup and packs the release zip with `recomplauncher.json` in it.

### Manual build


```powershell
.\get-toolchain.ps1 -AcceptMicrosoftLicense   # first time: the portable toolchain into ..\tools\toolchain
.\build-sdk.ps1                               # first time: the patched SDK into ..\tools\rexglue-src
.\build.ps1                                   # generates the C++ and builds out\build\win-amd64\RelWithDebInfo
```

Without `..\tools\toolchain`, the scripts use Visual Studio 2026 with the C++ tools and Clang instead
(found with vswhere). Copy `config\onechanz.toml` next to `onechanz.exe` and set `game_root` to the game
folder. Run `onechanz.exe`; `--play` skips the launcher.

## Options

| Option | |
|---|---|
| Language | English or the original Japanese. |
| Resolution | Internal resolution: 720p (original), 1440p or 2160p. With fullscreen the picture is scaled to your screen, so 1440p also looks sharper on a 1080p monitor. |
| Texture filtering | Anisotropic filtering, or the game's own. |
| Upscaling | How the picture is scaled to your screen: Bilinear, AMD FSR 1 or AMD CAS. |
| Sharpness | Sharpening of FSR 1 (90% is AMD's default) or CAS. |
| Anti-aliasing | FXAA or FXAA extreme, applied at the game's resolution before upscaling. |
| Generate missing mipmaps | Less shimmer on distant textures the game ships without mipmaps. |
| Distance blur | Softens distant textures that have their own mipmaps; higher shimmers less but is blurrier. |
| Keyboard as controller | Play with the keyboard (see *Keyboard controls*). |
| VSync, Fullscreen | |

They are saved in `onechanz.toml`, next to the game. More about some of them:

`onechanz.show_launcher = false` (*Show this launcher at startup* / *Game launcher at startup*) starts the game
directly. Hold **Shift** while starting it, or run it with `--launcher`, to see the launcher again.

`gpu.xenos.readback_resolve = "fast"` is required (`full` also works, `some` does not): without it the 3D renders almost black
(Xenia has the same problem, game-compatibility issue 984). It is the lightest mode that lights the scene.
`gpu.xenos.readback_resolve_max_length = 4096` (patched SDK, `patches\0011`) copies back only the 4 KB picture the game reads,
instead of every frame-sized one. 0 copies them all, which is slower and looks the same.

`gpu.xenos.texture_lod_bias = 2.2` (patched SDK, `patches\0002`) samples textures that have their own mips
that many levels blurrier, which stops the floor and fences shimmering in the distance. Mip-less UI art
is left alone; mipped full-screen art (loading screens) gets slightly softer. *Distance blur* in the launcher.

`gpu.xenos.shadow_softness = 1` (patched SDK, `patches\0009`) keeps the edges of the characters' shadows as soft as
on the console at any internal resolution, and smooths them. 0 gives hard edges, up to 4 makes them wider.

`gpu.xenos.present_effect` (patched SDK, `patches\0007`) picks how the picture is scaled to the screen: `bilinear`, `fsr`
(AMD FSR 1, sharp edges from a lower resolution) or `cas` (AMD CAS). *Upscaling* and *Sharpness* in the launcher.

`onechanz.english = false` (*Language*) plays the original Japanese. The English files are built from your own game files the
first time they are needed, into `<game folder>\English` (about 400 MB); the game's own files are never changed.
`translation\english.bin` holds only the translated text and redrawn pictures, plus where to copy the rest from
(`src\english.cpp`). A game file that isn't the original release is left out and stays as it is.

### Keyboard controls

With *Keyboard as controller* on, the keyboard acts as an Xbox 360 controller:

| Controller | Keys |
|---|---|
| Left stick (move) | W A S D |
| Right stick (camera) | Arrow keys |
| A | Space or `;` |
| B | Backspace or `'` |
| X | L |
| Y | P |
| LB / RB | 1 / 3 |
| LT / RT | Q or I / E or O |
| Start | Enter or X |
| Back | Tab or Z |
| D-pad | Shift + arrow keys |
| Left / right stick click | F / K |

To change a key, add a `keybind_*` line under `[hid]` in `onechanz.toml`, for example
`keybind_x = "J"`; several keys are separated by commas (`keybind_a = "Space,J"`). The names are
`keybind_a`, `_b`, `_x`, `_y`, `_left_shoulder`, `_right_shoulder`, `_left_trigger`, `_right_trigger`,
`_start`, `_back`, `_dpad_up`/`_down`/`_left`/`_right`, `_lstick_up`/`_down`/`_left`/`_right`,
`_rstick_up`/`_down`/`_left`/`_right`, `_lstick_press` and `_rstick_press`. `mnk_mouse = true` makes the
mouse move the camera.

### Updating

Close the game and press **Set up and build** again: it pulls the latest source and rebuilds only what
changed.

## What the port changes

- **`src/onechanz_hooks.cpp`**: Fixes and changes inside the game:
  - Frame pacing: corrects for late Windows timers to hold 60 FPS (`onechanz.frame_pacing = false` turns it off).
  - `TaskClearDone` stops characters twitching. The game waits for its physics thread on a flag that could still be set
    from the previous frame, so it sometimes read characters in the middle of their ground check. The hook clears
    the flag before each request.
  - `SkipStorageBoxes` and `ShortBootLoadingBox` shorten the start. Save and load errors still show.
  - The `quit_menu` hooks add QUIT to the main menu, with letters taken from the menu's own pictures.
  - The text hooks space letters by their width (`onechanz.proportional_text = false` turns them off).

- **`src/english.cpp`** and **`translation/english.bin`**: Build the English files from the player's own game files.
  **`src/achievements_en.h`** has the achievement texts.

- **`src/launcher.cpp`**: The launcher.

- **`patches/`**: Changes to the ReXGlue SDK:
  - `0001` adds `gpu.xenos.generate_missing_mips`, which generates missing mipmaps for DXT textures.
  - `0002` adds `gpu.xenos.texture_lod_bias`, the *Distance blur* option.
  - `0003` makes the GPU notice when the game writes to memory it freed and allocated again. This fixes Saaya's textures.
  - `0004` decodes Xenos float16 vertex data with its extended range.
  - `0005` adds `gpu.xenos.skip_pixel_shaders`, which skips the draws of the given pixel shaders. Not used by this port so far.
  - `0006` adds `gpu.xenos.skip_transfers_under_overwriting_rectangles` (on by default), which skips copying areas of the
    frame that a draw fully overwrites. It needs `gpu.xenos.async_shader_compilation = false`, the default here.
  - `0007` adds `gpu.xenos.present_effect` (`bilinear`, `cas` or `fsr`): AMD FidelityFX CAS and FSR 1 scaling. D3D12 only.
  - `0008` adds `ui.achievement_toasts` (on by default), so the game can hide ReXGlue's unlock pop-up while
    RecompLauncher shows its own.
  - `0009` adds `gpu.xenos.shadow_softness`: smooth shadow edges, whatever the internal resolution. D3D12 only.
  - `0010` picks the high-performance graphics card on PCs with two, such as gaming laptops. D3D12 only.
  - `0011` adds `gpu.xenos.readback_resolve_max_length`, which limits what is copied from the GPU to the CPU each frame.
  - `0012` stops a game timer from filling the system memory in about 18 minutes, after which a level could load without its
    characters.
  - `0013` keeps the reason at the end of the log when the graphics card is lost, so crash reports include it.

  Except `0002`, `0003`, `0009`, `0011`, `0012` and `0013`, they come from [OneeVorteX](https://github.com/d4rksp4rt4n/OneeVorteX), the port of
  *Onechanbara: Bikini Samurai Squad*.

- **`config/onechanz.toml`**: The default settings, including XInput first for controllers and all content licenses enabled,
  so installed DLC counts as owned.

## DLC by hand

The launcher and the setup (*Install DLC*) extract each package to
`user\0000000000000000\445007F4\00000002\<package>` and write a header with its display name to
`Headers\00000002\<package>.header`. The game needs that name: it ignores a package extracted by hand without a header.

## Known limits

- The first time you play, expect a few short stutters: shaders compile the first time each one is needed. They are saved,
  so later sessions load them at startup.
- Shadows get sharper with the internal resolution, but the game sets their base size.
- The game runs at 60 FPS at most: its logic advances a fixed step per frame, so a higher rate would speed it up.

## License
MIT for the code in this repository. The build also uses libmspack (LGPL 2.1), from the ReXGlue SDK's source, and the Recomp Achievements library, downloaded when building, under its own license. This is not an official product, and it is not affiliated with the game's publisher.
**You need to own the game.**
