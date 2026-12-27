// Unpacks BC1-5 and BC7 blocks for GPUs that cannot read them (most Mali and older phones). Output: RGBA8, or R8 / RG8 for BC4 / BC5.
#pragma once
#include <cstdint>
#include <cstring>
namespace bcdec {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
static inline void color(const u8* b, u8* o, bool bc1) {   // o: 16 RGBA pixels
  u32 c0 = b[0] | b[1] << 8, c1 = b[2] | b[3] << 8, ix; memcpy(&ix, b + 4, 4); u8 p[4][4];
  auto un = [](u32 c, u8* q) { u32 r = c >> 11, g = c >> 5 & 63, l = c & 31; q[0] = r << 3 | r >> 2; q[1] = g << 2 | g >> 4; q[2] = l << 3 | l >> 2; q[3] = 255; }; un(c0, p[0]); un(c1, p[1]);
  for (int i = 0; i < 4; i++) if (!bc1 || c0 > c1) { p[2][i] = (2 * p[0][i] + p[1][i] + 1) / 3; p[3][i] = (p[0][i] + 2 * p[1][i] + 1) / 3; } else { p[2][i] = (p[0][i] + p[1][i]) / 2; p[3][i] = 0; }
  p[2][3] = 255; p[3][3] = !bc1 || c0 > c1 ? 255 : 0; for (int i = 0; i < 16; i++, ix >>= 2) memcpy(o + 4 * i, p[ix & 3], 4); }
static inline void ramp(const u8* b, u8* o, int step) {    // one 8-byte single-channel block
  u32 a = b[0], c = b[1]; u8 p[8] = {(u8)a, (u8)c}; if (a > c) for (u32 i = 1; i < 7; i++) p[i + 1] = ((7 - i) * a + i * c + 3) / 7; else { for (u32 i = 1; i < 5; i++) p[i + 1] = ((5 - i) * a + i * c + 2) / 5; p[6] = 0; p[7] = 255; }
  u64 x = 0; memcpy(&x, b + 2, 6); for (int i = 0; i < 16; i++, x >>= 3) o[i * step] = p[x & 7]; }

static const u16 P2[64] = {0xCCCC,0x8888,0xEEEE,0xECC8,0xC880,0xFEEC,0xFEC8,0xEC80,0xC800,0xFFEC,0xFE80,0xE800,0xFFE8,0xFF00,0xFFF0,0xF000,0xF710,0x008E,0x7100,0x08CE,0x008C,0x7310,0x3100,0x8CCE,0x088C,0x3110,0x6666,0x366C,0x17E8,0x0FF0,0x718E,0x399C,
  0xAAAA,0xF0F0,0x5A5A,0x33CC,0x3C3C,0x55AA,0x9696,0xA55A,0x73CE,0x13C8,0x324C,0x3BDC,0x6996,0xC33C,0x9966,0x0660,0x0272,0x04E4,0x4E40,0x2720,0xC936,0x936C,0x39C6,0x639C,0x9336,0x9CC6,0x817E,0xE718,0xCCF0,0x0FCC,0x7744,0xEE22};
static const u32 P3[64] = {0xaa685050,0x6a5a5040,0x5a5a4200,0x5450a0a8,0xa5a50000,0xa0a05050,0x5555a0a0,0x5a5a5050,0xaa550000,0xaa555500,0xaaaa5500,0x90909090,0x94949494,0xa4a4a4a4,0xa9a59450,0x2a0a4250,0xa5945040,0x0a425054,0xa5a5a500,0x55a0a0a0,0xa8a85454,0x6a6a4040,0xa4a45000,0x1a1a0500,0x0050a4a4,0xaaa59090,0x14696914,0x69691400,0xa08585a0,0xaa821414,0x50a4a450,0x6a5a0200,
  0xa9a58000,0x5090a0a8,0xa8a09050,0x24242424,0x00aa5500,0x24924924,0x24499224,0x50a50a50,0x500aa550,0xaaaa4444,0x66660000,0xa5a0a5a0,0x50a050a0,0x69286928,0x44aaaa44,0x66666600,0xaa444444,0x54a854a8,0x95809580,0x96969600,0xa85454a8,0x80959580,0xaa141414,0x96960000,0xaaaa1414,0xa05050a0,0xa0a5a5a0,0x96000000,0x40804080,0xa9a8a9a8,0xaaaaaa44,0x2a4a5254};
static const u8 A2[64] = {15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,2,8,2,2,8,8,15,2,8,2,2,8,8,2,2,15,15,6,8,2,8,15,15,2,8,2,2,2,15,15,6,6,2,6,8,15,15,2,2,15,15,15,15,15,2,2,15};
static const u8 A3a[64] = {3,3,15,15,8,3,15,15,8,8,6,6,6,5,3,3,3,3,8,15,3,3,6,10,5,8,8,6,8,5,15,15,8,15,3,5,6,10,8,15,15,3,15,5,15,15,15,15,3,15,5,5,5,8,5,10,5,10,8,13,15,12,3,3};
static const u8 A3b[64] = {15,8,8,3,15,15,3,8,15,15,15,15,15,15,15,8,15,8,15,3,15,8,15,8,3,15,6,10,15,15,10,8,15,3,15,10,10,8,9,10,6,15,8,15,3,6,6,8,15,3,15,15,15,15,15,15,15,15,15,15,3,15,15,8};
static const u8 W2[] = {0,21,43,64}, W3[] = {0,9,18,27,37,46,55,64}, W4[] = {0,4,9,13,17,21,26,30,34,38,43,47,51,55,60,64};
static inline void bc7(const u8* b, u8* o) {
  static const u8 M[8][10] = {{3,4,0,0,4,0,1,0,3,0},{2,6,0,0,6,0,0,1,3,0},{3,6,0,0,5,0,0,0,2,0},{2,6,0,0,7,0,1,0,2,0},{1,0,2,1,5,6,0,0,2,3},{1,0,2,0,7,8,0,0,2,2},{1,0,0,0,7,7,1,0,4,0},{2,6,0,0,5,5,1,0,2,0}};   // subsets, partition, rotation, index select, colour, alpha, p per endpoint, p shared, index bits, second index bits
  int m = 0; while (m < 8 && !(b[0] >> m & 1)) m++; if (m == 8) { memset(o, 0, 64); return; } u64 lo, hi; memcpy(&lo, b, 8); memcpy(&hi, b + 8, 8); int pos = m + 1;
  auto get = [&](int n) -> u32 { if (!n) return 0; u64 v = pos >= 64 ? hi >> (pos - 64) : pos ? lo >> pos | hi << (64 - pos) : lo; pos += n; return (u32)(v & ((1u << n) - 1)); };
  const u8* k = M[m]; int ns = k[0]; u32 part = get(k[1]), rot = get(k[2]), sel = get(k[3]); int e[6][4]; for (int c = 0; c < 3; c++) for (int i = 0; i < 2 * ns; i++) e[i][c] = get(k[4]); for (int i = 0; i < 2 * ns; i++) e[i][3] = k[5] ? get(k[5]) : 255;
  int cb = k[4], ab = k[5]; if (k[6] || k[7]) { u32 p[6]; if (k[6]) for (int i = 0; i < 2 * ns; i++) p[i] = get(1); else for (int i = 0; i < ns; i++) p[2 * i] = p[2 * i + 1] = get(1); for (int i = 0; i < 2 * ns; i++) { for (int c = 0; c < 3; c++) e[i][c] = e[i][c] << 1 | p[i]; if (ab) e[i][3] = e[i][3] << 1 | p[i]; } cb++; if (ab) ab++; }
  for (int i = 0; i < 2 * ns; i++) { for (int c = 0; c < 3; c++) { int v = e[i][c] << (8 - cb); e[i][c] = v | v >> cb; } if (ab) { int v = e[i][3] << (8 - ab); e[i][3] = v | v >> ab; } }
  u8 ix[16], iy[16], sb[16]; for (int i = 0; i < 16; i++) { sb[i] = ns == 1 ? 0 : ns == 2 ? P2[part] >> i & 1 : P3[part] >> 2 * i & 3; bool an = i == 0 || (ns == 2 && i == A2[part]) || (ns == 3 && (i == A3a[part] || i == A3b[part])); ix[i] = get(k[8] - an); } if (k[9]) for (int i = 0; i < 16; i++) iy[i] = get(k[9] - (i == 0));
  auto wt = [](int n) { return n == 2 ? W2 : n == 3 ? W3 : W4; }; const u8 *wa = wt(k[8]), *wb = k[9] ? wt(k[9]) : wa;
  for (int i = 0; i < 16; i++) { int *p = e[2 * sb[i]], *q = e[2 * sb[i] + 1]; int wc = wa[ix[i]], wl = k[9] ? wb[iy[i]] : wc; if (sel) { int t = wc; wc = wl; wl = t; } u8* d = o + 4 * i; for (int c = 0; c < 3; c++) d[c] = ((64 - wc) * p[c] + wc * q[c] + 32) >> 6; d[3] = ((64 - wl) * p[3] + wl * q[3] + 32) >> 6; if (rot) { u8 t = d[3]; d[3] = d[rot - 1]; d[rot - 1] = t; } } }

// kind: 1-5 or 7. Decodes a w*h image; out rows are w * (kind 4: 1, kind 5: 2, otherwise 4) bytes, tightly packed
static inline u32 bpp(int kind) { return kind == 4 ? 1 : kind == 5 ? 2 : 4; }
static void image(int kind, const u8* in, u32 rowPitch, u32 w, u32 h, u8* out) { u32 bs = kind == 1 || kind == 4 ? 8 : 16, n = bpp(kind);
  for (u32 y = 0; y < h; y += 4) for (u32 x = 0; x < w; x += 4) { const u8* b = in + (size_t)(y / 4) * rowPitch + x / 4 * bs; u8 t[64];
    switch (kind) { case 1: color(b, t, true); break; case 2: color(b + 8, t, false); for (int i = 0; i < 16; i++) { int a = b[i / 2] >> (i & 1) * 4 & 15; t[4 * i + 3] = a * 17; } break; case 3: color(b + 8, t, false); ramp(b, t + 3, 4); break; case 4: ramp(b, t, 1); break; case 5: ramp(b, t, 2); ramp(b + 8, t + 1, 2); break; default: bc7(b, t); }
    u32 cw = w - x < 4 ? w - x : 4, ch = h - y < 4 ? h - y : 4; for (u32 j = 0; j < ch; j++) memcpy(out + ((size_t)(y + j) * w + x) * n, t + j * 4 * n, cw * n); } }
}
