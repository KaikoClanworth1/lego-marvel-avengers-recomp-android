# How LEGO Marvel's Avengers runs natively on Android

This is a static recompilation of the Windows game into native ARM64 code, with a
native Vulkan renderer. There is no emulator, no Wine, no DXVK and no other
translation layer running on the phone.

Nothing of the game is in this project. Everything game-specific is produced from
your own Steam copy and stays in `build/`, which is for your own phone only.

Numbers in this document were measured on a Galaxy Z Fold7 (Snapdragon 8 Elite,
Adreno 830) on 25–26 December 2026.

---

## 1. The idea in one picture

```
 your Steam copy (LEGOMARVELAvengers_DX11.exe, x64 Windows)
        │
        ▼
 recomp/recomp.cpp      reads every instruction, writes C++        (on the PC)
        │                 75,731 functions · 4.35 million instructions
        ▼
 build/gen/*.cpp        109 files, 168 MB of generated C++
        │
        ▼
 Android NDK clang      -O2, ARM v8.4, tuned with a play profile
        │
        ▼
 liblar.so  =  game code  +  host (runtime/android)  +  renderer (render/)
        │
        ▼
 the app (app/src)      start page, Steam sign-in, saves, achievements, DLC
```

The game's data files (`GAME*.DAT`, `DLC*.DAT`) are used exactly as Steam
delivers them. Only the program itself is converted.

---

## 2. The recompiler

**File:** `recomp/recomp.cpp` (with `recomp/regs.h`)

### Finding the code
The recompiler opens the game's program file and follows every call and jump
from the known entry points. It took three rounds to find everything: 66,037
functions, then 9,663 more, then 31. It also resolved 473 jump tables (the way
compilers build `switch` statements).

### Turning instructions into C++
Each x64 instruction becomes one or a few lines of plain C++ that do the same
thing. The meaning of every instruction lives in one header, `runtime/x64.h`,
which compiles on both x64 and ARM64. The C++ compiler then optimises the
result like any other program.

Flags, 128-bit vector (SSE) registers, string instructions and locked
instructions all have their own exact definitions in that header. The game is
told it runs on a plain SSE2 processor, so it never takes a code path that was
not translated.

### Registers become local variables
A naive translation keeps all CPU registers in one shared structure, and every
instruction reads and writes memory. That is slow.

`regs.h` analyses the whole program at once. For every call and return it works
out which registers another function can really see. Everything else stays in
local variables, which the compiler puts into real ARM registers. This pass
removed 167,055 register saves and leaves about 2.3 values written and 1.4 read
back per call.

### Keeping x64's memory rules on ARM
x64 processors guarantee the order of memory accesses between threads. ARM does
not, and the game's own threading code relies on it.

- Shared integer accesses use ARM's ordered load and store instructions.
- The thread's own stack and vector accesses stay plain, because no other thread
  can see them.
- Ordered accesses that straddle a 16-byte boundary fault on ARM. A small signal
  handler (`runtime/android/unaligned.h`) finishes them. The 118 functions where
  this happened often, as counted on the phone, are listed in `recomp/split.txt`
  and get a variant that never faults.

### A handful of hand-written replacements
A few routines are swapped for native ones, found by how they start:

- memory copy and fill (`runtime/native.cpp`)
- a class-tree check and a `sprintf` that ran thousands of times per frame when
  a level starts
- a hardware survey for the publisher's statistics that stalled the frame
- the function that decides the 3D view's shape, so the picture fills
  non-16:9 screens

### Checking it
`tests/difftest.cpp` runs sampled instructions on a real x64 processor and
through the generated C++, on the PC and on the phone, and compares all
resulting state. The last phone run on file compared 73,829 values over 3,096
cases; 6 cases differed. The one visible in that log is the approximate
reciprocal instruction, whose results differ between processors by design.

---

## 3. The host: Windows without Windows

**Files:** `runtime/android/` (about 500 dense lines in total)

The game expects Windows. Instead of bringing Windows along, the host answers
the outside functions the game imports (292 in all; the 54 it never needs in
play have no handler), directly and natively:

| What the game asks for | What answers on the phone |
|---|---|
| Memory, threads, locks, time | `kernel.cpp`: Linux calls; locks are futexes inside the game's own structures |
| Files | `kernel.cpp`: the game sees `C:\game` (read only) and `C:\user` (saves) |
| Window, display modes | `user.cpp`: one full-screen surface |
| Controller (XInput) | `user.cpp`: up to four players, with rumble |
| Sound (XAudio2) | `audio.cpp`: mixed natively at 48 kHz, played through AAudio |
| Steam (saves, achievements, DLC) | `steamlocal.h`, `dlc.h`: a local folder; real Steam talk happens in the app |
| Direct3D 11 | `render/vkr.cpp`: see the next section |

A call from the game to any of these lands on a reserved address. The host
reads the arguments straight out of the game's registers and does the work. No
Windows code is involved.

---

## 4. The renderer: Direct3D 11 calls answered in Vulkan 1.1

**Files:** `render/vkr.cpp`, `render/dxbc.cpp`

This is where most of the speed comes from. It is not a general Direct3D
translator. It implements what this game uses and is tuned for phone GPUs.

### Shaders
`dxbc.cpp` converts the game's own compiled shaders (2,103 of them so far) to
SPIR-V when the game creates them. The result is cached on the phone, and a
list of the pipelines the game needs is built ahead so they do not hitch
mid-play.

### Built for tile-based GPUs
Phone GPUs draw a frame tile by tile and pay for every full-screen picture they
load or store. The renderer avoids that wherever the result is identical:

- **No pointless loads.** If the first draw of a pass covers everything, the old
  picture is not loaded.
- **No pointless stores.** Depth that is only read is not written back; depth
  that is not touched is not loaded at all.
- **Small passes stay small.** When the game paints a small picture in a corner
  of a big one, only that corner is processed.
- **Depth copies on demand.** The game copies the depth picture every frame; the
  copy is put off until something actually reads it.
- **Compressed textures.** Formats the GPU cannot read are unpacked once
  (`bcdec.h`).

### Leaving out what cannot be seen
After the world is drawn, the GPU writes down the farthest depth of every 16x16
block. Two or three frames later the CPU uses that to skip draws that are
outside the view or hidden behind other things. In the city this leaves out
about a quarter of the draws and saved 6.6% (± 2.4%) of GPU work.

### Options that trade a little detail for power
- **Surface detail:** the world's surfaces can be coloured once per 2 or 4
  pixels while edges and depth stay exact.
- **Coarse lighting:** light and shadow worked out for every second pixel
  (about 9% less GPU work).
- **Upscaler:** Qualcomm's Snapdragon GSR 1 (BSD licence) enlarges a smaller
  picture to the full screen in one small pass.

### Displays and text at full size
When the world is drawn below the screen's resolution, the game's last step of each frame (copying the finished picture, then painting hearts, counters, the map ring and all text) is redirected. The copy becomes the upscale into a full-size picture, and everything painted after it lands there with positions stretched, so the HUD and text use every pixel of the screen. The world's depth is carried over as well, because some of those draws are hidden by the world. Checked on the PC only so far.

### Exchangeable driver
The renderer calls Vulkan through its own table of 91 functions (`render/vkfn.h`), filled from whichever Vulkan library it is given. On the phone a driver package the owner has added in Settings can be loaded in place of the phone's own, using libadrenotools (BSD 2-Clause, in `third_party/`). A driver that fails to show pictures is switched off at the next start. Not yet tried on a phone.

### Getting the picture on screen
A separate thread hands finished frames to Android, because that call alone can
take 10 ms. Both display layers (game and on-screen controls) are combined by
the display hardware, not the GPU.

---

## 5. Processor tuning

- **Profile-guided build.** A special PC build records which paths the game
  takes while playing in the city. The phone build is laid out for those paths.
- **Right cores.** In heavy scenes the two busiest threads are kept on the
  phone's fastest cores; in menus and small levels they are released.
- **Speed hints.** Android is told how long each frame took and how long it may
  take, so it picks the lowest processor speed that still makes 60 fps.

In the city the game uses about 1.4 of 8 cores, with the fast cores averaging
around 1.3 GHz of their 4.5 GHz. The profile is flat: no single function stands
out.

---

## 6. Heat control

Measured on the Fold7, the limit is heat, not speed.

| Setting, 60 fps in the city | GPU work per frame | What happened |
|---|---|---|
| 2520x1080, all effects | about 10 M cycles | past 45 °C in about 7 minutes, then throttled to 44 fps |
| 1680x720 + upscaler, all effects | 5.4 M | 60 fps, about 43 °C |
| 1680x720 + upscaler, "Cool 60" effects | 3.6 M | — |
| 1260x540 + upscaler, "Cool 60" effects | about 3.0 M | 60 fps for 25 minutes, 43.0 °C at most |

The app's heat control (in `app/src/Main.java`) keeps 60 fps and adapts the
picture instead:

1. From about 3 °C below its target it starts trimming, in proportion to the
   temperature, because the phone reacts minutes late.
2. First step: coarse lighting. Further steps: 13% less picture height each,
   down to 540 lines, with the upscaler filling the screen.
3. Only close to the phone's "seriously hot" mark (45 °C) does it go to 40 and
   then 30 fps.
4. Everything is given back as the phone cools.

The "Cool 60" preset turns off corner shading, depth of field, motion blur,
reflections and temporal anti-aliasing, and lowers shadows one notch. Lowering
shadows alone saved 17% with almost no visible change; lower shader quality and
lens effects saved nothing, so they stay on.

---

## 7. The app around the game

**Files:** `app/src/*.java`

- **Steam sign-in** with account name, password and Steam Guard, or a QR code.
  The password is sent only to Steam and never saved; the login token is kept
  encrypted with a key that stays in the phone's secure key store.
- **Game and DLC download** from Steam's own servers with your account, exactly
  the version the conversion was made from. It resumes after interruptions and
  checks every file.
- **Saves:** compared with Steam Cloud; newer ones are fetched, nothing is
  uploaded without a tap.
- **Achievements:** unlocked locally with a Steam-style pop-up. Sending them to
  Steam is still switched off.
- **Settings:** the game's own graphics options, resolution, presets, on-screen
  controls, controllers, memory protection.

---

## 8. Safety rules the project follows

- Test runs on the PC are hidden, muted, and cannot write outside their own
  folder. Each run checks that the real game folder is untouched.
- Steam itself is never loaded during tests, so no "now playing" notices go out.
- Timed tests on the phone play with a copy of the saves. The 26 real save
  files are compared against a reference list after every session.

---

## 9. What is not done yet

- **Recompiling on the phone.** The conversion still runs on the PC. The app
  cannot yet turn a freshly downloaded game into code by itself.
- **Native 1080p at 60 fps for long sessions.** The phone cannot shed that much
  heat; the heat control lowers the internal resolution instead.
- **49 jumps through registers** that the recompiler could not resolve, and C++
  exceptions inside the game, are not handled.
- **Sending achievements to Steam** and a **real save upload** are untested.
- **DLC:** the files load and the game sees the packs, but no DLC level or
  character has been played yet.
- **Not tested:** a real controller (only virtual ones), folding the phone
  mid-game, battery drain while unplugged.

---

## 10. Rebuilding from scratch

| Step | Script |
|---|---|
| Translate the game to C++ | `recompile.sh` |
| Compile the C++ for the phone | `build.sh arm` |
| Build the host, renderer and app | `linkarm.sh app` → `build/lar.apk` |
| Same for the hidden PC test build | `build.sh`, then `pc.sh` |
| Instruction tests | `tests/difftest.cpp` |
| Download test against a pretend Steam server | `dltest.sh small` |
