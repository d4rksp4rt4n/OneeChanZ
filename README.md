# OneeChanZ

A native PC port of the Xbox 360 game *Onechanbara Z Kagura* (title ID `445007F4`), made with the
[ReXGlue](https://github.com/rexglue/rexglue-sdk) static recompiler. Early state: it boots and plays;
see *Status*. The game's code is recompiled on your PC from your own copy, so this repository holds
no game data and no generated code (`generated/` is git-ignored; never commit or share it, or anything from the disc or DLC).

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

Manual build:

```powershell
.\get-toolchain.ps1 -AcceptMicrosoftLicense   # first time: the portable toolchain into ..\tools\toolchain
.\build-sdk.ps1                               # first time: the patched SDK into ..\tools\rexglue-src
.\build.ps1                                   # generates the C++ and builds out\build\win-amd64\RelWithDebInfo
```

Without `..\tools\toolchain`, the scripts use Visual Studio 2026 with the C++ tools and Clang instead
(found with vswhere). Copy `config\onechanz.toml` next to `onechanz.exe` and set `game_root` to the game
folder. Run `onechanz.exe`; `--play` skips the launcher.

## Options
2x resolution, 16x anisotropic filtering, generated mipmaps, keyboard as controller (`hid.mnk_mode`),
installed DLC counts as owned. Set in the launcher or in `onechanz.toml`.

`onechanz.show_launcher = false` (*Show this launcher at startup* / *Game launcher at startup*) starts the game
directly. Hold **Shift** while starting it, or run it with `--launcher`, to see the launcher again.

`gpu.xenos.readback_resolve = "fast"` is required (`full` also works, `some` does not): without it the 3D renders almost black
(Xenia has the same problem, game-compatibility issue 984). It is the lightest mode that lights the scene.

`gpu.xenos.texture_lod_bias = 2.2` (patched SDK, `patches\0002`) samples textures that have their own mips
that many levels blurrier, which stops the floor and fences shimmering in the distance. Mip-less UI art
is left alone; mipped full-screen art (loading screens) gets slightly softer. *Distance blur* in the launcher.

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

## Status
- Boots, menus and missions play, lit, at a steady 60 FPS (frame pacing hook in `src/onechanz_hooks.cpp`;
  `onechanz.frame_pacing = false` turns it off).
- `patches\0003` fixes stale character textures (Saaya as player 1 drawn with Kagura's hair and face): the GPU
  missed the game's writes into memory it freed and allocated again.
- DLC works when installed by the launcher or the setup (*Install DLC*): Aya & Saki, costumes and accessories.
  Each package is extracted to `user\0000000000000000\445007F4\00000002\<package>` and gets a header in
  `Headers\00000002\<package>.header` with the package's display name. The game needs that name in the content list:
  a package extracted by hand without a header is listed under its file name, and the game ignores it.
- The patched SDK also carries `patches\0004` (Xenos float16 vertex data decoded with its extended range) and
  `patches\0005` (`gpu.xenos.skip_pixel_shaders`, draws skipped by pixel shader hash; unused here so far), from OneeVorteX.
- `patches\0006`, also from OneeVorteX, skips render target transfers under rectangles a draw fully overwrites
  (`gpu.xenos.skip_transfers_under_overwriting_rectangles`, on by default). It lowers GPU time and only works with
  `gpu.xenos.async_shader_compilation = false`, the default here.
- Characters no longer jump, land or stretch while standing still. The game waits for its physics thread on a flag that
  could still be set from the previous frame, so it sometimes read characters in the middle of their ground check;
  `TaskClearDone` in `src\onechanz_hooks.cpp` clears the flag before each request.
- The "Select a storage device?" question and the boot's "Loading complete" box are skipped (`SkipStorageBoxes`): there is
  only one storage device on PC. Save and load errors still show. The boot's "Loading" box closes when the save is loaded instead of
  after at least 3 seconds (`ShortBootLoadingBox`).
- Not done: shadow resolution (the shadow map scales with `gpu.resolution_scale_*`, but its base size is the game's).
- The old port's other game hooks (QUIT menu, DLC scan skip, timer/movie workarounds) are not ported.

## License
MIT for the code in this repository. The build also uses libmspack (LGPL 2.1), from the ReXGlue SDK's source. This is not an official product, and it is not affiliated with the game's publisher.
**You need to own the game.**
