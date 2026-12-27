// Semantics of the x64 subset used by recompiled code. Portable C++ (x64 and ARM64).
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#define HOST_X64 1
#endif
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef float f32; typedef double f64;
#define AI static inline __attribute__((always_inline))
#define IMG 0x140000000ull

union alignas(16) X { f32 f[4]; f64 d[2]; u32 u[4]; s32 s[4]; u64 q[2]; s64 sq[2]; u8 b[16]; s8 sb[16]; u16 w[8]; s16 sw[8]; };
struct Ctx {
  u64 r[16];            // rax rcx rdx rbx rsp rbp rsi rdi r8..r15
  X x[16];
  u64 gs;               // guest TEB
  u32 mxcsr;
  u32 fault;            // set by div helpers when the CPU would raise #DE
  u64 ic;               // target of an indirect tail jump
};
struct Fl { u8 cf, zf, sf, of, pv, df; };   // pv: byte whose parity gives PF
typedef void (*Fn)(Ctx&);

void rt_icall(Ctx& c, u64 target);          // indirect call, guest or host address
void rt_ijmp(Ctx& c);                       // indirect tail jump to c.ic
[[noreturn]] void rt_trap(Ctx& c, u32 rva, const char* what);
void rt_div0(Ctx& c);
// A recompiled function's own copy of the registers it uses. The compiler turns these into real CPU registers; the shared
// Ctx is only touched for values that another function really needs (worked out by the recompiler).
struct Rg { u64 r[16]; X x[16]; u64 gs; };
static inline __attribute__((always_inline)) void rt_div0(Rg&) { extern void rt_div0x(); rt_div0x(); }
#define I(n) c.r[n]=C.r[n];
#define O(n) C.r[n]=c.r[n];
#define XI(n) c.x[n]=C.x[n];
#define XO(n) C.x[n]=c.x[n];

// ---- memory. volatile keeps x64 access order and stops spin loops being hoisted.
template<class T> struct __attribute__((packed, may_alias)) UA { T v; };
template<class T> AI T L(u64 a) { return ((const volatile UA<T>*)a)->v; }
template<class T> AI void S(u64 a, T v) { ((volatile UA<T>*)a)->v = v; }
typedef u64 V2 __attribute__((vector_size(16), aligned(1), may_alias));
template<> inline __attribute__((always_inline)) X L<X>(u64 a) { V2 v = *(const volatile V2*)a; X r; memcpy(&r, &v, 16); return r; }
template<> inline __attribute__((always_inline)) void S<X>(u64 a, X x) { V2 v; memcpy(&v, &x, 16); *(volatile V2*)a = v; }

#ifdef HOST_X64
#define LK L
#define SK S
#define LU L
#define SU S
#else
// ARM reorders memory freely, x64 does not. Shared integer accesses use load-acquire/store-release, which restores what the
// game's own threading code relies on. Stack (LK/SK) and vector accesses stay plain. Accesses that straddle 16 bytes fault
// in these instructions and are finished by the host's SIGBUS handler.
template<class T> AI T LK(u64 a) { return ((const UA<T>*)a)->v; }
template<class T> AI void SK(u64 a, T v) { ((UA<T>*)a)->v = v; }
#define ORD(T) template<> inline __attribute__((always_inline)) T L<T>(u64 a) { return __atomic_load_n((const T*)a, __ATOMIC_ACQUIRE); } \
  template<> inline __attribute__((always_inline)) void S<T>(u64 a, T v) { __atomic_store_n((T*)a, v, __ATOMIC_RELEASE); }
// The same guarantees from a plain access plus a barrier: slower alone, but it never faults. Used for functions that often straddle
// 16 bytes, and everywhere on chips before ARM 8.4 (build with OLDARM=1), where any unaligned ordered access would fault.
template<class T> AI T LU(u64 a) { T v = ((const volatile UA<T>*)a)->v; __atomic_thread_fence(__ATOMIC_ACQUIRE); return v; }
template<class T> AI void SU(u64 a, T v) { __atomic_thread_fence(__ATOMIC_RELEASE); ((volatile UA<T>*)a)->v = v; }
#ifdef OLDARM
#undef ORD
#define ORD(T) template<> inline __attribute__((always_inline)) T L<T>(u64 a) { return LU<T>(a); } template<> inline __attribute__((always_inline)) void S<T>(u64 a, T v) { SU<T>(a, v); }
#endif
ORD(u8) ORD(u16) ORD(u32) ORD(u64)
#endif

template<int N> struct UT; template<> struct UT<1>{typedef u8 t;}; template<> struct UT<2>{typedef u16 t;};
template<> struct UT<4>{typedef u32 t;}; template<> struct UT<8>{typedef u64 t;};
template<class T> struct ST; template<> struct ST<u8>{typedef s8 t; typedef u16 w; typedef s16 sw;}; template<> struct ST<u16>{typedef s16 t; typedef u32 w; typedef s32 sw;};
template<> struct ST<u32>{typedef s32 t; typedef u64 w; typedef s64 sw;}; template<> struct ST<u64>{typedef s64 t; typedef unsigned __int128 w; typedef __int128 sw;};

AI void w8(u64& r, u8 v) { r = (r & ~0xffull) | v; }
AI void w8h(u64& r, u8 v) { r = (r & ~0xff00ull) | ((u64)v << 8); }
AI void w16(u64& r, u16 v) { r = (r & ~0xffffull) | v; }
template<class C> AI void push(C& c, u64 v) { c.r[4] -= 8; SK<u64>(c.r[4], v); }
template<class C> AI u64 pop(C& c) { u64 v = LK<u64>(c.r[4]); c.r[4] += 8; return v; }

// ---- flags
#define NB (sizeof(T) * 8)
template<class T> AI void szp(Fl& f, T r) { f.zf = r == 0; f.sf = (u8)(r >> (NB - 1)); f.pv = (u8)r; }
AI bool PF(const Fl& f) { return !(__builtin_popcount(f.pv) & 1); }
template<class T> AI T fadd_(Fl& f, T a, T b) { T r = a + b; f.cf = r < a; f.of = (u8)(((a ^ r) & (b ^ r)) >> (NB - 1)); szp(f, r); return r; }
template<class T> AI T fsub_(Fl& f, T a, T b) { T r = a - b; f.cf = a < b; f.of = (u8)((T)((a ^ b) & (a ^ r)) >> (NB - 1)); szp(f, r); return r; }
template<class T> AI T fadc(Fl& f, T a, T b) { u8 ci = f.cf; T r = a + b + ci; f.cf = r < a || (ci && r == a); f.of = (u8)((T)((a ^ r) & (b ^ r)) >> (NB - 1)); szp(f, r); return r; }
template<class T> AI T fsbb(Fl& f, T a, T b) { u8 ci = f.cf; T r = a - b - ci; f.cf = a < b || (ci && a == b); f.of = (u8)((T)((a ^ b) & (a ^ r)) >> (NB - 1)); szp(f, r); return r; }
template<class T> AI T flog(Fl& f, T r) { f.cf = f.of = 0; szp(f, r); return r; }
template<class T> AI T finc(Fl& f, T a) { u8 k = f.cf; T r = fadd_<T>(f, a, 1); f.cf = k; return r; }
template<class T> AI T fdec(Fl& f, T a) { u8 k = f.cf; T r = fsub_<T>(f, a, 1); f.cf = k; return r; }
template<class T> AI T fneg(Fl& f, T a) { return fsub_<T>(f, 0, a); }
template<class T> AI T fshl(Fl& f, T a, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; u64 w = n > NB ? 0 : (u64)a << (n - 1); T p = (T)w; f.cf = (p >> (NB - 1)) & 1; T r = (T)(p << 1); f.of = ((r >> (NB - 1)) & 1) ^ f.cf; szp(f, r); return r; }
template<class T> AI T fshr(Fl& f, T a, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; u64 p = (u64)a >> (n - 1); f.cf = p & 1; f.of = (a >> (NB - 1)) & 1; T r = (T)(p >> 1); szp(f, r); return r; }
template<class T> AI T fsar(Fl& f, T a, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; s64 p = (s64)(typename ST<T>::t)a >> (n - 1); f.cf = p & 1; f.of = 0; T r = (T)(p >> 1); szp(f, r); return r; }
template<class T> AI T frol(Fl& f, T a, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; u8 k = n & (NB - 1); T r = k ? (T)((a << k) | (a >> (NB - k))) : a; f.cf = r & 1; f.of = ((r >> (NB - 1)) & 1) ^ f.cf; return r; }
template<class T> AI T fror(Fl& f, T a, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; u8 k = n & (NB - 1); T r = k ? (T)((a >> k) | (a << (NB - k))) : a; f.cf = (r >> (NB - 1)) & 1; f.of = f.cf ^ ((r >> (NB - 2)) & 1); return r; }
template<class T> AI T fshld(Fl& f, T a, T b, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; T r = (T)((a << n) | (b >> (NB - n))); f.cf = (a >> (NB - n)) & 1; f.of = ((r ^ a) >> (NB - 1)) & 1; szp(f, r); return r; }
template<class T> AI T fshrd(Fl& f, T a, T b, u8 n) { n &= NB == 64 ? 63 : 31; if (!n) return a; T r = (T)((a >> n) | (b << (NB - n))); f.cf = (a >> (n - 1)) & 1; f.of = ((r ^ a) >> (NB - 1)) & 1; szp(f, r); return r; }
template<class T> AI T fimul(Fl& f, T a, T b) { typedef typename ST<T>::sw W; typedef typename ST<T>::t I; W p = (W)(I)a * (W)(I)b; T r = (T)p; f.cf = f.of = p != (W)(I)r; szp(f, r); return r; }
// one-operand multiply and divide
template<class T, class C> AI void setlohi(C& c, T lo, T hi) {
  if constexpr (sizeof(T) == 1) w16(c.r[0], (u16)(lo | (hi << 8))); else if constexpr (sizeof(T) == 2) { w16(c.r[0], lo); w16(c.r[2], hi); } else { c.r[0] = lo; c.r[2] = hi; } }
template<class T, class C> AI void mul1(C& c, Fl& f, T b) { typedef typename ST<T>::w W; W p = (W)(T)c.r[0] * (W)b; T hi = (T)(p >> NB); setlohi<T>(c, (T)p, hi); f.cf = f.of = hi != 0; }
template<class T, class C> AI void imul1(C& c, Fl& f, T b) { typedef typename ST<T>::sw W; typedef typename ST<T>::t I; W p = (W)(I)(T)c.r[0] * (W)(I)b; setlohi<T>(c, (T)p, (T)(p >> NB)); f.cf = f.of = p != (W)(I)(T)p; }
template<class T, class C> AI typename ST<T>::w dividend(C& c) { typedef typename ST<T>::w W; if constexpr (sizeof(T) == 1) return (W)c.r[0]; else return ((W)(T)c.r[2] << NB) | (T)c.r[0]; }
template<class T, class C> AI void div1(C& c, T b) { typedef typename ST<T>::w W; W n = dividend<T>(c); if (!b) return rt_div0(c);
  if ((n >> NB) == 0) { T a = (T)n; setlohi<T>(c, a / b, a % b); return; }
  W q = n / b; if (q >> NB) return rt_div0(c); setlohi<T>(c, (T)q, (T)(n % b)); }
template<class T, class C> AI void idiv1(C& c, T b) { typedef typename ST<T>::sw W; typedef typename ST<T>::t I; W n = (W)dividend<T>(c); if (!b) return rt_div0(c);
  if (n == (W)(I)(T)n && (I)b != -1) { I a = (I)(T)n; setlohi<T>(c, (T)(a / (I)b), (T)(a % (I)b)); return; }
  if ((I)b == -1) { W q = (W)(0 - (typename ST<T>::w)n); if (q != (W)(I)(T)q) return rt_div0(c); setlohi<T>(c, (T)q, 0); return; }
  W q = n / (I)b; if (q != (W)(I)(T)q) return rt_div0(c); setlohi<T>(c, (T)q, (T)(n % (I)b)); }
template<class T> AI T bsf_(Fl& f, T old, T a) { f.zf = a == 0; return a ? (T)__builtin_ctzll(a) : old; }
template<class T> AI T bsr_(Fl& f, T old, T a) { f.zf = a == 0; return a ? (T)(63 - __builtin_clzll((u64)a)) : old; }

// ---- locked operations
template<class T> AI T a_xadd(u64 a, T v) { return __atomic_fetch_add((T*)a, v, __ATOMIC_SEQ_CST); }
template<class T> AI T a_xchg(u64 a, T v) { return __atomic_exchange_n((T*)a, v, __ATOMIC_SEQ_CST); }
template<class T> AI T a_and(u64 a, T v) { return __atomic_fetch_and((T*)a, v, __ATOMIC_SEQ_CST); }
template<class T> AI T a_or(u64 a, T v) { return __atomic_fetch_or((T*)a, v, __ATOMIC_SEQ_CST); }
template<class T> AI T a_xor(u64 a, T v) { return __atomic_fetch_xor((T*)a, v, __ATOMIC_SEQ_CST); }
template<class T> AI T a_cas(u64 a, T expect, T v) { __atomic_compare_exchange_n((T*)a, &expect, v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return expect; }

// ---- string operations. k: 0 none, 1 rep/repe, 2 repne
template<class T, class C> AI void movs(C& c, Fl& f, int k) { s64 d = f.df ? -(s64)sizeof(T) : (s64)sizeof(T); u64 n = k ? c.r[1] : 1; while (n) { S<T>(c.r[7], L<T>(c.r[6])); c.r[6] += d; c.r[7] += d; n--; } if (k) c.r[1] = 0; }
template<class T, class C> AI void stos(C& c, Fl& f, int k) { s64 d = f.df ? -(s64)sizeof(T) : (s64)sizeof(T); u64 n = k ? c.r[1] : 1; while (n) { S<T>(c.r[7], (T)c.r[0]); c.r[7] += d; n--; } if (k) c.r[1] = 0; }
template<class T, class C> AI void lods(C& c, Fl& f) { T v = L<T>(c.r[6]); c.r[6] += f.df ? -(s64)sizeof(T) : (s64)sizeof(T); if constexpr (sizeof(T) == 1) w8(c.r[0], v); else if constexpr (sizeof(T) == 2) w16(c.r[0], v); else c.r[0] = v; }
template<class T, class C> AI void scas(C& c, Fl& f, int k) { s64 d = f.df ? -(s64)sizeof(T) : (s64)sizeof(T); if (!k) { fsub_<T>(f, (T)c.r[0], L<T>(c.r[7])); c.r[7] += d; return; }
  while (c.r[1]) { c.r[1]--; fsub_<T>(f, (T)c.r[0], L<T>(c.r[7])); c.r[7] += d; if (f.zf != (k == 1)) break; } }
template<class T, class C> AI void cmps(C& c, Fl& f, int k) { s64 d = f.df ? -(s64)sizeof(T) : (s64)sizeof(T); if (!k) { fsub_<T>(f, L<T>(c.r[6]), L<T>(c.r[7])); c.r[6] += d; c.r[7] += d; return; }
  while (c.r[1]) { c.r[1]--; fsub_<T>(f, L<T>(c.r[6]), L<T>(c.r[7])); c.r[6] += d; c.r[7] += d; if (f.zf != (k == 1)) break; } }
// Reports a plain SSE2 CPU so the game never takes a path we do not translate.
template<class C> AI void cpuid_(C& c) { u32 l = (u32)c.r[0]; u32 a = 0, b = 0, cc = 0, d = 0;
  if (l == 0) { a = 1; b = 0x756e6547; d = 0x49656e69; cc = 0x6c65746e; } else if (l == 1) { a = 0x000106a0; b = 0x00080800; d = 0x178bfbff; cc = 0; }
  else if (l == 0x80000000) a = 0x80000001; else if (l == 0x80000001) d = 0x20000000;
  c.r[0] = a; c.r[3] = b; c.r[1] = cc; c.r[2] = d; }

// ---- SSE
#define P4(e) { X r; for (int i = 0; i < 4; i++) { e; } return r; }
#define P2(e) { X r; for (int i = 0; i < 2; i++) { e; } return r; }
#define P8(e) { X r; for (int i = 0; i < 8; i++) { e; } return r; }
#define P16(e) { X r; for (int i = 0; i < 16; i++) { e; } return r; }
AI X addps(X a, X b) P4(r.f[i] = a.f[i] + b.f[i])
AI X subps(X a, X b) P4(r.f[i] = a.f[i] - b.f[i])
AI X mulps(X a, X b) P4(r.f[i] = a.f[i] * b.f[i])
AI X divps(X a, X b) P4(r.f[i] = a.f[i] / b.f[i])
AI X minps(X a, X b) P4(r.f[i] = a.f[i] < b.f[i] ? a.f[i] : b.f[i])
AI X maxps(X a, X b) P4(r.f[i] = a.f[i] > b.f[i] ? a.f[i] : b.f[i])
AI X addpd(X a, X b) P2(r.d[i] = a.d[i] + b.d[i])
AI X subpd(X a, X b) P2(r.d[i] = a.d[i] - b.d[i])
AI X mulpd(X a, X b) P2(r.d[i] = a.d[i] * b.d[i])
AI X divpd(X a, X b) P2(r.d[i] = a.d[i] / b.d[i])
AI X minpd(X a, X b) P2(r.d[i] = a.d[i] < b.d[i] ? a.d[i] : b.d[i])
AI X maxpd(X a, X b) P2(r.d[i] = a.d[i] > b.d[i] ? a.d[i] : b.d[i])
AI X sqrtps(X, X b) P4(r.f[i] = __builtin_sqrtf(b.f[i]))
AI X sqrtpd(X, X b) P2(r.d[i] = __builtin_sqrt(b.d[i]))
#ifdef HOST_X64
AI X rcpps(X, X b) { X r; _mm_store_ps(r.f, _mm_rcp_ps(_mm_load_ps(b.f))); return r; }
AI X rsqrtps(X, X b) { X r; _mm_store_ps(r.f, _mm_rsqrt_ps(_mm_load_ps(b.f))); return r; }
#else
AI X rcpps(X, X b) P4(r.f[i] = 1.0f / b.f[i])
AI X rsqrtps(X, X b) P4(r.f[i] = 1.0f / __builtin_sqrtf(b.f[i]))
#endif
AI X pand(X a, X b) P2(r.q[i] = a.q[i] & b.q[i])
AI X por(X a, X b) P2(r.q[i] = a.q[i] | b.q[i])
AI X pxor(X a, X b) P2(r.q[i] = a.q[i] ^ b.q[i])
AI X pandn(X a, X b) P2(r.q[i] = ~a.q[i] & b.q[i])
AI X paddb(X a, X b) P16(r.b[i] = a.b[i] + b.b[i])
AI X paddw(X a, X b) P8(r.w[i] = a.w[i] + b.w[i])
AI X paddd(X a, X b) P4(r.u[i] = a.u[i] + b.u[i])
AI X paddq(X a, X b) P2(r.q[i] = a.q[i] + b.q[i])
AI X psubb(X a, X b) P16(r.b[i] = a.b[i] - b.b[i])
AI X psubw(X a, X b) P8(r.w[i] = a.w[i] - b.w[i])
AI X psubd(X a, X b) P4(r.u[i] = a.u[i] - b.u[i])
AI X psubq(X a, X b) P2(r.q[i] = a.q[i] - b.q[i])
AI X pcmpeqb(X a, X b) P16(r.b[i] = a.b[i] == b.b[i] ? 0xff : 0)
AI X pcmpeqw(X a, X b) P8(r.w[i] = a.w[i] == b.w[i] ? 0xffff : 0)
AI X pcmpeqd(X a, X b) P4(r.u[i] = a.u[i] == b.u[i] ? ~0u : 0)
AI X pcmpgtb(X a, X b) P16(r.b[i] = a.sb[i] > b.sb[i] ? 0xff : 0)
AI X pcmpgtw(X a, X b) P8(r.w[i] = a.sw[i] > b.sw[i] ? 0xffff : 0)
AI X pcmpgtd(X a, X b) P4(r.u[i] = a.s[i] > b.s[i] ? ~0u : 0)
AI X pmuludq(X a, X b) P2(r.q[i] = (u64)a.u[i * 2] * b.u[i * 2])
AI X packuswb(X a, X b) { X r; for (int i = 0; i < 8; i++) { s16 p = a.sw[i], q = b.sw[i]; r.b[i] = p < 0 ? 0 : p > 255 ? 255 : p; r.b[i + 8] = q < 0 ? 0 : q > 255 ? 255 : q; } return r; }
AI X unpcklps(X a, X b) { return X{.u = {a.u[0], b.u[0], a.u[1], b.u[1]}}; }
AI X unpckhps(X a, X b) { return X{.u = {a.u[2], b.u[2], a.u[3], b.u[3]}}; }
AI X unpcklpd(X a, X b) { return X{.q = {a.q[0], b.q[0]}}; }
AI X unpckhpd(X a, X b) { return X{.q = {a.q[1], b.q[1]}}; }
AI X punpcklbw(X a, X b) { X r; for (int i = 0; i < 8; i++) { r.b[2 * i] = a.b[i]; r.b[2 * i + 1] = b.b[i]; } return r; }
AI X punpcklwd(X a, X b) { X r; for (int i = 0; i < 4; i++) { r.w[2 * i] = a.w[i]; r.w[2 * i + 1] = b.w[i]; } return r; }
AI X shufps(X a, X b, u8 m) { return X{.u = {a.u[m & 3], a.u[(m >> 2) & 3], b.u[(m >> 4) & 3], b.u[m >> 6]}}; }
AI X shufpd(X a, X b, u8 m) { return X{.q = {a.q[m & 1], b.q[(m >> 1) & 1]}}; }
AI X pshufd(X b, u8 m) { return X{.u = {b.u[m & 3], b.u[(m >> 2) & 3], b.u[(m >> 4) & 3], b.u[m >> 6]}}; }
AI X pshuflw(X b, u8 m) { X r = b; for (int i = 0; i < 4; i++) r.w[i] = b.w[(m >> (2 * i)) & 3]; return r; }
AI X pshufhw(X b, u8 m) { X r = b; for (int i = 0; i < 4; i++) r.w[4 + i] = b.w[4 + ((m >> (2 * i)) & 3)]; return r; }
AI X psrldq(X a, u8 n) { unsigned __int128 v; memcpy(&v, &a, 16); v = n > 15 ? 0 : v >> (n * 8); memcpy(&a, &v, 16); return a; }
AI X pslldq(X a, u8 n) { unsigned __int128 v; memcpy(&v, &a, 16); v = n > 15 ? 0 : v << (n * 8); memcpy(&a, &v, 16); return a; }
AI X psrlq(X a, u64 n) P2(r.q[i] = n > 63 ? 0 : a.q[i] >> n)
AI X psllq(X a, u64 n) P2(r.q[i] = n > 63 ? 0 : a.q[i] << n)
AI X psrld(X a, u64 n) P4(r.u[i] = n > 31 ? 0 : a.u[i] >> n)
AI X pslld(X a, u64 n) P4(r.u[i] = n > 31 ? 0 : a.u[i] << n)
AI X psrad(X a, u64 n) P4(r.s[i] = a.s[i] >> (n > 31 ? 31 : n))
template<class T> AI bool fcmp(T a, T b, int p) { bool r; switch (p & 3) { case 0: r = a == b; break; case 1: r = a < b; break; case 2: r = a <= b; break; default: r = a != a || b != b; } return (p & 4) ? !r : r; }
AI X cmpps(X a, X b, int p) P4(r.u[i] = fcmp(a.f[i], b.f[i], p) ? ~0u : 0)
AI X cmppd(X a, X b, int p) P2(r.q[i] = fcmp(a.d[i], b.d[i], p) ? ~0ull : 0)
AI u32 movmskps(X a) { return (a.u[0] >> 31) | (a.u[1] >> 31) << 1 | (a.u[2] >> 31) << 2 | (a.u[3] >> 31) << 3; }
AI u32 movmskpd(X a) { return (u32)(a.q[0] >> 63) | (u32)(a.q[1] >> 63) << 1; }
AI u32 pmovmskb(X a) { u32 r = 0; for (int i = 0; i < 16; i++) r |= (u32)(a.b[i] >> 7) << i; return r; }
template<class T> AI void comi(Fl& f, T a, T b) { bool un = a != a || b != b; f.zf = un || a == b; f.cf = un || a < b; f.pv = un ? 0 : 1; f.of = f.sf = 0; }
template<class F> AI u32 cvtt32(F v) { return v >= (F)-2147483648.0 && v < (F)2147483648.0 ? (u32)(s32)v : 0x80000000u; }
template<class F> AI u64 cvtt64(F v) { return v >= (F)-9223372036854775808.0 && v < (F)9223372036854775808.0 ? (u64)(s64)v : 0x8000000000000000ull; }
AI f64 rnd(f64 v) { return __builtin_nearbyint(v); }
AI X cvtdq2ps(X b) P4(r.f[i] = (f32)b.s[i])
AI X cvtdq2pd(u64 b) { return X{.d = {(f64)(s32)b, (f64)(s32)(b >> 32)}}; }
AI X cvtps2pd(u64 b) { X t; t.q[0] = b; return X{.d = {(f64)t.f[0], (f64)t.f[1]}}; }
AI X cvtpd2ps(X b) { X r; r.q[1] = 0; r.f[0] = (f32)b.d[0]; r.f[1] = (f32)b.d[1]; return r; }
AI X cvttps2dq(X b) P4(r.u[i] = cvtt32<f32>(b.f[i]))
AI X cvtps2dq(X b) P4(r.u[i] = cvtt32<f64>(rnd(b.f[i])))
AI X cvttpd2dq(X b) { return X{.u = {cvtt32<f64>(b.d[0]), cvtt32<f64>(b.d[1]), 0, 0}}; }
AI X cvtpd2dq(X b) { return X{.u = {cvtt32<f64>(rnd(b.d[0])), cvtt32<f64>(rnd(b.d[1])), 0, 0}}; }
template<class C> AI void maskmovdqu(C& c, X a, X m) { for (int i = 0; i < 16; i++) if (m.b[i] & 0x80) S<u8>(c.r[7] + i, a.b[i]); }
