# Lego Marvel Avengers Recomp: Android app, runtime and build scripts

Tools and runtime for running one's own Steam copy of LEGO Marvel's Avengers natively on an ARM64
Android phone by static recompilation: `LEGOMARVELAvengers_DX11.exe` is translated to C++ by the
recompiler in `recomp/`, compiled for ARM64, and linked against a runtime that provides the Windows
functions the game calls. The game's Direct3D 11 calls are drawn by a native Vulkan 1.1 renderer;
there is no emulator and no translation layer.

This repository holds only hand-written code. It contains no game files and nothing generated from
them; see "Not in this repository" below. How it all works, with measurements, is in
[HOW-IT-WORKS.md](HOW-IT-WORKS.md).

## Layout

| Folder | What it is |
| --- | --- |
| `recomp/` | The recompiler (`recomp.cpp`): x64 Windows program to C++, with the register and flag model (`regs.h`) and a list of function addresses that get special treatment for unaligned memory access (`split.txt`) |
| `runtime/` | The CPU-state header the generated C++ is compiled against (`x64.h`), Steam and DLC answers (`steamlocal.h`, `dlc.h`), live settings (`live.h`) |
| `runtime/win/` | The Windows test host (`boot.cpp`): runs the recompiled game hidden and muted on the PC |
| `runtime/android/` | The Android host: Windows functions (`kernel.cpp`, `user.cpp`), sound (`audio.cpp`), start-up and driver loading (`host.cpp`), the link to the app (`jni.cpp`), a command-line runner (`main.cpp`) |
| `render/` | The Vulkan 1.1 renderer (`vkr.cpp`, function table `vkfn.h`), the shader converter DXBC to SPIR-V (`dxbc.cpp`), own shaders (`far.hlsl`, `huddepth.frag`), Qualcomm's upscaler (`sgsr1.*`, licence in `sgsr1-LICENSE.txt`), texture decoding (`bcdec.h`, third party) |
| `app/` | The Android app `dev.recomp.lar`: Steam sign-in (`Steam.java`, `Vault.java`, `Qr.java`), game and DLC download (`GameDownload.java`, `DownloadService.java`), settings (`Home.java`, `Options.java`), the game screen with controls, heat control and achievement pop-up (`Main.java`), achievements, saves, profile and drivers |
| `tests/` | Instruction-level difference test (`difftest.cpp`), shader converter test (`test_dxbc.cpp`), Steam sign-in and download tests against a pretend server |
| `third_party/libadrenotools/` | Loader for exchangeable graphics drivers (BSD 2-Clause, licences inside) |
| `*.sh`, `*.py` | Build, install, test and measuring scripts. Each script's header comment gives its exact usage |

## Not in this repository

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

## Build order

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
