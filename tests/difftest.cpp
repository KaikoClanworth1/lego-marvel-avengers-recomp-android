// PC: difftest <shard> <nshards> [answers.bin]   records the real CPU's results when a file is given.
// Phone: difftest answers.bin                   replays the same inputs through the ARM64 build and compares with that file.
// Runs each sampled instruction on the real CPU and through the recompiler's C++, then compares all state.
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <signal.h>
#include "../runtime/android/unaligned.h"
#define ExitProcess _exit
#include <unistd.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include "x64.h"
struct Test { void (*fn)(Ctx&, Fl&); const char* name; u32 rva; int len; u8 b[16]; int base, index, scale; s64 disp; int str; };
#include "tests.inc"
void rt_div0(Ctx& c) { c.fault = 1; }
void rt_icall(Ctx&, u64) {}
void rt_trap(Ctx&, u32, const char* w) { printf("trap %s\n", w); ExitProcess(2); }

static u64 rs = 0x9e3779b97f4a7c15; static u64 rnd64() { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs * 0x2545F4914F6CDD1D; }
static u64 rint_() { switch (rnd64() % 6) { case 0: return rnd64() % 5; case 1: return ~(rnd64() % 5); case 2: return 1ull << (rnd64() & 63); case 3: return (u64)(s64)(s32)rnd64(); default: return rnd64(); } }
static u32 rf() { f32 v; u32 u; switch (rnd64() % 10) { case 0: return 0; case 1: return 0x80000000; case 2: return 0x7fc00000; case 3: return 0x7f800000; case 4: return (u32)rnd64(); case 5: v = (f32)(s32)(rnd64() % 9) - 4.5f; break; default: v = (f32)((s64)(rnd64() % 2000001) - 1000000) / 777.0f; } memcpy(&u, &v, 4); return u; }
static X rx() { X x; if (rnd64() % 3 == 0) for (int i = 0; i < 2; i++) { f32 v; u32 u = rf(); memcpy(&v, &u, 4); x.d[i] = v * 1.1; } else for (int i = 0; i < 4; i++) x.u[i] = rf(); return x; }

struct St { u64 r[16]; u64 fl; u64 hsp; X x[16]; u64 save[8]; X sx[10]; };
#ifdef _WIN32
static u8* code; static St* st; static u8* p;
static void b1(int v) { *p++ = (u8)v; }
static void rip(void* t) { s32 d = (s32)((u8*)t - (p + 4)); memcpy(p, &d, 4); p += 4; }
static void gpr(int i, void* m, bool ld) { b1(i > 7 ? 0x4c : 0x48); b1(ld ? 0x8b : 0x89); b1(5 | (i & 7) << 3); rip(m); }
static void xm(int i, void* m, bool ld) { if (i > 7) b1(0x44); b1(0x0f); b1(ld ? 0x10 : 0x11); b1(5 | (i & 7) << 3); rip(m); }
static const int nv[] = {3, 5, 6, 7, 12, 13, 14, 15};
static void build(const Test& t) {
  p = code; for (int i = 0; i < 8; i++) gpr(nv[i], &st->save[i], false); for (int i = 0; i < 10; i++) xm(i + 6, &st->sx[i], false);
  for (int i = 0; i < 16; i++) xm(i, &st->x[i], true); b1(0xff); b1(0x35); rip(&st->fl); b1(0x9d); gpr(4, &st->hsp, false);
  for (int i = 0; i < 16; i++) gpr(i, &st->r[i], true); memcpy(p, t.b, t.len); p += t.len;
  for (int i = 0; i < 16; i++) gpr(i, &st->r[i], false); gpr(4, &st->hsp, true); b1(0x9c); b1(0x8f); b1(5); rip(&st->fl); b1(0xfc);
  for (int i = 0; i < 16; i++) xm(i, &st->x[i], false); for (int i = 0; i < 10; i++) xm(i + 6, &st->sx[i], true); for (int i = 0; i < 8; i++) gpr(nv[i], &st->save[i], true); b1(0xc3);
  FlushInstructionCache(GetCurrentProcess(), code, 4096);
}
#else
static St* st;
#endif
static bool feq(X a, X b) {       // equal bits, or both NaN when viewed as float or double lanes
  if (!memcmp(&a, &b, 16)) return true; bool f = true, d = true;
  for (int i = 0; i < 4; i++) f &= a.u[i] == b.u[i] || (a.f[i] != a.f[i] && b.f[i] != b.f[i]);
  for (int i = 0; i < 2; i++) d &= a.q[i] == b.q[i] || (a.d[i] != a.d[i] && b.d[i] != b.d[i]); return f || d;
}
// one recorded result: header, registers, then every 16-byte memory block the CPU changed
struct Rec { int ti, k, nb; u64 fl; u64 r[16]; X x[16]; }; struct Blk { int o; int pad[3]; X v; };
int main(int ac, char** av) {
#ifndef _WIN32
  FILE* in_ = fopen(av[1], "rb"); if (!in_) return 3; setvbuf(in_, 0, _IOFBF, 1 << 20); Rec rec{}; bool have = fread(&rec, sizeof rec, 1, in_) == 1; ac = 1; unalignedInstall();
#else
  FILE* out_ = ac > 3 ? fopen(av[3], "wb") : 0;
#endif
  int sh = ac > 2 ? atoi(av[1]) : 0, ns = ac > 2 ? atoi(av[2]) : 1; 
#ifdef _WIN32
  u8* mem = (u8*)VirtualAlloc((void*)0x200000000, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!mem) return 4; code = mem;
#else
  u8* mem = (u8*)mmap((void*)0x200000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0); if (mem == MAP_FAILED) return 4;
#endif
  st = (St*)(mem + 0x2000);
#ifdef _WIN32
  bool rec_ = out_ != 0;
#else
  bool rec_ = true;
#endif
  const int SZ = 0x2000; u8* buf = mem + 0x8000; static u8 init[SZ], mine[SZ]; int noans = 0, fails = 0, runs = 0, skipped = 0; std::map<std::string, int> bad; int nT = sizeof(T) / sizeof(*T);
  for (int ti = sh; ti < nT; ti += ns) {
    const Test& t = T[ti];
#ifdef _WIN32
    build(t);
#endif
    std::string nm = t.name; std::string mn = nm.substr(0, nm.find(' ')); if (mn == "lock" || mn.substr(0, 3) == "rep") { size_t a = nm.find(' ') + 1; mn = nm.substr(a, nm.find(' ', a) - a); }
    u32 mask = 0x8c5; bool shft = mn == "shl" || mn == "shr" || mn == "sar" || mn == "sal" || mn == "rol" || mn == "ror" || mn == "shld" || mn == "shrd";
    if (mn == "mul" || mn == "imul") mask = 0x801; else if (mn == "div" || mn == "idiv") mask = 0; else if (mn == "bt" || mn == "bts" || mn == "btr" || mn == "btc") mask = 1; else if (mn == "bsf" || mn == "bsr") mask = 0x40;
    if (shft) mask &= ~0x800u; bool failed = false;
    for (int k = 0; k < (rec_ ? 24 : 400) && !failed; k++) { rs = 0x9e3779b97f4a7c15 ^ ((u64)(ti + 1) * 0x9E3779B1u << 20) ^ ((u64)(k + 1) * 0xD6E8FEB8u); rnd64();
      Ctx c{}; Fl f{}; for (int i = 0; i < 16; i++) { c.r[i] = rint_(); c.x[i] = rx(); }
      for (int i = 0; i < SZ; i += 4) { u32 v = k & 1 ? rf() : (u32)rint_(); memcpy(init + i, &v, 4); }
      if (mn == "div" || mn == "idiv") { u64 hi = rnd64() % 3 ? 0 : rnd64() % 7; c.r[2] = mn == "idiv" && (s64)c.r[0] < 0 && !hi ? ~0ull : hi; }
      c.r[4] = (u64)buf + SZ / 2;
      if (t.str) { c.r[6] = (u64)buf + 0x800 + rnd64() % 64; c.r[7] = (u64)buf + 0x1400 + rnd64() % 64; c.r[1] = rnd64() % 20; if (k % 3 == 0) memset(init, 0, SZ); }
      if (mn == "maskmovdqu") c.r[7] = (u64)buf + 0x1000;
      if (t.base >= 0) { u64 want = (u64)buf + SZ / 2 + (rnd64() % 16) * 16; if (t.index >= 0 && t.index != t.base) { c.r[t.index] = rnd64() % 32; c.r[t.base] = want - t.disp - c.r[t.index] * t.scale; } else if (t.index == t.base) { u64 v = want - t.disp; c.r[t.base] = v / (t.scale + 1) & ~15ull; if ((v / (t.scale + 1)) & 15) c.r[t.base] = 0; if (!c.r[t.base]) { skipped++; break; } } else c.r[t.base] = want - t.disp; }
      u64 fl = 0x202 | (rnd64() & 0x8c5); f.cf = fl & 1; f.zf = fl >> 6 & 1; f.sf = fl >> 7 & 1; f.of = fl >> 11 & 1; f.pv = fl & 4 ? 0 : 1;
      memcpy(st->r, c.r, 128); memcpy(st->x, c.x, 256); st->fl = fl; Ctx in = c;
      memcpy(buf, init, SZ); t.fn(c, f); if (c.fault) continue; memcpy(mine, buf, SZ); memcpy(buf, init, SZ); 
#ifdef _WIN32
      ((void (*)())code)(); if (out_) { Rec w{ti, k, 0, st->fl}; memcpy(w.r, st->r, 128); memcpy(w.x, st->x, 256); static Blk bl[SZ / 16]; for (int i = 0; i < SZ; i += 16) if (memcmp(buf + i, init + i, 16)) { bl[w.nb].o = i; memcpy(&bl[w.nb++].v, buf + i, 16); } fwrite(&w, sizeof w, 1, out_); fwrite(bl, sizeof(Blk), w.nb, out_); }
#else
      while (have && (rec.ti < ti || (rec.ti == ti && rec.k < k))) { fseek(in_, (long)rec.nb * sizeof(Blk), SEEK_CUR); have = fread(&rec, sizeof rec, 1, in_) == 1; } if (!have || rec.ti != ti || rec.k != k) { noans++; continue; }
      memcpy(st->r, rec.r, 128); memcpy(st->x, rec.x, 256); st->fl = rec.fl; for (int i = 0; i < rec.nb; i++) { Blk b; fread(&b, sizeof b, 1, in_); memcpy(buf + b.o, &b.v, 16); } have = fread(&rec, sizeof rec, 1, in_) == 1;
#endif
      runs++;
      u64 mf = f.cf | (PF(f) ? 4 : 0) | f.zf << 6 | f.sf << 7 | f.of << 11; std::string why;
      for (int i = 0; i < 16; i++) { if (c.r[i] != st->r[i] && !((mn == "bsf" || mn == "bsr") && f.zf)) why += " r" + std::to_string(i); if (!feq(c.x[i], st->x[i])) why += " x" + std::to_string(i); }
      if (memcmp(mine, buf, SZ)) { bool ok = true; for (int i = 0; i < SZ; i += 16) { X a, b; memcpy(&a, mine + i, 16); memcpy(&b, buf + i, 16); ok &= feq(a, b); } if (!ok) why += " mem"; }
      if ((mf ^ st->fl) & mask) { char z[64]; snprintf(z, 64, " flags %llx/%llx", mf & mask, st->fl & mask); why += z; }
      if (!why.empty()) { failed = true; fails++; if (bad[mn]++ < 2) printf("FAIL %s @%x:%s\n", t.name, t.rva, why.c_str()); if (fails < 9) { printf("  bytes"); for (int i = 0; i < t.len; i++) printf(" %02x", t.b[i]); for (int i = 0; i < 16; i++) if (c.r[i] != st->r[i]) printf(" | r%d in %llx mine %llx cpu %llx", i, in.r[i], c.r[i], st->r[i]); puts(""); } }
    }
  }
  printf("shard %d: cases %d, comparisons %d, failing cases %d, unencodable %d, without PC answer %d\n", sh, (nT - sh + ns - 1) / ns, runs, fails, skipped, noans); return fails != 0;
}
