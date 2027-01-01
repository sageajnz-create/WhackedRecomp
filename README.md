<p align="center">
  <img src="assets/logo.png" alt="Whacked! Recompiled" width="520" />
</p>

<h3 align="center">Whacked! (Original Xbox, 2002) Static x86-to-x64 Recompilation for Windows and Linux</h3>

<p align="center">
  <a href="https://github.com/sageajnz-create/WhackedRecomp/actions/workflows/ci.yml"><img src="https://github.com/sageajnz-create/WhackedRecomp/actions/workflows/ci.yml/badge.svg" alt="CI Build" /></a>
  <a href="https://github.com/sageajnz-create/WhackedRecomp/releases/latest"><img src="https://img.shields.io/github/v/release/sageajnz-create/WhackedRecomp?color=1db954&label=Release" alt="Latest Release" /></a>
  <img src="https://img.shields.io/badge/Platform-Windows%20x64%20%7C%20Linux%20x64-0d1117?logo=linux&logoColor=white" alt="Platform" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-f5a623" alt="MIT License" /></a>
</p>

<p align="center">[![Listed on PlayPorted](https://playported.com/badge.svg)](https://playported.com/ports/3600-whacked/)</p>

<p align="center">
  <a href="https://recomplauncher.com/game/whackedrecomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

> **Important:** This repository contains **zero copyrighted game assets, XBE binaries, keys, or disc images**. You must supply your own legally obtained copy of *Whacked!* (Original Xbox).

---

## How to Play

1. Download the latest release for your OS (`WhackedRecomp-*-Windows-x64.zip`, `WhackedRecomp-*-Linux-x64.tar.gz`, or `WhackedRecomp-*-Linux-x64.AppImage`), **or install directly via [RecompLauncher](https://recomplauncher.com/game/whackedrecomp)**.
2. Launch `WhackedRecomp` (`./WhackedRecomp` on Linux).
3. On the **Play & Setup** tab, supply your copy of *Whacked!*:
   - **Drag and drop** your `.iso` / `.xiso.iso` disc image (trimmed XISO or full Redump XGD1 DVD) or extracted game folder (`default.xbe`) directly onto the launcher window, **or**
   - Click **Browse...** (built-in cross-platform & controller-friendly picker) or **Auto-Find**.
4. Plug in any controller (Xbox, PlayStation DualSense/DS4, Nintendo Switch Pro) or use Keyboard controls.
5. Click **PLAY WHACKED!**.

Windowed resolution presets fit the usable area of the current monitor, including room for the title bar and borders. Select **Vulkan** under **Graphics API (Next Launch)** and relaunch, or pass `--renderer vulkan`. Windows builds include DXVK beside the executable. Linux uses Mesa Zink and the installed Vulkan driver.

Release packages bundle LGPL FFmpeg (`bin/ffmpeg.exe` on Windows, `usr/bin/ffmpeg` in the Linux AppImage/tarball) so Bink cutscenes, main-menu wheel animations, and Studio B arena door previews work out of the box. For local source builds, install `ffmpeg` on your `PATH` or place it beside the WhackedRecomp executable.

### Supported Game Dumps
- Original Xbox **XISO** (`.iso`, `.xiso.iso`)
- Full **Redump DVD (XGD1)** `.iso`
- **Extracted game folder** containing `default.xbe` and disc data

---

## Features

- **Cross-Platform Graphics Backends**: Hardware **Direct3D 11** (Windows default), **Vulkan** (DXVK on Windows / Mesa Zink on Linux), and **OpenGL 3.3 Core** with **Off/2x/4x/8x MSAA**, **16x Anisotropic Filtering**, **50%–200% Internal Render Scale**, **Low/Medium/High/Ultra Quality Presets** (with automatic low-VRAM/software adapter detection), custom **NV2A shader translation** (canonicalized FF keys, content-hash shader sharing, background disk-cache preload, and FF warmup), and **waitable flip-discard / high-resolution deadline frame pacing**.
- **Widescreen, Ultrawide & HD Enhancements**: True **16:9 / 21:9 Hor+ widescreen**, optional **720p native Xbox mode flag**, optional **unstretched 4:3 HUD**, and a post-processing **FidelityFX-style CAS Sharpen & 8-tap Bloom** pass.
- **Frame-Time Telemetry HUD**: Performance HUD displays FPS, frame time (`ms`), 1% low FPS, and a live frame-time sparkline graph. Gameplay is capped cleanly to **60 FPS (Original)** or **30 FPS (Battery / Low-End)** because *Whacked!* simulation timing is frame-locked to 60 Hz.
- **Menu & Video Upscaling** uses bicubic texture filtering to smooth enlarged menu art, HUD elements, and Bink video frames on both renderers.
- **High-DPI Launcher & In-Game Overlay**: Built-in **Dear ImGui** startup launcher with bundled Xbox-themed artwork and **`F1` / Xbox Guide / `L3+R3`** in-game pause/settings overlay featuring full gamepad navigation, diagnostics/cache tools, and `F12` PNG screenshots.
- **RecompAchievements Ready**: Integrated `rl-achievements` (`rcheevos`) runtime supporting RetroAchievements memory rules, save-load protection, and live Rich Presence when launched via [RecompLauncher](https://recomplauncher.com).
- **Expanded 4-Player Controller Support**: SDL2 GameController auto-detection with hot-plugging, auto Xbox / PlayStation / Nintendo button glyphs, true 2D radial deadzones, camera sensitivity & Y-inversion controls, dual-motor haptic rumble, and customizable keyboard bindings.
- **Stereo Audio & Bink FMVs**: Real-time 44.1 kHz SDL2 stereo mixer with ADPCM/PCM decoding, DirectSound mix-bin stereo panning, soft-clip limiter, separate Master/SFX/Music sliders, and Bink video/audio playback.
- **Online & LAN Multiplayer (Virtual System Link)**: Zero-privilege virtual Xbox UDP router (`10.69.x.1` virtual IPs) supporting:
  - **LAN Multicast** auto-discovery between local/LAN instances
  - **Online Room Hosting & Joining** via shareable `WHK-XXXX-XXXX-XXXX` room codes or `IP:Port` (no root/admin required on Linux, includes optional UPnP & STUN external IP discovery)
- **Portable & OS-Native Storage**: Writes saves (`UDATA/`, `TDATA/`), settings (`whacked_config.ini`), caches (`cache/shaders/`), and logs (`logs/whacked.log`) cleanly inside `./userdata` (portable mode / `portable.txt`), `{data}` when launched by RecompLauncher, or OS per-user folders (`%APPDATA%\WhackedRecomp` on Windows, `~/.local/share/WhackedRecomp` on Linux).

---

## Quick Controls Reference

| Action | Gamepad | Default Keyboard |
| --- | --- | --- |
| Move | Left Stick | `W` / `A` / `S` / `D` |
| Camera | Right Stick | `I` / `J` / `K` / `L` |
| D-Pad | D-Pad | Arrow Keys |
| `A` / `B` / `X` / `Y` | `A` / `B` / `X` / `Y` (or Cross/Circle/Square/Triangle) | `Space` / `Left Shift` / `Q` / `E` |
| White / Black (`LB` / `RB`) | `LB` / `RB` | `C` / `V` |
| Left / Right Triggers | `LT` / `RT` | `F` / `R` |
| `Start` / `Back` | `Start` / `Back` | `Enter` (`Esc` outside the start screen) / `Tab` (`Backspace`) |
| **Quit Prompt (start screen)** | **Xbox B / PlayStation Circle** | **`Esc`** |
| **In-Game Overlay** | **Guide** or **`L3 + R3`** | **`F1`** |
| **Screenshot (PNG)** | — | **`F12`** |
| **Fullscreen Toggle** | — | **`Alt + Enter`** |

All keyboard bindings can be remapped interactively inside the **Controllers** tab.

---

## Online Multiplayer Guide

Open **Multiplayer** in the launcher or the in-game F1 menu.

- **Same PC** — connect your controllers and use the game's local multiplayer.
- **Same network** — connect every PC to the same Wi-Fi or router. Open **Multiplayer > System Link** in Whacked!. One player creates a match and the others join.
- **Internet host** — choose **Create a room**, click **Create room**, then **Copy room code** and send it to your friends. Automatic router setup runs in the background.
- **Internet guest** — choose **Join a friend**, click **Paste code**, then **Join room**. Wait for the connected message.

Once connected, click **PLAY WHACKED!** or **Back to game**. Everyone opens **Multiplayer > System Link** inside Whacked!, where the host creates the match. The launcher room connects the PCs, and the game's System Link menu starts the match.

**Connection help** includes firewall, router, and VPN guidance. **Advanced settings** contains the UDP port, UPnP option, addresses, and packet counts. Internet rooms use direct UDP connections, so some routers and mobile networks require manual port forwarding or a shared VPN network.

---

## Building from Source

### Windows (Visual Studio 2022/2026 + CMake + Ninja)
CMake automatically fetches SDL2 (`release-2.30.9`), Dear ImGui (`v1.91.9b`), `stb_image_write.h`, and `stb_image.h` (and compiles vendored `third_party/rl_achievements`).
```bat
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake --preset windows-release
cmake --build --preset windows-release
ctest --test-dir build --output-on-failure
```
Output executable: `build\WhackedRecomp.exe`.

### Linux (Ubuntu / Debian / Arch / SteamOS)
Install build prerequisites (`cmake`, `ninja-build`, `pkg-config`, `libsdl2-dev`, OpenGL headers):
```bash
sudo apt install build-essential cmake ninja-build pkg-config libsdl2-dev libgl-dev
cmake --preset linux-release
cmake --build --preset linux-release
ctest --test-dir build_linux --output-on-failure
```
Output executable: `build_linux/WhackedRecomp`.

---

## Command-Line Options

```
WhackedRecomp [--game <iso-or-folder>] [--data <dir>] [--renderer auto|d3d11|opengl|vulkan]
              [--width <px> --height <px>] [--render-scale <50..200>] [--msaa <0|1|2|4|8>]
              [--widescreen 0|1] [--fullscreen 0|1] [--display <idx>]
              [--vsync 0|1] [--fps-cap <30|60>] [--mute] [--volume <0..1>]
              [--perf-log <csv>] [--host <port> | --join <WHK-code-or-ip:port>]
              [--verify-iso <path>] [--no-launcher] [--launcher] [--help] [--version]
```

## License

MIT License — see [LICENSE](LICENSE). Third-party `rl-achievements`, `rcheevos`, and `cJSON` notices live under `third_party/rl_achievements/`.
