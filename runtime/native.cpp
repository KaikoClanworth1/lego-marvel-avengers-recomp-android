// Native versions of the C library routines the recompiler hands over (see nativeFor in recomp.cpp)
#include "x64.h"
#include <string.h>
#include <atomic>
void hostMove(Ctx& c) { memmove((void*)c.r[1], (void*)c.r[2], c.r[8]); c.r[0] = c.r[1]; }
void hostSkip(Ctx& c) { c.r[0] = 0; }
void hostFill(Ctx& c) { memset((void*)c.r[1], (int)(u8)c.r[2], c.r[8]); c.r[0] = c.r[1]; }

// With -DNATIVE_CHECK both run and are compared: the original (its own call to the native version is told to step aside) and the native one
#ifdef NATIVE_CHECK
#include <stdio.h>
static thread_local bool aside; static long nk, ns, nb; static void bad(const char* w) { nb++; printf("NATIVE MISMATCH %s\n", w); fflush(stdout); } static void tell(long n) { if (!(n & (n - 1))) { printf("native checked: %ld kinds, %ld texts, %ld wrong\n", nk, ns, nb); fflush(stdout); } }
#endif
template<class T> static T at(u64 a) { T v; memcpy(&v, (void*)a, sizeof v); return v; }
/** Is the type of this node, or one it is built on, the wanted one? Nodes: next at 18, type at 68; a type's list hangs at its 18. */
static bool kind(u64 node, u64 want, u64 none) { u64 t = at<u64>(node + 0x68); if (!t) return false; u64 l = at<u64>(t + 0x18); for (u64 n = at<u64>((l ? l : none) + 0x18); n; n = at<u64>(n + 0x18)) if (at<u64>(n + 0x68) == want || kind(n, want, none)) return true; return false; }
// Answers are remembered until the next picture: when a level starts the same few questions come thousands of times in one frame. Each thread has its own notes, so no locks. Every 16th answer is checked; one wrong one ends the notes for good.
std::atomic<u32> g_kindTurn{1}, g_kindAsked{0}, g_kindTold{0}, g_kindWrong{0}; struct Note { u64 type, want; u32 turn; bool yes; };
static bool known(u64 node, u64 want, u64 none) { static thread_local Note t[4096]; u64 y = at<u64>(node + 0x68); if (!y) return false; if (g_kindWrong) return kind(node, want, none); static thread_local u32 turnSeen, asked, told; u32 now = g_kindTurn.load(std::memory_order_relaxed); Note& e = t[((y >> 4) * 0x9e3779b97f4a7c15ull ^ (want >> 4) * 0xc2b2ae3d27d4eb4full) >> 52]; if (turnSeen != now) { turnSeen = now; g_kindAsked += asked; g_kindTold += told; asked = told = 0; } asked++;
  if (e.type == y && e.want == want && e.turn == now) { told++; if ((told & 15) || kind(node, want, none) == e.yes) return e.yes; g_kindWrong++; return !e.yes; } bool r = kind(node, want, none); e = {y, want, now, r}; return r; }
bool hostKind(Ctx& c, u64 none, void (*orig)(Ctx&)) {
#ifdef NATIVE_CHECK
  if (aside) return false; bool m = known(c.r[1], at<u64>(c.r[2]), none); aside = true; orig(c); aside = false; if ((u8)c.r[0] != m) bad("kind"); tell(++nk); return true;
#else
  c.r[0] = known(c.r[1], at<u64>(c.r[2]), none); return true;
#endif
}
/** sprintf for texts made of %s, %d and plain characters. Anything else, or a text that overlaps the result: false, and the original does it. */
static long format(Ctx& c, char* o, size_t cap) { const char* f = (const char*)c.r[2]; if (!f || !c.r[1]) return -1; size_t n = 0; int a = 2; auto arg = [&] { int i = a++; return i == 2 ? c.r[8] : i == 3 ? c.r[9] : at<u64>(c.r[4] + 8 + i * 8); };
  for (; *f; f++) { if (*f != '%') { if (n >= cap) return -1; o[n++] = *f; continue; } f++; if (*f == 's') { const char* s = (const char*)arg(); if (!s) s = "(null)"; if ((u64)s + 65536 > c.r[1] && (u64)s < c.r[1] + 65536) return -1; size_t l = strlen(s); if (l > cap - n) return -1; memcpy(o + n, s, l); n += l; } else if (*f == 'd') { int v = (int)arg(); char b[12]; int k = 0; unsigned u = v < 0 ? 0u - (unsigned)v : v; do b[k++] = '0' + u % 10; while (u /= 10); if (v < 0) b[k++] = '-'; if ((size_t)k > cap - n) return -1; while (k) o[n++] = b[--k]; } else return -1; }
  return (long)n; }
bool hostSprintf(Ctx& c, void (*orig)(Ctx&)) { char b[1024];
#ifdef NATIVE_CHECK
  if (aside) return false; long n = format(c, b, sizeof b); if (n < 0) return false; u64 d = c.r[1]; aside = true; orig(c); aside = false; if ((int)c.r[0] != n || memcmp((void*)d, b, n) || at<u8>(d + n)) bad(b); tell(++ns); return true;
#else
  long n = format(c, b, sizeof b); if (n < 0) return false; memcpy((void*)c.r[1], b, n); ((char*)c.r[1])[n] = 0; c.r[0] = (u64)n; return true;
#endif
}
double g_showWait[4];   // longest wait to show a picture since last read, in ms: earlier picture finished, free image, handing over; and how many were left out
std::atomic<u64> g_wantSize; u32 g_freeMode[2] = {2560, 1440};   // see live.h

// ---- screens that are not 16:9 (the game's own setting AspectRatio = 3, "from the resolution"). Wide screens: the game shows more at the sides by itself.
// Narrow ones: by itself it would cut the sides off and let the portraits run off the edge, so show more above and below instead and pull the display inwards.
#include <math.h>
static float shape() { return at<u32>(IMG + 0x19bcd64) == 3 ? at<float>(IMG + 0x2369df0) : 16 / 9.f; }
/** The field of view to use for a camera (values at p: field of view, plane size, height / width, two offsets, near, far). Other than its own only for cameras that fill a narrow screen. */
static float lens(u64 p) { float a = shape(), fov = at<float>(p), n = at<float>(p + 0x14); if (a >= 1.77f || a < 0.4f || at<float>(p + 4) > 0 || fabsf(at<float>(p + 8) * a - 1) > 0.004f || fov <= 0 || fov > 2.8f || (fov == 0.75f && (n == 0.1f || n == 0.2f))) return fov; return 2 * atanf(tanf(fov / 2) * (16 / 9.f) / a); }
/** Start of the function that builds a camera's projection. */
bool hostLens(Ctx& c, void (*orig)(Ctx&)) { static thread_local bool in; if (in) return false; u64 p = c.r[2]; float fov = at<float>(p), f = lens(p); if (f == fov) return false; memcpy((void*)p, &f, 4); in = true; orig(c); in = false; memcpy((void*)p, &fov, 4); return true; }
/** Start of "field of view of this camera?". Three places ask it to put portraits, hearts and icons in front of the camera; they need the one really used. */
bool hostView(Ctx& c) { u64 r = at<u64>(c.r[4]) - IMG; if (r != 0xe4f70f && r != 0xe4f63e && r != 0xb864ac) return false; c.x[0] = X{}; c.x[0].f[0] = lens(c.r[1] + 0x350); return true; }
/** How much wider the current camera's lens is than the game asked for (1 = not). */
static float wider() { u64 cam = IMG + 0x19c51d0 + 0x350; float raw = at<float>(cam), f = lens(cam); return f == raw ? 1 : tanf(f / 2) / tanf(raw / 2); }
/** Two parts of the display that do it their own way: the hearts take their height from elsewhere (f_139e60 moves a matrix by a vector), the faces have their size put straight into the matrix (f_b88f50 multiplies two). */
void hostHeart(Ctx& c) { if (at<u64>(c.r[4]) != IMG + 0xe490c8 || shape() >= 1.77f) return; static thread_local float done; u64 v = c.r[2] + 4; float y = at<float>(v), k = wider(); if (y == done || k == 1) return; done = y *= k; memcpy((void*)v, &y, 4); }   // one vector serves a whole row of hearts: only once
void hostFace(Ctx& c) { if (at<u64>(c.r[4]) != IMG + 0xf2c837 || shape() >= 1.77f) return; float k = wider(); for (u64 o = 0; o <= 20; o += 20) { float x = at<float>(c.r[2] + o) * k; memcpy((void*)(c.r[2] + o), &x, 4); } }
/** Start of the two functions that make a size matrix from (matrix, three sizes). The functions listed draw parts of the display in front of the camera; with a wider lens those have to be bigger by the same factor. */
static const u32 k_display[][2] = {{0x58ae0,0x58cd0},{0x10c680,0x10cc10},{0x90a920,0x90afa0},{0x9a74b0,0x9a8890},{0xa34bf0,0xa351c0},{0xb67160,0xb676b0},{0xb719f0,0xb71f00},{0xb88000,0xb88200},{0xc9f7b0,0xc9f970},{0xca0ce0,0xca0eb0},{0xca0eb0,0xca1490},{0xd1f020,0xd1f800},{0xd1f800,0xd1fbd0},{0xd1fbd0,0xd1feb0},{0xd1feb0,0xd20310},{0xd29340,0xd299f0},{0xd2bc70,0xd2c200},{0xd3f900,0xd40150},{0xd47750,0xd47d10},{0xd47d10,0xd47f00},{0xd48060,0xd48250},{0xd48750,0xd48d80},{0xd4a620,0xd4abb0},{0xd4aff0,0xd4b830},{0xd58f30,0xd59680},{0xd59680,0xd59eb0},{0xd88f20,0xd893c0},{0xdf12c0,0xdf16b0},{0xe48b60,0xe49230},{0xf2c740,0xf2c8b0},{0xfb2c60,0xfb3250},{0xfb4680,0xfb4cb0},{0xfb4cb0,0xfb50c0},{0x101f8a0,0x10204d0}};
bool hostSize(Ctx& c, void (*orig)(Ctx&)) { static thread_local bool in; if (in || shape() >= 1.77f) return false; u32 r = (u32)(at<u64>(c.r[4]) - IMG); int lo = 0, hi = sizeof k_display / 8; while (lo < hi) { int m = (lo + hi) / 2; if (k_display[m][1] <= r) lo = m + 1; else hi = m; } if (lo == sizeof k_display / 8 || r < k_display[lo][0]) return false;
  float k = wider(); if (k == 1) return false; alignas(16) float v[4]; memcpy(v, (void*)c.r[2], 12); for (int i = 0; i < 3; i++) v[i] *= k; v[3] = 1; u64 keep = c.r[2]; c.r[2] = (u64)v; in = true; orig(c); in = false; if (c.r[2] == (u64)v) c.r[2] = keep; return true; }
/** Once per picture on the game's main thread: the left/right margin every part of the display is placed with (the save brings 0.132). Narrow screens get less, so that the round portraits stay on the screen; the old value comes back with 16:9. */
void shapeMargin() { static float set; static u64 of; u64 o = at<u64>(IMG + 0x22e7768); if (!o) return; float a = shape(), now = at<float>(o + 0xd8); static float was; if (o != of) { of = o; set = 0; } float cap = 0.132f - 0.1261f * (1 / a - 9 / 16.f); auto put = [&](float v) { memcpy((void*)(o + 0xd8), &v, 4); }; if (a < 1.77f && a > 0.4f) { if (now > cap) { was = now; put(set = cap); } } else if (set && now == set) { put(was); set = 0; } }
