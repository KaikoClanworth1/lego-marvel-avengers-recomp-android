// Changes the picture size while the game runs, the way the game's own options menu does it: store the size, look up the display mode, apply it.
#pragma once
#include <atomic>
#include <string.h>
extern std::atomic<u64> g_wantSize;             // width << 32 | height asked for, 0 = nothing to do
extern u32 g_freeMode[2];                       // the one entry of the mode list whose size may be changed, for screens that match no usual size
/** Called on the game's main thread. guest(function, 4 arguments). 1 = applied, 0 = nothing to do, -1 = the game knows no such mode. */
template<class G> int liveSize(u64 img, G guest) {
  u64 want = g_wantSize.exchange(0); if (!want) return 0; u32 w = (u32)(want >> 32), h = (u32)want; { u32 three = 3; memcpy((void*)(img + 0x19bcd64), &three, 4); }   /* shape follows the size, see native.cpp */ u64 o = img + 0x2369d30; auto r32 = [](u64 a) { u32 v; memcpy(&v, (void*)a, 4); return v; }; auto w32 = [](u64 a, u32 v) { memcpy((void*)a, &v, 4); };
  u64 list; memcpy(&list, (void*)(o + 0xa8), 8); u32 n = r32(o + 0xa4); if (!list || !n || n > 500) return -1; if (w == r32(img + 0x19bcd48) && h == r32(img + 0x19bcd4c)) return 0;
  bool have = false; for (u32 i = 0; i < n; i++) have |= r32(list + i * 28) == w && r32(list + i * 28 + 4) == h; if (!have) for (u32 i = 0; i < n && !have; i++) if (r32(list + i * 28) == g_freeMode[0] && r32(list + i * 28 + 4) == g_freeMode[1]) { w32(list + i * 28, w); w32(list + i * 28 + 4, h); g_freeMode[0] = w; g_freeMode[1] = h; have = true; } if (!have) return -1;
  u32 was = r32(o + 0xc8); guest(img + 0x277050, o, w, h, r32(img + 0x19bcd50)); u32 k = r32(o + 0xc8); if (k >= n || r32(list + k * 28) != w || r32(list + k * 28 + 4) != h) { w32(o + 0xc8, was); return -1; }
  w32(img + 0x19bcd48, w); w32(img + 0x19bcd4c, h); guest(img + 0x274920, o, 1, 1, 1); return 1; }
