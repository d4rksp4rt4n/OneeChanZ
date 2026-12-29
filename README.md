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
- **Adjustable field of view:** From 50% to 150% of the game's own view.
- **Anti-aliasing:** Optional FXAA or FXAA extreme.

### Performance Improvements
- **Consistent 60 FPS:** Better frame pacing removes the small timer delays that added up and held the game at about 57 FPS,
  below its intended 60.
- **Less stutter when effects first appear:** The shaders the game is known to use are built while it starts,
  from the first time you play.
- **Less GPU work:** The SDK no longer copies parts of the frame that the game is about to overwrite.

### Glitch Fixes
- **No twitching characters:** Characters no longer jump, land or stretch while standing still, a timing glitch
  that also shows in Xenia Canary.
- **Correct character textures:** Saaya as player 1 is no longer drawn with parts of Kagura's hair and face.
- **Correct lighting:** The 3D is fully lit, instead of nearly black with red outlines.

### Quality of Life
- **Faster start:** Skips the storage device question and the "Loading complete" box, and closes the "Loading"
  box as soon as the save is loaded instead of after at least 3 seconds.
- **Skip the logos:** An option to start at the title screen, without the logos and notices before it.
- **Quit from the main menu:** A new QUIT option below OPTION closes the game, after asking first.
- **Launcher:** Installs the game files and DLC and changes every option before the game starts. It can be turned off
  to start the game directly.
- **DLC support:** Aya & Saki, costumes and accessories work, installed from your own packages.
- **Controls you can change:** Every key, mouse button and controller button, in the setup's Controls tab. Two layouts are
  ready to use: mouse and keyboard, or keyboard only. Each stick has its own dead zone, for worn controllers.
- **Two players:** The game's Tag Play, with two controllers, or with one controller and the keyboard.
- **Save backups:** The last ten copies of your saves, made as the game starts.
- **Monitor and sound:** Choose the monitor the game opens on, and mute it while another window is in front.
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
Take `OneeChanZSetup.exe` from Releases (or build it with `setup\build.bat`), put it in an empty folder and run it. On the
**Home** tab, choose your disc image or its extracted folder and the title update, then press **SET UP**. It goes through five
steps: the build tools, the source, the patched SDK (`build-sdk.ps1`), the game files and the game itself. If a step
stops, the window says which one and why, and **TRY AGAIN** continues from there.

The build tools are a portable toolchain (about 1.6 GB, 1.4 GB on disk) in `tools\toolchain`, downloaded without
administrator rights and without touching the rest of your system:

- LLVM 22 (Clang and lld), CMake, Ninja, Python and MinGit;
- the MSVC C++ runtime libraries and Windows SDK, fetched from Microsoft with
  [xwin](https://github.com/Jake-Shadle/xwin). They come under
  [Microsoft's license](https://go.microsoft.com/fwlink/?LinkId=2086102), which the setup asks you to accept first.

If your PC lacks a recent Visual C++ runtime, which the game needs, it installs that too, and Windows
asks you to allow it.

Then press **PLAY**. The options are on the **Settings** and **Controls** tabs, and the **DLC** tab installs your packages. On
**Home**, **Open the game launcher** opens the game's own launcher, **Desktop shortcut** puts an OneeChanZ icon on your
desktop that starts the game, and **Set up and build** builds it again.

### With RecompLauncher

[RecompLauncher](https://recomplauncher.com) runs the same setup without its window (`OneeChanZSetup.exe --prepare`):
pick your disc image or extracted folder, the title update, and one DLC package if you have any (the others in
its folder are added too), tick Microsoft's
license for the build tools, and it builds the source of that release (its `setup-v` tag). It needs the
[Visual C++ runtime](https://aka.ms/vc14/vc_redist.x64.exe) installed first, since its installer asks for administrator
rights. Play starts the game through `OneeChanZSetup.exe --play`, and the options below are on the launcher's page for
the game. Windows only: the build uses PowerShell and Windows tools.

`setup\package.ps1` builds the setup and packs the release `.7z` with `recomplauncher.json` in it.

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
| Field of view | 50% to 150% of the game's own; higher shows more around the character. |
| Skip logos and notices | Starts at the title screen. Off by default. |
| Proportional text | Spaces letters by their width; off keeps the console's even spacing. |
| VSync, Fullscreen | |
| Monitor | The one the game opens on. Shown when there is more than one. |
| Mute in the background | No sound while another window is in front. |
| Keyboard | Play with the keyboard and mouse, or with the keyboard only (see *Controls*). |
| Co-op with keyboard and controller | Two players instead of one (see *Controls*). |

They are saved in `onechanz.toml`, next to the game. More about some of them:

`onechanz.show_launcher = false` (*Show this launcher at startup* / *Game launcher at startup*) starts the game
directly. Hold **Shift** while starting it, or run it with `--launcher`, to see the launcher again.

`gpu.xenos.readback_resolve = "fast"` is required (`full` also works, `some` does not): without it the 3D renders almost black
(Xenia has the same problem, game-compatibility issue 984). It is the lightest mode that lights the scene.
`gpu.xenos.readback_resolve_max_length = 4096` (patched SDK, `patches\0011`) copies back only the 4 KB picture the game reads,
instead of every frame-sized one. 0 copies them all, which is slower and looks the same.

`gpu.xenos.texture_lod_bias = 2.2` (patched SDK, `patches\0002`) samples textures that have their own mips
that many levels blurrier, which stops the floor and fences shimmering in the distance. Mip-less UI art
is left alone; mipped full-screen art (loading screens) gets slightly softer. *Distance blur* in the setup and the launcher.

`gpu.xenos.shadow_softness = 1` (patched SDK, `patches\0009`) keeps the edges of the characters' shadows as soft as
on the console at any internal resolution, and smooths them. 0 gives hard edges, up to 4 makes them wider.

`gpu.xenos.present_effect` (patched SDK, `patches\0007`) picks how the picture is scaled to the screen: `bilinear`, `fsr`
(AMD FSR 1, sharp edges from a lower resolution) or `cas` (AMD CAS). *Upscaling* and *Sharpness* in the setup and the launcher.

`onechanz.english = false` (*Language*) plays the original Japanese. The English files are built from your own game files the
first time they are needed, into `<game folder>\English` (about 400 MB); the game's own files are never changed.
`translation\english.bin` holds only the translated text and redrawn pictures, plus where to copy the rest from
(`src\english.cpp`). A game file that isn't the original release is left out and stays as it is.

### Controls

On the setup's **Controls** tab, click a key or button and press the one you want instead. If something else already uses it,
the two swap. **Esc** cancels. For a controller, you can also pick the button from the list, which works with PlayStation
and other pads. The game's own prompts keep showing the Xbox buttons.

**Use them to play** turns the keyboard and mouse on. They play as an Xbox 360 controller, with one of these layouts or your
own:

| Action | Xbox 360 | Mouse and keyboard | Keyboard only |
|---|---|---|---|
| Move | Left stick | W A S D | W A S D |
| Camera | Right stick | Mouse, or I J K L | Arrow keys |
| Attack 1 | X | Left click | L |
| Attack 2 | Y | E | P |
| Sub-weapon | B | F | Backspace or `'` |
| Jump | A | Space | Space or `;` |
| Recover blood | X + A | X | C |
| Vamp Skill | Y + B | C | V |
| Lock on | RB | Right click | 3 |
| Clean the weapon, reload | LB | Middle click or R | 1 |
| Change weapon | LT | Mouse wheel or Q | Q or I |
| Step, dash | RT | Shift | E or O |
| Pause | Start | Enter or Esc | Enter or X |
| Camp menu | Back | Tab | Tab or Z |
| Taunt / switch partner | D-pad up / down | Arrow keys | Shift + arrow keys |
| Switch target, right stick press | Stick presses | Z, V | F, K |

**Two players.** *Tag Play*, under *Mission*, needs no setting with two controllers. To play it with the keyboard and one
controller, turn on **Co-op with a controller**; otherwise both control the same player. Press Start on the keyboard at the
title screen: it holds the save, and a controller that starts first plays without saving.

By hand, these are the `keybind_*` lines under `[hid]` in `onechanz.toml` (`keybind_x = "LMB"`, several keys separated by
commas; a key on two buttons presses both), `pad_remap` for the controller (`"a=x,x=a"` swaps A and X),
`left_stick_deadzone` and `right_stick_deadzone` (0 to 0.5), and `mnk_own_user` for co-op. `mouse_camera` and
`mouse_sensitivity` are under `[onechanz]`.

### Save backups

Each time the game starts, it copies your saves and achievements to `user\backups`, next to `onechanz.exe`, in a folder named
after the date and time. It does so only when they changed since the last copy, and keeps the last ten. **Save backups** on
the setup's **Home** tab opens that folder.

To go back to one, close the game and copy what's inside its folder into `user`, replacing the files there. To keep one for
good, rename its folder.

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
  - `MouseCamera` adds the mouse's motion to the right stick after the game has taken off its dead zone, so the camera
    follows the mouse at any speed.
  - The `quit_menu` hooks add QUIT to the main menu, with letters taken from the menu's own pictures.
  - `FovScale` widens or narrows every camera's view (`onechanz.fov_scale`), and `SkipIntro` starts the menus at the title
    screen (`onechanz.skip_intro`).
  - The text hooks space letters by their width (`onechanz.proportional_text = false` turns them off).

- **`src/english.cpp`** and **`translation/english.bin`**: Build the English files from the player's own game files.
  **`src/achievements_en.h`** has the achievement texts.

- **`src/shader_list.cpp`**: Adds the shaders and pipelines the game is known to use to ReXGlue's shader cache as
  the game starts. The shaders come from your own copy: `src/shader_list.bin` only says where they are, and is
  made by `bench/shader_list.py`.

- **`src/launcher.cpp`**: The launcher. **`src/save_backup.cpp`**: The save backups.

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
  - `0014` adds `hid.pad_remap`, which swaps controller buttons, and lets Shift, Ctrl, Alt and the mouse wheel be used as keys.
    Holding one of the first three no longer stops the other keys. The stick dead zones work in every direction.
  - `0015` adds `hid.mnk_own_user`, which gives the keyboard and mouse a player of their own, with the controllers after it.
  - `0016` leaves room at the end of the GPU upload pages, which some AMD drivers appear to read past: a likely cause of
    "device hung" crashes. D3D12 only.
  - `0017` adds `gpu.d3d12.dred` (on by default): when the graphics card is lost, the log says what it was doing.

  Except `0002`, `0003`, `0009`, `0011`, `0012`, `0013`, `0016` and `0017`, they come from [OneeVorteX](https://github.com/d4rksp4rt4n/OneeVorteX), the port of
  *Onechanbara: Bikini Samurai Squad*.

- **`config/onechanz.toml`**: The default settings, including XInput first for controllers and all content licenses enabled,
  so installed DLC counts as owned.

## DLC by hand

The launcher and the setup (*Install DLC*) extract each package to
`user\0000000000000000\445007F4\00000002\<package>` and write a header with its display name to
`Headers\00000002\<package>.header`. The game needs that name: it ignores a package extracted by hand without a header.

## Known limits

- A short stutter is still possible the first time a rare effect appears: its shader may not be in the port's list. It is
  saved, so later sessions load it at startup.
- Shadows get sharper with the internal resolution, but the game sets their base size.
- The game runs at 60 FPS at most: its logic advances a fixed step per frame, so a higher rate would speed it up.

## License
MIT for the code in this repository. The build also uses libmspack (LGPL 2.1), from the ReXGlue SDK's source, and the Recomp Achievements library, downloaded when building, under its own license. This is not an official product, and it is not affiliated with the game's publisher.
**You need to own the game.**
