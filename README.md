# Super Stardust HD — 3D Stereo Edition (Project Stardust)

Play **Super Stardust HD (PS3, NPEA00014)** natively on Windows in **real stereoscopic 3D**: on a passive 3D monitor,
a 3D TV or projector, a wide SBS display, or via cross-eyed / parallel free-viewing.

This is the stereoscopic 3D edition of [Project Stardust](https://github.com/thelastant/project-stardust) by
[thelastant](https://github.com/thelastant), a static recompilation of the PS3 game's PPU and SPU code into a native
Windows executable. Because Super Stardust HD natively supports PlayStation 3 720p stereoscopic 3D, this edition
exposes `CELL_VIDEO_OUT_RESOLUTION_720_3D_FRAME_PACKING` to the game and unpacks its real left- and right-eye renders
directly in the Vulkan present pass — no depth-buffer reconstruction, no 2D-to-3D conversion.

![Planet Lave in side-by-side 3D: ship firing inside the orbital shield](docs/screenshots/lave_ship_sbs.jpg)

*Planet Lave. Full side by side, left eye on the left: view it on a 3D display, in a VR viewer, or with the parallel
free-viewing method. More [below](#screenshots).*

> [!NOTE]
> **Unofficial fan project.** Not affiliated with or endorsed by Sony Interactive Entertainment or Housemarque.
> **No game files, firmware, keys, or prebuilt game binaries are included**: you must supply your own decrypted
> `EBOOT.ELF` from **Super Stardust HD NPEA00014 (update 6.00)** and PS3 system software **4.93** (`PS3UPDAT.PUP`).
> The builder recompiles the game locally on your PC from your own files.

> [!IMPORTANT]
> **Built with heavy AI assistance.** The stereo 3D output pipeline, Windows launcher, and SPURS concurrency fix in this
> edition were developed with AI coding assistants directed, tested, and reviewed by agrofubris, building on thelastant's
> upstream Project Stardust. Please report issues specific to this 3D edition here, not upstream.

## What this edition adds

Built on top of upstream [Project Stardust](https://github.com/thelastant/project-stardust) (`0.1.0-alpha.2`):

- **Native PS3 Stereoscopic 3D**: Exposes PS3 720p 3D frame-packing (`1280×1470`) to the game and unpacks both eyes into
  9 Vulkan output modes: **Side-by-Side** (Half & Full), **Top-and-Bottom** (Half & Full), **Cross-View** (Half & Full),
  **Interlaced** & **Interlaced (Reversed)** (with window-position row-parity tracking), and **Off (2D)**.
- **3D-friendly menus & overlays**: 2D boot/title screens are duplicated into both eyes at zero parallax when stereo is
  active so 3D TVs and projectors stay readable, and the `F1` debug overlay and save dialogs are composited per-eye with
  remapped mouse coordinates.
- **Native Windows Launcher** (`Stardust Launcher.exe` / `Play.cmd`): Stardust-themed settings launcher to configure
  stereo mode, resolution scale (up to 4×), window size, fullscreen, anti-aliasing, anisotropic filtering, and frame
  limiter before launching.
- **SPURS gameplay hang fix** (also submitted upstream as
  [PR #1](https://github.com/thelastant/project-stardust/pull/1)): Replaces blind atomic stores in
  `ReservationTable::putllc()` and `storeConditional()` with atomic compare-and-swap, resolving the
  `CellSpursTaskset.cc:423` / `shutdown_completion_event.c:124` SPURS abort during gameplay.
- **Native Windows gamepads & Visual Studio 2022 build support**.

## Screenshots

Full side by side (`sbs-full`), left eye on the left, captured at 2× internal resolution scale directly from the game's
native 3D frame-packed output.

![Asteroids orbiting Planet Lave in side-by-side 3D](docs/screenshots/lave_asteroids_sbs.jpg)
![Arcade planet select menu in side-by-side 3D](docs/screenshots/arcade_menu_sbs.jpg)

## Build from Command Prompt (Windows)

Install the Windows prerequisites first: **Visual Studio 2022 or later** (with C++ desktop tools and Windows SDK),
**LunarG Vulkan SDK**, **Python 3.10+**, **Git**, and **PowerShell 7**. Clang, CMake, Ninja, and pinned build
dependencies are fetched and SHA-256 verified automatically.

Run `run.cmd` and pass (or drag-and-drop when prompted) your decrypted `EBOOT.ELF` (**Super Stardust HD NPEA00014
update 6.00**) and PS3 firmware **4.93** `PS3UPDAT.PUP`:

```bat
run.cmd "C:\path\to\EBOOT.ELF" "C:\path\to\PS3UPDAT.PUP"
```

The builder checks your inputs, recompiles the game locally, runs the test suite, and outputs a portable folder in
`ProjectStardust\`:

```text
ProjectStardust\
  SUPER STARDUST HD.exe     the recompiled game
  Stardust Launcher.exe     display & stereo settings launcher
  *.dll                     runtime libraries
  Play.cmd                  opens the launcher
  config.json               portable paths and saved settings
  NPEA00014\USRDIR\...      your local game data
  data\libsre.reloc.elf     relocated firmware module
  saves\                    save data
  cache\shaders\            shader cache
  fonts\  licenses\         UI font and dependency notices
  Logs\run.log              runtime log
```

Your original game and firmware files remain untouched and are never uploaded. For full input-file details and
troubleshooting, see [Getting your files](docs/getting-files.md), [Runtime options](docs/runtime-options.md), and
[Troubleshooting](docs/troubleshooting.md).

## Playing in Stereoscopic 3D

1. Open `Play.cmd` (or `Stardust Launcher.exe`). Pick your **Stereo output** mode and click **Play**.
2. At the title screen, press **Start** (**V** on the default keyboard layout), then choose **Play in 3D** with
   **Circle** (**X** on the keyboard) so the game renders both eyes.

| Display | Launcher mode |
| --- | --- |
| Passive 3D monitor | **Interlaced** or **Interlaced (Reversed)** (fullscreen at native resolution) |
| 3D TV or projector | **Side-by-Side (Half)** or **Top-and-Bottom (Half)** |
| Wide SBS display or VR viewer | **Side-by-Side (Full)** |
| Cross-eyed free viewing | **Cross-View (Half)** or **Cross-View (Full)** |

You can also switch stereo modes live in-game from the **F1** overlay (`Stereoscopic 3D`).

## Credits & License

- **Upstream recompilation & runtime:** [thelastant/project-stardust](https://github.com/thelastant/project-stardust)
  (ISC license — see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- **3D Stereo edition & launcher:** [agrofubris](https://github.com/agrofubris).

Project code is under the ISC license in [LICENSE](LICENSE), covering the code only and granting no rights in the game
or its data. Super Stardust HD and PlayStation are trademarks of their respective owners.
