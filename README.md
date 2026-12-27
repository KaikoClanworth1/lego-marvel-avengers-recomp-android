# Lego Marvel Avengers for Android (static recompilation)

Tools that turn your own Steam copy of LEGO Marvel's Avengers into a native Android app: no emulation, native Vulkan.

This repository holds only the tools and the app's own code. It contains nothing from the game: the converted code, shaders, icon and the finished app are produced in `build/` from your own game files and are never committed.

How it works, with measurements: [HOW-IT-WORKS.md](HOW-IT-WORKS.md).

- `recomp/`: the recompiler (x64 Windows program to C++)
- `runtime/`: the stand-in for Windows, for PC tests (`win/`) and Android (`android/`)
- `render/`: the Vulkan 1.1 renderer and the shader converter
- `app/`: the Android app (Steam sign-in, download, DLC, settings, achievements)
- `third_party/libadrenotools/`: driver loader (BSD 2-Clause)
- `render/sgsr1.*`: Snapdragon Game Super Resolution 1 (see `render/sgsr1-LICENSE.txt`)
