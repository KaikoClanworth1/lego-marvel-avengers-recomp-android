<p align="center">
  <img src="docs/images/logo.png" alt="LEGO Marvel's Avengers" width="505">
</p>

<h1 align="center">Lego Marvel Avengers — Android Port</h1>

<p align="center">
  The 2016 PC game, running natively on an Android phone with Vulkan. Not an emulator.<br>
  <b>By KaikoClanworth</b>
</p>

<p align="center">
  <img src="docs/images/hero.jpg" alt="Captain America in the open-world city, on a phone with touch controls" width="100%">
</p>

> [!IMPORTANT]
> **There is no game in this repository.** You need your **own copy** of *LEGO Marvel's Avengers* on **Steam**. The app checks that you own it and downloads the game from Steam with your account.

> [!TIP]
> **[Get Kaiko's Ports](https://github.com/KaikoClanworth1/kaikos-ports/releases/latest)**, the app that installs and runs this port. It is a work in progress, tested on one phone so far (Galaxy Z Fold7, Adreno 830).

---

## Pictures

<table>
  <tr>
    <td width="50%"><img src="docs/images/city.jpg" alt="The open-world city at 1920x1080"><br><sub><b>The city</b> at 1920x1080, with the performance display on</sub></td>
    <td width="50%"><img src="docs/images/level.jpg" alt="A story level in the snow"><br><sub><b>A story level</b>, with touch controls</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/menu.jpg" alt="The game's main menu on the phone"><br><sub><b>The main menu</b>, text drawn at the screen's full resolution</sub></td>
    <td><img src="docs/images/map.jpg" alt="The level map"><br><sub><b>The level map</b></sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/settings.jpg" alt="The app's settings page with presets"><br><sub><b>The app</b>: presets, resolution, frame rate and heat control…</sub></td>
    <td><img src="docs/images/graphics.jpg" alt="The app's graphics settings"><br><sub>…and the game's own graphics settings, without starting the game</sub></td>
  </tr>
</table>

The game pictures are of this port running on the phone.

---

## Install in 3 steps

1. **[Get Kaiko's Ports](https://github.com/KaikoClanworth1/kaikos-ports/releases/latest)**, the free Android app for all of these ports, and install the `.apk`.
2. **Sign in with Steam** in the app. Name and password with Steam Guard, or a QR code. The password goes only to Steam and is never kept.
3. **Open LEGO Marvel's Avengers and press Install.** The app fetches the game from Steam with your account, and the port from this page's [releases](../../releases). Then press **Play**.

> [!NOTE]
> You don't have to download anything from this page by hand. The `.kpp` file in the releases is the port in locked form: it opens only with the program file of your own copy of the game, which the app gets from Steam.

**You need**

- **LEGO Marvel's Avengers** in your Steam library. The app asks Steam, and installs nothing you don't own. [View it on Steam](https://store.steampowered.com/app/405310)
- A 64-bit Android phone or tablet with Android 11 or newer and Vulkan 1.1.
- About 9 GB of free space, more with DLC.

---

## What it does

- ✅ **Native code**: the game's x64 program is translated to C++ and compiled for ARM64. No emulator, no translation layer.
- ✅ **Native Vulkan 1.1**: the game's Direct3D 11 drawing is done by the port's own renderer, and its 2,103 shaders are converted to SPIR-V.
- ✅ **60 fps**: in levels and in the open-world city.
- ✅ **Steam sign-in**: with name, password and Steam Guard, or a QR code. The password goes only to Steam and is never kept.
- ✅ **Downloads the game** from Steam in the app, with the DLC you own, and lets you switch packs on and off.
- ✅ **Saves and achievements**: your Steam cloud saves, and a Steam-style achievement pop-up at the bottom right.
- ✅ **Any screen shape**: the 3D world fills wide and foldable screens while the HUD keeps its shape.
- ✅ **Upscaling**: Snapdragon Game Super Resolution 1, with the HUD and text drawn at the screen's full resolution.
- ✅ **Heat control**: lowers the resolution in small steps as the phone warms up, and keeps 60 fps.
- ✅ **Settings in the app**: presets, resolution (also while playing), frame rate, and the game's graphics options.
- ✅ **Touch controls**: the full pad on screen.
- 🧪 **Controllers**: up to four, with rumble; the on-screen controls hide when one is connected. Not yet tried with a real controller.
- ✅ **Performance display**: frame rate, CPU and GPU use, draw calls and memory.
- 🧪 **Custom graphics drivers**, chosen in the app for all games or only for this one. A Qualcomm driver starts the game on the test phone.

**Still rough.** Things marked 🧪 need more testing. Also open: translating the game on the phone itself (today that step runs on a PC), and playing a DLC level from start to finish. [HOW-IT-WORKS.md](HOW-IT-WORKS.md) lists what is not done yet.

---

## Measured on the phone

25 minutes standing in the city, 60 fps limit, Galaxy Z Fold7:

| Setting | Frame rate | Warmest |
|---|---|---|
| Full 2520x1080, all effects | drops to 44 fps after about 7 minutes | 45 °C, the phone slows itself down |
| "Cool 60" preset with heat control | 60 fps throughout (lowest 59.8) | 43 °C |

With the upscaler, the HUD at full resolution costs about 7% more GPU work than upscaling the whole picture.

<p align="center">
  <img src="docs/images/hud-on-phone.png" alt="The HUD drawn at full resolution next to the HUD upscaled with the world" width="100%"><br>
  <sub>The HUD upscaled with the world, and drawn at the screen's full resolution</sub>
</p>

---

## How it works

1. **Translate.** The recompiler reads `LEGOMARVELAvengers_DX11.exe` and writes C++: 75,731 functions, 4.35 million instructions.
2. **Compile.** That C++ is compiled for ARM64, laid out for the paths the game actually takes.
3. **Stand in for Windows.** A runtime answers the 292 Windows functions the game calls: files, threads, sound, input, Steam.
4. **Draw.** The renderer turns the game's Direct3D 11 calls into Vulkan and converts its shaders.
5. **Wrap.** The Android app signs in to Steam, downloads the data, and starts the game.

The full story, with the problems met on the way and the numbers, is in **[HOW-IT-WORKS.md](HOW-IT-WORKS.md)**.

---

## Build it yourself

This repository holds only hand-written code. It contains no game files and nothing generated from them.

### Layout

| Folder | What it is |
| --- | --- |
| `recomp/` | The recompiler (`recomp.cpp`): x64 Windows program to C++, with the register and flag model (`regs.h`) and a list of function addresses that get special treatment for unaligned memory access (`split.txt`) |
| `runtime/` | The CPU-state header the generated C++ is compiled against (`x64.h`), Steam and DLC answers (`steamlocal.h`, `dlc.h`), live settings (`live.h`) |
| `runtime/win/` | The Windows test host (`boot.cpp`): runs the recompiled game hidden and muted on the PC |
| `runtime/android/` | The Android host: Windows functions (`kernel.cpp`, `user.cpp`), sound (`audio.cpp`), start-up and driver loading (`host.cpp`), the link to the app (`jni.cpp`), a command-line runner (`main.cpp`) |
| `render/` | The Vulkan 1.1 renderer (`vkr.cpp`, function table `vkfn.h`), the shader converter DXBC to SPIR-V (`dxbc.cpp`), own shaders (`far.hlsl`, `huddepth.frag`), Qualcomm's upscaler (`sgsr1.*`, licence in `sgsr1-LICENSE.txt`), texture decoding for GPUs without BC formats (`bcdec.h`) |
| `app/` | The Android app `dev.recomp.lar`: Steam sign-in (`Steam.java`, `Vault.java`, `Qr.java`), game and DLC download (`GameDownload.java`, `DownloadService.java`), settings (`Home.java`, `Options.java`), the game screen with controls, heat control and achievement pop-up (`Main.java`), achievements, saves, profile and drivers |
| `tests/` | Instruction-level difference test (`difftest.cpp`), shader converter test (`test_dxbc.cpp`), Steam sign-in and download tests against a pretend server |
| `third_party/libadrenotools/` | Loader for exchangeable graphics drivers (BSD 2-Clause, licences inside) |
| `*.sh`, `*.py` | Build, install, test and measuring scripts. Each script's header comment gives its exact usage |

### Not in this repository

| Needed | Where it comes from |
| --- | --- |
| `LEGOMARVELAvengers_DX11.exe` and the game's data | The owner's own Steam install; the path is set as `GAME` in `env.sh`. On the phone the app downloads the data from Steam after sign-in |
| Generated C++, objects, libraries, converted shaders, app package | Rebuilt by the scripts into `build/` |
| The app's icon | Taken from Steam's files on the PC by `appicon.py` when the app is built |
| Steam login libraries (JavaSteam and what it needs) | Downloaded from Maven Central by `getlibs.py`, each checked against its published checksum |
| LLVM/Clang for Windows | Expected at `C:\Program Files\LLVM` (Clang 23) |
| Android NDK and build tools | The copy inside a Unity 6 install, used read-only; the path is set as `AP` in `env.sh` |
| Android platform tools (`adb`) | Expected in the Android SDK under `%LOCALAPPDATA%` |
| Python packages | `capstone` (disassembler), `Pillow` |
| The phone's address | `env.local.sh` next to `env.sh`, one line: `export DEV=address:port` |

The scripts use the paths in `env.sh`; change them there if a tool or the game is somewhere else.

### Build order

1. `recompile.sh` builds the recompiler and translates the game into `build/gen`.
2. `build.sh` compiles the generated code for the PC; `link.sh` builds the Windows test host
   (`build/boot.exe`). `pc.sh` does all three for whatever changed.
3. `test.sh` runs the PC build hidden and muted and checks that the real game folder was not touched.
4. `build.sh arm` compiles the generated code for ARM64. `prof.sh` first records which paths the
   game takes, so the phone build is laid out for them.
5. `linkarm.sh app` builds the Android host and packages the app (`build/lar.apk`).
6. `app.sh` installs and starts the app on the phone; `gstart.sh` starts a timed, muted test run.

Measuring on the phone: `soak.py` (heat and frame rate over time), `pairs.py` (settings against
each other), `cost.py` (what each group of draws costs the GPU).

---

## Something wrong?

In the app, open **LEGO Marvel's Avengers → Report a problem**. Or use the [problem form](../../issues/new/choose) here. Reports on this page are only about LEGO Marvel's Avengers, so nothing gets mixed up with the other ports.

Please say which phone you have and what you did just before. Never attach game files.

---

## Support the project

The port is free and stays free, and supporting it unlocks nothing extra. If you'd like to help anyway:
[Patreon](https://www.patreon.com/c/KaikoClanworth) · [Ko-fi](https://ko-fi.com/kaikoclanworth) · [PayPal](https://www.paypal.com/donate/?hosted_button_id=MS4C2WC38N3W2)

---

## Credits

- **[KaikoClanworth](https://github.com/KaikoClanworth1)**: project lead, direction, design and testing.
- **[Claude Code](https://claude.com/claude-code)** (Anthropic's AI coding assistant) wrote the recompiler, runtime, renderer, app and docs.
- **[libadrenotools](https://github.com/bylaws/libadrenotools)** for loading exchangeable graphics drivers.
- **[Snapdragon Game Super Resolution](https://github.com/SnapdragonStudios/snapdragon-gsr)** by Qualcomm, the upscaler.
- **[JavaSteam](https://github.com/Longi94/JavaSteam)** for talking to Steam and **[Capstone](https://www.capstone-engine.org/)** for reading x64 code.
- **TT Games** and **Warner Bros. Interactive Entertainment** made and published the original game.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by The LEGO Group, Marvel, TT Games, Warner Bros. or Valve. *LEGO Marvel's Avengers*, its logo and all related names, characters and trademarks belong to their owners.

No game data or game code is in this repository, original or translated. The file in the [releases](../../releases) contains the game's program code, translated for Android and encrypted; it doesn't open or run without your own copy of the game. The logo and pictures above identify the game and show the port running. What they show belongs to the game's owners and is not licensed here.

The parts the port is built on keep their own licences: see `third_party/libadrenotools/LICENSE` and `render/sgsr1-LICENSE.txt`.
