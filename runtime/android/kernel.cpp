// KERNEL32 subset: memory, threads, locks, time, files, strings
#include "host.h"
#include "../dlc.h"
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdlib>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <linux/futex.h>
#include <map>
#include <mutex>
#include <pthread.h>
#include <sched.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <unistd.h>
using std::string;
// ---- handles
enum HT { hFree, hEvent, hSem, hMutex, hThread, hFile, hFind };
struct Obj { HT t; std::mutex m; std::condition_variable cv; bool sig = false, manual = false; s64 cnt = 0, max = 0; u32 owner = 0; int fd = -1; bool out = false; string path; u32 code = 259; u64 fn = 0, arg = 0; bool susp = false; pthread_t th{}; std::vector<string> names; size_t at = 0; u32 tid = 0; std::atomic<int> ref{1}; };
static std::mutex hm; static std::vector<Obj*> hs(1); static std::vector<u32> hfree;
static u64 mkH(Obj* o) { std::lock_guard g(hm); u32 i; if (hfree.size() > 64) { i = hfree.front(); hfree.erase(hfree.begin()); hs[i] = o; } else { i = hs.size(); hs.push_back(o); } return (u64)i * 4 + 0x100; }
std::atomic<int> g_writing;   // files of the player that are open for writing
static Obj* get(u64 h) { std::lock_guard g(hm); u64 i = (h - 0x100) / 4; if (h < 0x100 || i >= hs.size() || !hs[i]) return 0; hs[i]->ref++; return hs[i]; }
static void put(Obj* o) { if (o && --o->ref == 0) { if (o->fd >= 0) close(o->fd); if (o->out) g_writing--; delete o; } }
struct Hold { Obj* o; Hold(u64 h) : o(get(h)) {} ~Hold() { put(o); } Obj* operator->() { return o; } operator bool() { return o; } };
API k_CloseHandle(Ctx& c) { u64 h = A(c, 0), i = (h - 0x100) / 4; Obj* o = 0; { std::lock_guard g(hm); if (h >= 0x100 && i < hs.size()) { o = hs[i]; hs[i] = 0; if (o) hfree.push_back(i); } } put(o); R(c, 1); }
API k_CreateEventA(Ctx& c) { Obj* o = new Obj{hEvent}; o->manual = A4(c, 1); o->sig = A4(c, 2); R(c, mkH(o)); setErr(0); }
API k_CreateSemaphoreA(Ctx& c) { Obj* o = new Obj{hSem}; o->cnt = (s32)A4(c, 1); o->max = (s32)A4(c, 2); R(c, mkH(o)); setErr(0); }
API k_CreateMutexA(Ctx& c) { Obj* o = new Obj{hMutex}; if (A4(c, 1)) { o->owner = threadId(); o->cnt = 1; } R(c, mkH(o)); setErr(0); }
API k_SetEvent(Ctx& c) { Hold o(A(c, 0)); if (o) { std::lock_guard g(o->m); o->sig = true; if (o->manual) o->cv.notify_all(); else o->cv.notify_one(); } R(c, o ? 1 : 0); }
API k_ResetEvent(Ctx& c) { Hold o(A(c, 0)); if (o) { std::lock_guard g(o->m); o->sig = false; } R(c, o ? 1 : 0); }
API k_ReleaseSemaphore(Ctx& c) { Hold o(A(c, 0)); if (!o) return R(c, 0); std::lock_guard g(o->m); s32 n = A4(c, 1); if (u64 p = A(c, 2)) *(s32*)p = o->cnt; if (o->cnt + n > o->max) return R(c, 0); o->cnt += n; if (n == 1) o->cv.notify_one(); else o->cv.notify_all(); R(c, 1); }
API k_ReleaseMutex(Ctx& c) { Hold o(A(c, 0)); if (!o) return R(c, 0); std::lock_guard g(o->m); if (o->owner != threadId()) return R(c, 0); if (--o->cnt == 0) { o->owner = 0; o->cv.notify_one(); } R(c, 1); }
API k_WaitForSingleObject(Ctx& c) { Hold o(A(c, 0)); u32 ms = A4(c, 1); if (!o) { setErr(6); return R(c, ~0u); } u32 me = threadId(); std::unique_lock g(o->m);
  auto ready = [&] { return o->t == hSem ? o->cnt > 0 : o->t == hMutex ? !o->owner || o->owner == me : o->sig; };
  if (!ready()) { if (!ms) return R(c, 258); if (ms == ~0u) o->cv.wait(g, ready); else if (!o->cv.wait_for(g, std::chrono::milliseconds(ms), ready)) return R(c, 258); }
  if (o->t == hSem) o->cnt--; else if (o->t == hMutex) { o->owner = me; o->cnt++; } else if (o->t == hEvent && !o->manual) o->sig = false; R(c, 0); }
// ---- threads
extern u64 threadEntry(u64 fn, u64 arg);
static thread_local Obj* myThread;
static void* thrMain(void* p) { Obj* o = (Obj*)p; myThread = o; { std::unique_lock g(o->m); o->tid = threadId(); o->cv.wait(g, [&] { return !o->susp; }); } u32 r = threadEntry(o->fn, o->arg); { std::lock_guard g(o->m); o->code = r; o->sig = true; o->cv.notify_all(); } put(o); return 0; }
static std::atomic<u32> idGuess{0};
API k_CreateThread(Ctx& c) { Obj* o = new Obj{hThread}; o->manual = true; o->fn = A(c, 2); o->arg = A(c, 3); o->susp = A4(c, 4) & 4; o->ref = 2; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 16 << 20); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); u64 h = mkH(o); if (pthread_create(&o->th, &a, thrMain, o)) { hlog("pthread_create failed"); return R(c, 0); } while (true) { { std::lock_guard g(o->m); if (o->tid) break; } sched_yield(); } if (u64 p = A(c, 5)) *(u32*)p = o->tid; hlog("thread %u starts at %llx", o->tid, o->fn - IMG); R(c, h); }
API k_ResumeThread(Ctx& c) { Hold o(A(c, 0)); if (!o) return R(c, ~0u); std::lock_guard g(o->m); bool w = o->susp; o->susp = false; o->cv.notify_all(); R(c, w); }
API k_ExitThread(Ctx& c) { Obj* o = myThread; if (o) { std::lock_guard g(o->m); o->code = A4(c, 0); o->sig = true; o->cv.notify_all(); } pthread_exit(0); }
API k_GetExitCodeThread(Ctx& c) { Hold o(A(c, 0)); if (!o) return R(c, 0); *(u32*)A(c, 1) = o->code; R(c, 1); }
API k_GetCurrentThread(Ctx& c) { R(c, ~1ull); } API k_GetCurrentProcess(Ctx& c) { R(c, ~0ull); } API k_GetCurrentThreadId(Ctx& c) { R(c, threadId()); } API k_GetCurrentProcessId(Ctx& c) { R(c, getpid()); }
API k_Sleep(Ctx& c) { u32 ms = A4(c, 0); if (!ms) sched_yield(); else { timespec t{ms / 1000, (long)(ms % 1000) * 1000000}; nanosleep(&t, 0); } }
// ---- critical sections: a futex lock inside the game's own 40-byte structure
struct CS { u64 dbg; std::atomic<int> st; int rec; u64 own; u64 sem, spin; };
static void fwait(std::atomic<int>* a, int v) { syscall(SYS_futex, a, FUTEX_WAIT_PRIVATE, v, 0, 0, 0); } static void fwake(std::atomic<int>* a) { syscall(SYS_futex, a, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0); }
API k_InitializeCriticalSection(Ctx& c) { memset((void*)A(c, 0), 0, 40); R(c, 1); }
API k_DeleteCriticalSection(Ctx& c) { memset((void*)A(c, 0), 0, 40); }
API k_EnterCriticalSection(Ctx& c) { CS* s = (CS*)A(c, 0); u32 me = threadId(); if (__atomic_load_n(&s->own, __ATOMIC_RELAXED) == me) { s->rec++; return; } int e = 0; bool got = false; for (int i = 0; i < 100 && !got; i++) { e = 0; got = s->st.compare_exchange_weak(e, 1, std::memory_order_acquire); if (!got) __builtin_arm_yield(); } if (!got) while (s->st.exchange(2, std::memory_order_acquire)) fwait(&s->st, 2); __atomic_store_n(&s->own, me, __ATOMIC_RELAXED); s->rec = 1; }
API k_TryEnterCriticalSection(Ctx& c) { CS* s = (CS*)A(c, 0); u32 me = threadId(); if (__atomic_load_n(&s->own, __ATOMIC_RELAXED) == me) { s->rec++; return R(c, 1); } int e = 0; if (!s->st.compare_exchange_strong(e, 1, std::memory_order_acquire)) return R(c, 0); __atomic_store_n(&s->own, me, __ATOMIC_RELAXED); s->rec = 1; R(c, 1); }
API k_LeaveCriticalSection(Ctx& c) { CS* s = (CS*)A(c, 0); if (--s->rec) return; __atomic_store_n(&s->own, 0, __ATOMIC_RELAXED); if (s->st.exchange(0, std::memory_order_release) == 2) fwake(&s->st); }
API k_InitOnceExecuteOnce(Ctx& c) { static std::recursive_mutex m; std::lock_guard g(m); u64* o = (u64*)A(c, 0); if (*o == 2) return R(c, 1); u64 ctx = A(c, 3); u64 r = guest(A(c, 1), (u64)o, A(c, 2), ctx); if ((u32)r) *o = 2; R(c, (u32)r); }
// ---- fiber/thread local slots
static std::atomic<u32> flsN{1}; static thread_local u64 fls[128];
API k_FlsAlloc(Ctx& c) { R(c, flsN++); } API k_FlsFree(Ctx& c) { R(c, 1); } API k_FlsGetValue(Ctx& c) { u32 i = A4(c, 0); setErr(0); R(c, i < 128 ? fls[i] : 0); } API k_FlsSetValue(Ctx& c) { u32 i = A4(c, 0); if (i < 128) fls[i] = A(c, 1); R(c, i < 128); }
// ---- memory
struct HB { u64 size, pad; };
API k_GetProcessHeap(Ctx& c) { R(c, 0x10); }
API k_HeapAlloc(Ctx& c) { u64 n = A(c, 2); HB* p = (HB*)malloc(n + 16); if (!p && n < 1u << 30) quitSafe("memory"); if (!p) return R(c, 0); p->size = n; if (A4(c, 1) & 8) memset(p + 1, 0, n); R(c, (u64)(p + 1)); }
API k_HeapFree(Ctx& c) { if (u64 p = A(c, 2)) free((HB*)p - 1); R(c, 1); }
API k_HeapReAlloc(Ctx& c) { u64 q = A(c, 2), n = A(c, 3); if (!q) return R(c, 0); HB* p = (HB*)q - 1; u64 old = p->size; if (A4(c, 1) & 16) { if (n > old) return R(c, 0); p->size = n; return R(c, q); } p = (HB*)realloc(p, n + 16); if (!p) return R(c, 0); p->size = n; if ((A4(c, 1) & 8) && n > old) memset((u8*)(p + 1) + old, 0, n - old); R(c, (u64)(p + 1)); }
API k_HeapSize(Ctx& c) { u64 q = A(c, 2); R(c, q ? ((HB*)q - 1)->size : ~0ull); }
static std::mutex vm; static std::map<u64, u64> vmap;
API k_VirtualAlloc(Ctx& c) { u64 a = A(c, 0), n = (A(c, 1) + 0xffff) & ~0xffffull; u32 t = A4(c, 2); std::lock_guard g(vm);
  if (a) { auto i = vmap.upper_bound(a); if (i != vmap.begin() && a < std::prev(i)->first + std::prev(i)->second) { if (t & 0x1000) mprotect((void*)(a & ~0xfffull), ((a & 0xfff) + A(c, 1) + 0xfff) & ~0xfffull, PROT_READ | PROT_WRITE); return R(c, a & ~0xfffull); } }
  void* p = mmap(a ? (void*)a : 0, n + 0x10000, t & 0x1000 ? PROT_READ | PROT_WRITE : PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); if (p == MAP_FAILED) { hlog("VirtualAlloc %llu MB failed", n >> 20); setErr(8); return R(c, 0); } u64 b = ((u64)p + 0xffff) & ~0xffffull; if (b > (u64)p) munmap(p, b - (u64)p); if (u64 e = (u64)p + 0x10000 - b) munmap((void*)(b + n), e); if (a && b != a) hlog("VirtualAlloc wanted %llx, got %llx", a, b); vmap[b] = n; R(c, b); }
API k_VirtualFree(Ctx& c) { u64 a = A(c, 0); std::lock_guard g(vm); if (A4(c, 2) & 0x8000) { auto i = vmap.find(a); if (i == vmap.end()) return R(c, 0); munmap((void*)a, i->second); vmap.erase(i); } else madvise((void*)a, A(c, 1), MADV_DONTNEED); R(c, 1); }
// ---- time and system
API k_QueryPerformanceCounter(Ctx& c) { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); *(u64*)A(c, 0) = (u64)t.tv_sec * 10000000 + t.tv_nsec / 100; R(c, 1); } API k_QueryPerformanceFrequency(Ctx& c) { *(u64*)A(c, 0) = 10000000; R(c, 1); }
API k_GetTickCount64(Ctx& c) { R(c, nowMs() + 100000); }
static const u64 EPOCH = 116444736000000000ull; static u64 fileTime(const timespec& t) { return EPOCH + (u64)t.tv_sec * 10000000 + t.tv_nsec / 100; }
static void toSys(u64 ft, u16* o, bool local) { time_t s = (time_t)((ft - EPOCH) / 10000000); tm t; if (local) localtime_r(&s, &t); else gmtime_r(&s, &t); o[0] = t.tm_year + 1900; o[1] = t.tm_mon + 1; o[2] = t.tm_wday; o[3] = t.tm_mday; o[4] = t.tm_hour; o[5] = t.tm_min; o[6] = t.tm_sec; o[7] = ft / 10000 % 1000; }
static u64 nowFt() { timespec t; clock_gettime(CLOCK_REALTIME, &t); return fileTime(t); }
API k_GetSystemTimeAsFileTime(Ctx& c) { *(u64*)A(c, 0) = nowFt(); } API k_GetSystemTime(Ctx& c) { toSys(nowFt(), (u16*)A(c, 0), false); } API k_GetLocalTime(Ctx& c) { toSys(nowFt(), (u16*)A(c, 0), true); }
API k_FileTimeToSystemTime(Ctx& c) { toSys(ga<u64>(A(c, 0)), (u16*)A(c, 1), false); R(c, 1); }
API k_FileTimeToLocalFileTime(Ctx& c) { u64 f = ga<u64>(A(c, 0)); time_t s = (f - EPOCH) / 10000000; tm t; localtime_r(&s, &t); *(u64*)A(c, 1) = f + (s64)t.tm_gmtoff * 10000000; R(c, 1); }
API k_SystemTimeToFileTime(Ctx& c) { u16* i = (u16*)A(c, 0); tm t{}; t.tm_year = i[0] - 1900; t.tm_mon = i[1] - 1; t.tm_mday = i[3]; t.tm_hour = i[4]; t.tm_min = i[5]; t.tm_sec = i[6]; *(u64*)A(c, 1) = EPOCH + (u64)timegm(&t) * 10000000 + i[7] * 10000; R(c, 1); }
API k_GetSystemInfo(Ctx& c) { u8* p = (u8*)A(c, 0); memset(p, 0, 48); *(u16*)p = 9; *(u32*)(p + 4) = 4096; *(u64*)(p + 8) = 0x10000; *(u64*)(p + 16) = 0x7ffffffeffff; *(u64*)(p + 24) = 255; *(u32*)(p + 32) = 8; *(u32*)(p + 36) = 8664; *(u32*)(p + 40) = 0x10000; *(u16*)(p + 44) = 6; }
API k_GlobalMemoryStatusEx(Ctx& c) { struct sysinfo s; sysinfo(&s); u64* p = (u64*)A(c, 0); u64 tot = (u64)s.totalram * s.mem_unit; ((u32*)p)[1] = 50; p[1] = tot; p[2] = tot / 2; p[3] = tot * 2; p[4] = tot; p[5] = 0x7ffffffe0000; p[6] = 0x7fff00000000; p[7] = 0; R(c, 1); }
API k_GetVersionExA(Ctx& c) { u32* p = (u32*)A(c, 0); p[1] = 6; p[2] = 1; p[3] = 7601; p[4] = 2; strcpy((char*)(p + 5), "Service Pack 1"); if (p[0] >= 156) { u16* w = (u16*)((u8*)p + 148); w[0] = 1; w[1] = 0; w[2] = 0; ((u8*)p)[154] = 1; } R(c, 1); }
API k_GetProcessAffinityMask(Ctx& c) { *(u64*)A(c, 1) = *(u64*)A(c, 2) = 255; R(c, 1); }
API k_GetLogicalProcessorInformation(Ctx& c) { u32* n = (u32*)A(c, 1); u64 b = A(c, 0); if (!b || *n < 8 * 32) { *n = 8 * 32; setErr(122); return R(c, 0); } *n = 8 * 32; memset((void*)b, 0, 256); for (int i = 0; i < 8; i++) { *(u64*)(b + i * 32) = 1ull << i; } R(c, 1); }
API k_IsProcessorFeaturePresent(Ctx& c) { u32 f = A4(c, 0); R(c, f == 6 || f == 10 || f == 3 || f == 8); }
// ---- strings. Game text is plain ASCII/Latin at this level
API k_MultiByteToWideChar(Ctx& c) { const u8* s = (u8*)A(c, 2); s32 n = A4(c, 3), m = A4(c, 5); u16* o = (u16*)A(c, 4); if (n < 0) n = strlen((char*)s) + 1; if (!m) return R(c, n); for (s32 i = 0; i < n && i < m; i++) o[i] = s[i]; R(c, n <= m ? n : 0); }
API k_WideCharToMultiByte(Ctx& c) { const u16* s = (u16*)A(c, 2); s32 n = A4(c, 3), m = A4(c, 5); u8* o = (u8*)A(c, 4); if (n < 0) { n = 0; while (s[n]) n++; n++; } if (!m) return R(c, n); for (s32 i = 0; i < n && i < m; i++) o[i] = s[i] < 256 ? s[i] : '?'; if (u64 d = A(c, 7)) *(u32*)d = 0; R(c, n <= m ? n : 0); }
API k_GetStringTypeW(Ctx& c) { const u16* s = (u16*)A(c, 1); s32 n = A4(c, 2); u16* o = (u16*)A(c, 3); if (n < 0) { n = 0; while (s[n]) n++; n++; } for (s32 i = 0; i < n; i++) { u16 w = s[i], r = 0; if (w < 128) { if (isupper(w)) r |= 1; if (islower(w)) r |= 2; if (isdigit(w)) r |= 4; if (isspace(w)) r |= 8; if (ispunct(w)) r |= 16; if (iscntrl(w)) r |= 32; if (w == ' ' || w == 9) r |= 64; if (isxdigit(w)) r |= 128; if (isalpha(w)) r |= 256; } else if (w >= 0xc0) r = 256 | (w >= 0xe0 ? 2 : 1); o[i] = r; } R(c, 1); }
API k_LCMapStringEx(Ctx& c) { u32 f = A4(c, 1); const u16* s = (u16*)A(c, 2); s32 n = A4(c, 3), m = A4(c, 5); u16* o = (u16*)A(c, 4); if (n < 0) { n = 0; while (s[n]) n++; n++; } if (!m) return R(c, n); for (s32 i = 0; i < n && i < m; i++) { u16 w = s[i]; if (f & 0x100) { if ((w >= 'A' && w <= 'Z') || (w >= 0xc0 && w <= 0xde && w != 0xd7)) w += 32; } else if (f & 0x200) { if ((w >= 'a' && w <= 'z') || (w >= 0xe0 && w <= 0xfe && w != 0xf7)) w -= 32; } o[i] = w; } R(c, n <= m ? n : 0); }
API k_GetCPInfo(Ctx& c) { u8* p = (u8*)A(c, 1); memset(p, 0, 20); p[0] = 1; p[4] = '?'; R(c, 1); } API k_1252(Ctx& c) { R(c, 1252); } API k_437(Ctx& c) { R(c, 437); }
// ---- files. The game sees C:\game (its own files, read only) and C:\user (saves and settings)
static bool under(const string& p, const char* r) { size_t n = strlen(r); return !strncasecmp(p.c_str(), r, n) && (p.size() == n || p[n] == '/'); }
static string fix(const string& base, const string& rel) { string cur = base; size_t i = 0; while (i < rel.size()) { while (i < rel.size() && rel[i] == '/') i++; size_t j = rel.find('/', i); if (j == string::npos) j = rel.size(); if (j == i) break; string part = rel.substr(i, j - i), next = cur + "/" + part; struct stat st; if (part != "." && stat(next.c_str(), &st)) { if (DIR* d = opendir(cur.c_str())) { while (dirent* e = readdir(d)) if (!strcasecmp(e->d_name, part.c_str())) { next = cur + "/" + e->d_name; break; } closedir(d); } } if (part != ".") cur = next; i = j; } return cur; }
/** Packs fetched after the game itself are kept beside it, in "dlc". The file "off" in there lists the ones that are switched off. */
static const string& extraDir() { static string d = hc.userDir.substr(0, hc.userDir.rfind('/')) + "/dlc"; return d; }
static string real(const char* p, bool& user) { user = false; if (!p) return ""; string s = p; for (char& ch : s) if (ch == '\\') ch = '/'; if (s.find("..") != string::npos || !strncmp(s.c_str(), "//", 2)) return ""; if (s.size() < 2 || s[1] != ':') s = "C:/game" + (s[0] == '/' ? s : "/" + s); while (s.size() > 3 && s.back() == '/') s.pop_back(); if (under(s, "C:/user")) { user = true; return fix(hc.userDir, s.substr(7)); } if (under(s, "C:/game")) { if (!strncasecmp(s.c_str() + 7, "/DLC", 4)) { string e = fix(extraDir(), s.substr(7)); struct stat st; if (!stat(e.c_str(), &st)) return e; } return fix(hc.gameDir, s.substr(7)); } return ""; }
static std::atomic<int> opens;
static u64 openF(const char* p, u32 acc, u32 disp) { bool u; string r = real(p, u); bool w = (acc & 0x50000006) || disp != 3; if (r.empty() || (w && !u)) { if (opens++ < 300) hlog("open refused: %s", p ? p : "?"); setErr(w ? 5 : 2); return ~0ull; }
  int fl = w ? ((acc & 0x90000001) ? O_RDWR : O_WRONLY) : O_RDONLY; bool ex = access(r.c_str(), F_OK) == 0; if (disp == 1) fl |= O_CREAT | O_EXCL; else if (disp == 2) fl |= O_CREAT | O_TRUNC; else if (disp == 4) fl |= O_CREAT; else if (disp == 5) fl |= O_TRUNC; struct stat st; int fd = open(r.c_str(), fl | O_CLOEXEC, 0644); if (fd >= 0 && !fstat(fd, &st) && S_ISDIR(st.st_mode)) { close(fd); fd = -1; errno = EACCES; }
  if (opens++ < 300) hlog("open %s -> %s", p, fd < 0 ? strerror(errno) : "ok"); if (fd < 0) { setErr(errno == ENOENT ? 2 : errno == EEXIST ? 80 : 5); return ~0ull; } Obj* o = new Obj{hFile}; o->fd = fd; o->path = r; if (w) { o->out = true; g_writing++; } setErr(ex && (disp == 2 || disp == 4) ? 183 : 0); return mkH(o); }
/** Steam's two questions about a pack: does the player own it, is it installed. */
void s_Dlc(Ctx& c) { u32 id = A4(c, 1); bool on = dlcHere(id, [](const char* f) { bool u; struct stat s; return !stat(real((string("C:/game/") + f).c_str(), u).c_str(), &s); }); if (FILE* f = on ? fopen((extraDir() + "/off").c_str(), "r") : 0) { u32 x; while (fscanf(f, "%u", &x) == 1) on &= x != id; fclose(f); } hlog("DLC %u: %s", id, on ? "on" : "not here or off"); R(c, on); }
API k_CreateFileA(Ctx& c) { R(c, openF(As(c, 0), A4(c, 1), A4(c, 4))); }
static string narrow(u64 p) { string s; for (u16* w = (u16*)p; p && *w; w++) s += (char)*w; return s; }
API k_CreateFileW(Ctx& c) { string s = narrow(A(c, 0)); if (!strncasecmp(s.c_str(), "CON", 3)) return R(c, ~0ull); R(c, openF(s.c_str(), A4(c, 1), A4(c, 4))); }
API k_ReadFile(Ctx& c) { Hold o(A(c, 0)); u64 b = A(c, 1), n = A4(c, 2), pn = A(c, 3), ov = A(c, 4); if (!o || o->fd < 0) { setErr(6); return R(c, 0); } u64 got = 0; s64 off = ov ? (s64)ga<u64>(ov + 16) : 0; while (got < n) { ssize_t k = ov ? pread64(o->fd, (void*)(b + got), n - got, off + got) : read(o->fd, (void*)(b + got), n - got); if (k < 0 && errno == EINTR) continue; if (k <= 0) break; got += k; } if (pn) *(u32*)pn = got; if (ov) { *(u64*)ov = 0; *(u64*)(ov + 8) = got; if (u64 e = ga<u64>(ov + 24) & ~1ull) { Hold ev(e); if (ev) { std::lock_guard g(ev->m); ev->sig = true; ev->cv.notify_all(); } } } R(c, 1); }
API k_WriteFile(Ctx& c) { Hold o(A(c, 0)); u64 b = A(c, 1), n = A4(c, 2), pn = A(c, 3), ov = A(c, 4); if (!o || o->fd < 0) { if (pn) *(u32*)pn = n; return R(c, 1); } u64 got = 0; while (got < n) { ssize_t k = ov ? pwrite64(o->fd, (void*)(b + got), n - got, ga<u64>(ov + 16) + got) : write(o->fd, (void*)(b + got), n - got); if (k < 0 && errno == EINTR) continue; if (k <= 0) break; got += k; } if (pn) *(u32*)pn = got; R(c, got == n); }
API k_SetFilePointerEx(Ctx& c) { Hold o(A(c, 0)); if (!o) return R(c, 0); s64 r = lseek64(o->fd, (s64)A(c, 1), A4(c, 3)); if (r < 0) return R(c, 0); if (u64 p = A(c, 2)) *(s64*)p = r; R(c, 1); }
API k_SetFilePointer(Ctx& c) { Hold o(A(c, 0)); u64 ph = A(c, 2); s64 d = ph ? (s64)((u64)*(u32*)ph << 32 | A4(c, 1)) : (s32)A4(c, 1); if (!o) return R(c, ~0u); s64 r = lseek64(o->fd, d, A4(c, 3)); if (r < 0) { setErr(131); return R(c, ~0u); } setErr(0); if (ph) *(u32*)ph = r >> 32; R(c, (u32)r); }
API k_GetFileSizeEx(Ctx& c) { Hold o(A(c, 0)); struct stat st; if (!o || fstat(o->fd, &st)) return R(c, 0); *(u64*)A(c, 1) = st.st_size; R(c, 1); }
API k_FlushFileBuffers(Ctx& c) { R(c, 1); } API k_GetFileType(Ctx& c) { Hold o(A(c, 0)); R(c, o && o->t == hFile ? 1 : 0); }
static u32 attrs(const struct stat& s, bool user) { return S_ISDIR(s.st_mode) ? 0x10 : user ? 0x80 : 0x21; }
API k_GetFileAttributesA(Ctx& c) { bool u; string r = real(As(c, 0), u); struct stat s; if (r.empty() || stat(r.c_str(), &s)) { setErr(2); return R(c, ~0u); } R(c, attrs(s, u)); }
static void findData(const struct stat& s, bool u, const char* n, u8* o) { memset(o, 0, 320); *(u32*)o = attrs(s, u); *(u64*)(o + 4) = *(u64*)(o + 12) = *(u64*)(o + 20) = fileTime(s.st_mtim); *(u32*)(o + 28) = (u64)s.st_size >> 32; *(u32*)(o + 32) = s.st_size; strncpy((char*)o + 44, n, 259); }
static bool wild(const char* p, const char* s) { if (!*p) return !*s; if (*p == '*') { if (!strcmp(p, "*.*") || !p[1]) return true; for (;; s++) { if (wild(p + 1, s)) return true; if (!*s) return false; } } return *s && (*p == '?' || tolower(*p) == tolower(*s)) && wild(p + 1, s + 1); }
static bool nextF(Obj* o, u8* d) { while (o->at < o->names.size()) { string n = o->names[o->at++]; struct stat s; if (stat((o->path + "/" + n).c_str(), &s)) continue; findData(s, o->manual, n.c_str(), d); return true; } setErr(18); return false; }
API k_FindFirstFileA(Ctx& c) { string p = As(c, 0); for (char& ch : p) if (ch == '\\') ch = '/'; size_t k = p.rfind('/'); string dir = k == string::npos ? "." : p.substr(0, k), pat = k == string::npos ? p : p.substr(k + 1); bool u; string r = real(dir.c_str(), u); Obj* o = new Obj{hFind}; o->path = r; o->manual = u; if (!r.empty()) if (DIR* d = opendir(r.c_str())) { while (dirent* e = readdir(d)) if (wild(pat.c_str(), e->d_name)) o->names.push_back(e->d_name); closedir(d); } if (!nextF(o, (u8*)A(c, 1))) { delete o; setErr(2); return R(c, ~0ull); } R(c, mkH(o)); }
API k_FindNextFileA(Ctx& c) { Hold o(A(c, 0)); R(c, o && nextF(o.o, (u8*)A(c, 1))); }
API k_GetFileInformationByHandle(Ctx& c) { Hold o(A(c, 0)); struct stat s; if (!o || fstat(o->fd, &s)) return R(c, 0); u32* p = (u32*)A(c, 1); memset(p, 0, 52); p[0] = attrs(s, true); u64 t = fileTime(s.st_mtim); memcpy(p + 1, &t, 8); memcpy(p + 3, &t, 8); memcpy(p + 5, &t, 8); p[7] = 1; p[8] = (u64)s.st_size >> 32; p[9] = s.st_size; p[10] = 1; p[11] = s.st_ino >> 32; p[12] = s.st_ino; R(c, 1); }
static int mk(const string& r) { return mkdir(r.c_str(), 0755); }
API k_CreateDirectoryA(Ctx& c) { bool u; string r = real(As(c, 0), u); if (!u) { setErr(5); return R(c, 0); } if (mk(r)) { setErr(errno == EEXIST ? 183 : 3); return R(c, 0); } R(c, 1); }
API k_SHCreateDirectoryExA(Ctx& c) { bool u; string r = real(As(c, 1), u); if (!u) return R(c, 5); struct stat s; if (!stat(r.c_str(), &s)) return R(c, 183); for (size_t i = hc.userDir.size() + 1; i <= r.size(); i++) if (i == r.size() || r[i] == '/') mk(r.substr(0, i)); R(c, 0); }
API k_DeleteFileA(Ctx& c) { bool u; string r = real(As(c, 0), u); if (!u || unlink(r.c_str())) { setErr(u ? 2 : 5); return R(c, 0); } R(c, 1); }
API k_RemoveDirectoryA(Ctx& c) { bool u; string r = real(As(c, 0), u); R(c, u && !rmdir(r.c_str())); }
API k_MoveFileA(Ctx& c) { bool u, v; string a = real(As(c, 0), u), b = real(As(c, 1), v); struct stat s; if (!u || !v || !stat(b.c_str(), &s)) { setErr(183); return R(c, 0); } R(c, !rename(a.c_str(), b.c_str())); }
API k_CopyFileA(Ctx& c) { bool u, v; string a = real(As(c, 0), u), b = real(As(c, 1), v); if (!v) return R(c, 0); FILE* f = fopen(a.c_str(), "rb"); if (!f) return R(c, 0); FILE* g = fopen(b.c_str(), A4(c, 2) ? "wbx" : "wb"); if (!g) { fclose(f); return R(c, 0); } char t[65536]; size_t n; while ((n = fread(t, 1, sizeof t, f))) fwrite(t, 1, n, g); fclose(f); fclose(g); R(c, 1); }
API k_GetDiskFreeSpaceExA(Ctx& c) { struct statvfs s; statvfs(hc.userDir.c_str(), &s); u64 f = (u64)s.f_bavail * s.f_frsize, t = (u64)s.f_blocks * s.f_frsize; if (u64 p = A(c, 1)) *(u64*)p = f; if (u64 p = A(c, 2)) *(u64*)p = t; if (u64 p = A(c, 3)) *(u64*)p = f; R(c, 1); }
static void outS(Ctx& c, u64 p, u32 n, const char* s) { u32 k = strlen(s); if (n > k && p) { strcpy((char*)p, s); R(c, k); } else R(c, k + 1); }
API k_GetModuleFileNameA(Ctx& c) { outS(c, A(c, 1), A4(c, 2), "C:\\game\\LEGOMARVELAvengers_DX11.exe"); } API k_GetModuleFileNameW(Ctx& c) { const char* s = "C:\\game\\LEGOMARVELAvengers_DX11.exe"; u16* o = (u16*)A(c, 1); int i = 0; for (; s[i]; i++) o[i] = s[i]; o[i] = 0; R(c, i); }
API k_GetCurrentDirectoryA(Ctx& c) { outS(c, A(c, 1), A4(c, 0), "C:\\game"); } API k_GetTempPathA(Ctx& c) { outS(c, A(c, 1), A4(c, 0), "C:\\user\\"); } API k_GetLongPathNameA(Ctx& c) { string s = As(c, 0); outS(c, A(c, 1), A4(c, 2), s.c_str()); } API k_ExpandEnvironmentStringsA(Ctx& c) { string s = As(c, 0); outS(c, A(c, 1), A4(c, 2), s.c_str()); c.r[0]++; }
API k_SHGetFolderPathA(Ctx& c) { strcpy((char*)A(c, 4), "C:\\user"); R(c, 0); }
API k_GetLogicalDriveStringsA(Ctx& c) { if (A4(c, 0) > 5) memcpy((void*)A(c, 1), "C:\\\0", 5); R(c, 4); } API k_GetLogicalDrives(Ctx& c) { R(c, 4); } API k_GetDriveTypeA(Ctx& c) { R(c, 3); }
API k_GetCommandLineA(Ctx& c) { static char s[] = "\"C:\\game\\LEGOMARVELAvengers_DX11.exe\""; R(c, (u64)s); }
API k_GetEnvironmentStringsW(Ctx& c) { static u16 e[] = {'O', 'S', '=', 'W', 0, 0}; R(c, (u64)e); }
API k_GetStartupInfoW(Ctx& c) { memset((void*)A(c, 0), 0, 104); *(u32*)A(c, 0) = 104; }
API k_GetModuleHandle(Ctx& c) { u64 n = A(c, 0); R(c, n ? 0 : IMG); if (n) setErr(126); } API k_GetModuleHandleW(Ctx& c) { string s = narrow(A(c, 0)); if (!strncasecmp(s.c_str(), "kernel32", 8)) return R(c, 0x20); k_GetModuleHandle(c); } API k_GetModuleHandleExW(Ctx& c) { u64 n = A(c, 1); if (!n || ((A4(c, 0) & 4) && n - IMG < imgSize)) { *(u64*)A(c, 2) = IMG; return R(c, 1); } *(u64*)A(c, 2) = 0; R(c, 0); }
static u64 loadLib(const char* n) { const char* b = strrchr(n, '\\'); b = b ? b + 1 : n; bool ok = !strcasecmp(b, "d3d11.dll") || !strcasecmp(b, "dxgi.dll") || !strncasecmp(b, "kernel32", 8); hlog("LoadLibrary %s -> %s", n, ok ? "ours" : "none"); if (!ok) setErr(126); return ok ? 0x20 : 0; }
API k_LoadLibraryA(Ctx& c) { R(c, loadLib(As(c, 0))); } API k_LoadLibraryW(Ctx& c) { R(c, loadLib(narrow(A(c, 0)).c_str())); }
API k_GetProcAddress(Ctx& c) { u64 n = A(c, 1); u64 a = n > 0xffff ? apiFind((char*)n) : 0; hlog("GetProcAddress %s -> %s", n > 0xffff ? (char*)n : "#", a ? "ours" : "none"); if (!a) setErr(127); R(c, a); }
API k_ptr(Ctx& c) { R(c, A(c, 0)); } API k_ExitProcess(Ctx& c) { hlog("game called ExitProcess(%u)", A4(c, 0)); gtrace(c); quit(A4(c, 0) ? 23 : 0); } API k_TerminateProcess(Ctx& c) { hlog("game called TerminateProcess(%u)", A4(c, 1)); gtrace(c); quit(23); }
API k_PcToHeader(Ctx& c) { u64 p = A(c, 0); u64 b = p - IMG < imgSize ? IMG : 0; *(u64*)A(c, 1) = b; R(c, b); }
API k_RaiseException(Ctx& c) { u32 code = A4(c, 0); if (code == 0x406D1388) return; u64* a = (u64*)A(c, 3); u32 n = A4(c, 2); hlog("game raised exception %08x (%u args)", code, n); if (code == 0xe06d7363 && n >= 4) { u32* ti = (u32*)a[2]; u32* arr = (u32*)(a[3] + ti[3]); u32* ct = (u32*)(a[3] + arr[1]); hlog("  C++ type %s", (char*)(a[3] + ct[1] + 16)); } rt_trap(c, 0, "exception handling not implemented"); }
API k_unwind(Ctx& c) { rt_trap(c, 0, "RtlUnwindEx not implemented"); }
API k_ODSA(Ctx& c) { hlog("debug: %.300s", As(c, 0)); } API k_GetLastError(Ctx& c) { extern thread_local u32 lastErr; R(c, lastErr); } API k_SetLastError(Ctx& c) { setErr(A4(c, 0)); }
API k_one(Ctx& c) { R(c, 1); } API k_zero(Ctx& c) { R(c, 0); }
API k_LocalFree(Ctx& c) { R(c, 0); } API k_FormatMessageA(Ctx& c) { if (A4(c, 0) & 0x100) *(u64*)A(c, 4) = 0; else if (A(c, 4)) *(char*)A(c, 4) = 0; R(c, 0); }
API k_GetUserDefaultLangID(Ctx& c) { R(c, 0x409); } API k_GetUserGeoID(Ctx& c) { R(c, 244); } API k_IsWow64Process(Ctx& c) { *(u32*)A(c, 1) = 0; R(c, 1); } API k_GetStdHandle(Ctx& c) { R(c, 0); }
API k_RtlCaptureStackBackTrace(Ctx& c) { R(c, 0); }
void regKernel() {
#define K(n) apiSet(#n, k_##n)
  K(CloseHandle); K(CreateEventA); K(CreateSemaphoreA); K(CreateMutexA); K(SetEvent); K(ResetEvent); K(ReleaseSemaphore); K(ReleaseMutex); K(WaitForSingleObject); K(CreateThread); K(ResumeThread); K(ExitThread); K(GetExitCodeThread); K(GetCurrentThread); K(GetCurrentProcess); K(GetCurrentThreadId); K(GetCurrentProcessId); K(Sleep);
  K(InitializeCriticalSection); apiSet("InitializeCriticalSectionAndSpinCount", k_InitializeCriticalSection); apiSet("InitializeCriticalSectionEx", k_InitializeCriticalSection); K(DeleteCriticalSection); K(EnterCriticalSection); K(TryEnterCriticalSection); K(LeaveCriticalSection); K(InitOnceExecuteOnce); K(FlsAlloc); K(FlsFree); K(FlsGetValue); K(FlsSetValue);
  K(GetProcessHeap); K(HeapAlloc); K(HeapFree); K(HeapReAlloc); K(HeapSize); K(VirtualAlloc); K(VirtualFree); K(QueryPerformanceCounter); K(QueryPerformanceFrequency); K(GetTickCount64); K(GetSystemTimeAsFileTime); K(GetSystemTime); K(GetLocalTime); K(FileTimeToSystemTime); K(FileTimeToLocalFileTime); K(SystemTimeToFileTime);
  K(GetSystemInfo); apiSet("GetNativeSystemInfo", k_GetSystemInfo); K(GlobalMemoryStatusEx); K(GetVersionExA); K(GetProcessAffinityMask); K(GetLogicalProcessorInformation); K(IsProcessorFeaturePresent); K(MultiByteToWideChar); K(WideCharToMultiByte); K(GetStringTypeW); K(LCMapStringEx); K(GetCPInfo); apiSet("GetACP", k_1252); apiSet("GetOEMCP", k_437);
  K(CreateFileA); K(CreateFileW); K(ReadFile); K(WriteFile); K(SetFilePointerEx); K(SetFilePointer); K(GetFileSizeEx); K(FlushFileBuffers); K(GetFileType); K(GetFileAttributesA); K(FindFirstFileA); K(FindNextFileA); apiSet("FindClose", k_CloseHandle); K(GetFileInformationByHandle); K(CreateDirectoryA); K(SHCreateDirectoryExA); K(DeleteFileA); K(RemoveDirectoryA); K(MoveFileA); K(CopyFileA); K(GetDiskFreeSpaceExA);
  K(GetModuleFileNameA); K(GetModuleFileNameW); K(GetCurrentDirectoryA); K(GetTempPathA); K(GetLongPathNameA); K(ExpandEnvironmentStringsA); K(SHGetFolderPathA); K(GetLogicalDriveStringsA); K(GetLogicalDrives); K(GetDriveTypeA); K(GetCommandLineA); K(GetEnvironmentStringsW); K(GetStartupInfoW);
  apiSet("GetModuleHandleA", k_GetModuleHandle); K(GetModuleHandleW); K(GetModuleHandleExW); K(LoadLibraryA); K(LoadLibraryW); apiSet("LoadLibraryExW", k_LoadLibraryW); K(GetProcAddress); apiSet("EncodePointer", k_ptr); apiSet("DecodePointer", k_ptr); K(ExitProcess); K(TerminateProcess); apiSet("RtlPcToFileHeader", k_PcToHeader); K(RaiseException); apiSet("RtlUnwindEx", k_unwind); apiSet("OutputDebugStringA", k_ODSA); K(GetLastError); K(SetLastError);
  for (const char* n : {"SetThreadPriority", "SetThreadAffinityMask", "SetProcessAffinityMask", "SetFileTime", "SetFileAttributesA", "VerifyVersionInfoA", "SetThreadExecutionState", "IsValidCodePage", "SetStdHandle", "CancelIo", "FreeEnvironmentStringsW", "FreeLibrary"}) apiSet(n, k_one);
  for (const char* n : {"IsDebuggerPresent", "SetUnhandledExceptionFilter", "UnhandledExceptionFilter", "GetConsoleMode", "GetConsoleCP", "WriteConsoleW", "ReadConsoleW", "OutputDebugStringW", "RtlLookupFunctionEntry", "RtlVirtualUnwind", "RtlCaptureContext"}) apiSet(n, k_zero);
  apiSet("VerSetConditionMask", k_ptr); K(LocalFree); K(FormatMessageA); K(GetUserDefaultLangID); K(GetUserGeoID); K(IsWow64Process); K(GetStdHandle); K(RtlCaptureStackBackTrace);
}
