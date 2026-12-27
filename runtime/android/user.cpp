#include <sys/stat.h>
// Window, display, controller, Steam stand-ins, registry and shader information
#include "host.h"
#include "../live.h"
#include "../steamlocal.h"
#include <deque>
#include <map>
#include <mutex>
#include <condition_variable>
#include <strings.h>
using std::string; using std::vector; bool startVulkan(); u64 xaudioCreate(); u64 xaudioFx();
Pad g_pad[4];
static void wstr(u64 p, const char* s, int n) { u16* o = (u16*)p; int i = 0; for (; s[i] && i < n - 1; i++) o[i] = s[i]; o[i] = 0; }
API k_zero(Ctx& c) { R(c, 0); } API k_one(Ctx& c) { R(c, 1); } API k_fail(Ctx& c) { R(c, 0x80004005); }
// ---- window: one full-screen surface that is always in front
static u64 wproc; struct Msg { u32 m; u64 w, l; }; static std::deque<Msg> q; static std::mutex qm; static const u64 HWND_ = 0x10; static u64 wlong[8];
static u64 send(u32 m, u64 w, u64 l) { return wproc ? guest(wproc, HWND_, m, w, l) : 0; }
API u_RegisterClassExA(Ctx& c) { wproc = ga<u64>(A(c, 0) + 8); R(c, 0xc001); }
API u_CreateWindowExA(Ctx& c) { u64 cs[10] = {A(c, 11)}; send(0x81, 0, (u64)cs); send(1, 0, (u64)cs); hlog("window ready"); R(c, HWND_); }
API u_ShowWindow(Ctx& c) { send(0x18, 1, 0); send(0x1c, 1, 0); send(6, 1, 0); send(7, 0, 0); send(5, 0, (u64)hc.h << 16 | hc.w); R(c, 0); }
API u_DefWindowProcA(Ctx& c) { R(c, A4(c, 1) == 0x81); } API u_PostMessageA(Ctx& c) { std::lock_guard g(qm); q.push_back({A4(c, 1), A(c, 2), A(c, 3)}); R(c, 1); } API u_SendMessageA(Ctx& c) { R(c, send(A4(c, 1), A(c, 2), A(c, 3))); }
/** Windows tells a game that a device was plugged in or out (WM_DEVICECHANGE); this game looks for controllers only then. */
static void padsChanged() { static u32 had = 1; u32 on = 1; for (int i = 1; i < 4; i++) on |= g_pad[i].on << i; if (on == had) return; had = on; std::lock_guard g(qm); q.push_back({0x219, 7, 0}); }
void shapeMargin(); API u_PeekMessageA(Ctx& c) { shapeMargin(); padsChanged(); if (g_wantSize && frames > 60) { u64 want = g_wantSize; u32 w = hc.w, h = hc.h; hc.w = (int)(want >> 32); hc.h = (int)(u32)want; double t = nowS(); u64 a0 = c.r[1], a1 = c.r[2], a2 = c.r[8], a3 = c.r[9]; int r = liveSize(IMG, [](u64 f, u64 a, u64 b, u64 d, u64 e) { return guest(f, a, b, d, e); }); if (r < 0) { hc.w = w; hc.h = h; } hlog("picture size %dx%d: %s, %.0f ms", (int)(want >> 32), (int)(u32)want, r > 0 ? "changed" : r ? "not possible" : "already so", (nowS() - t) * 1000); c.r[1] = a0; c.r[2] = a1; c.r[8] = a2; c.r[9] = a3; } std::lock_guard g(qm); if (q.empty()) return R(c, 0); u64 p = A(c, 0); memset((void*)p, 0, 48); *(u64*)p = HWND_; *(u32*)(p + 8) = q.front().m; *(u64*)(p + 16) = q.front().w; *(u64*)(p + 24) = q.front().l; if (A4(c, 4) & 1) q.pop_front(); R(c, 1); }
API u_DispatchMessageA(Ctx& c) { u64 p = A(c, 0); R(c, send(ga<u32>(p + 8), ga<u64>(p + 16), ga<u64>(p + 24))); }
API u_rect(Ctx& c) { s32* r = (s32*)A(c, 1); r[0] = r[1] = 0; r[2] = hc.w; r[3] = hc.h; R(c, 1); } API u_hwnd(Ctx& c) { R(c, HWND_); }
API u_GetSystemMetrics(Ctx& c) { u32 i = A4(c, 0); R(c, i == 0 || i == 78 ? hc.w : i == 1 || i == 79 ? hc.h : i == 80 ? 1 : 0); }
API u_EnumDisplayMonitors(Ctx& c) { static s32 r[4]; r[2] = hc.w; r[3] = hc.h; guest(A(c, 2), 0x20, 0, (u64)r, A(c, 3)); R(c, 1); }
API u_GetMonitorInfoA(Ctx& c) { u32* p = (u32*)A(c, 1); u32 n = p[0]; memset(p + 1, 0, 36); p[3] = p[7] = hc.w; p[4] = p[8] = hc.h; p[9] = 1; if (n >= 72) strcpy((char*)(p + 10), "\\\\.\\DISPLAY1"); R(c, 1); }
API u_EnumDisplayDevicesA(Ctx& c) { if (A4(c, 1)) return R(c, 0); u64 p = A(c, 2); u32 n = ga<u32>(p); memset((void*)(p + 4), 0, n - 4); strcpy((char*)p + 4, "\\\\.\\DISPLAY1"); strcpy((char*)p + 36, "Display"); *(u32*)(p + 164) = 5; R(c, 1); }
API u_EnumDisplaySettingsA(Ctx& c) { u32 i = A4(c, 1); if (i && i < 0xfffffff0) return R(c, 0); u64 p = A(c, 2); *(u32*)(p + 104) = 32; *(u32*)(p + 108) = hc.w; *(u32*)(p + 112) = hc.h; *(u32*)(p + 120) = 60; R(c, 1); }
API u_GetKeyboardLayout(Ctx& c) { R(c, 0x4090409); } API u_GetKeyboardLayoutNameA(Ctx& c) { strcpy((char*)A(c, 0), "00000409"); R(c, 1); } API u_GetWindowThreadProcessId(Ctx& c) { R(c, 4); }
API u_GetRawInputDeviceList(Ctx& c) { if (u64 p = A(c, 1)) *(u32*)p = 0; R(c, 0); } API u_GetRegisteredRawInputDevices(Ctx& c) { if (u64 p = A(c, 1)) *(u32*)p = 0; R(c, 0); }
API u_GetWindowLong(Ctx& c) { R(c, 0); }
API u_MessageBoxA(Ctx& c) { hlog("MESSAGE BOX [%s] %s", As(c, 2) ? As(c, 2) : "", As(c, 1) ? As(c, 1) : ""); gtrace(c); R(c, 1); }
// ---- controller
// Test runs only (a time limit is set): work/pad.txt drives the controller. Lines "from-second to-second buttons(hex) lx ly rx ry"; the file may change while the game runs.
static void padScript(Pad& p) { struct Ln { double a, b; unsigned btn; float x[4]; }; static std::vector<Ln> v; static u64 last = 0; static timespec was{}; u64 n = nowMs(); if (n - last > 200) { last = n; string f = hc.workDir + "/pad.txt"; struct stat st; if (!stat(f.c_str(), &st) && memcmp(&st.st_mtim, &was, sizeof was)) { was = st.st_mtim; std::vector<Ln> w; if (FILE* h = fopen(f.c_str(), "r")) { char l[200]; while (fgets(l, 200, h)) { Ln x{}; if (*l != '#' && sscanf(l, "%lf %lf %x %f %f %f %f", &x.a, &x.b, &x.btn, x.x, x.x + 1, x.x + 2, x.x + 3) >= 3) w.push_back(x); } fclose(h); } if (v.empty()) hlog("following the button script"); v = w; } }
  double t = n / 1000.; for (auto& x : v) if (t >= x.a && t < x.b) { p.buttons |= x.btn; for (int k = 0; k < 4; k++) if (x.x[k]) p.axis[k] = (s16)(x.x[k] * 32000); } }
static bool noPad(u32 i) { return i > 3 || (i && !g_pad[i].on); }
API x_GetState(Ctx& c) { u32 i = A4(c, 0); if (noPad(i)) return R(c, 1167); u8* o = (u8*)A(c, 1); memset(o, 0, 16); Pad p = g_pad[i]; if (hc.secs && !i) padScript(p); if (hc.press && !i && nowMs() > (u64)hc.press * 1000) { u64 k = nowMs() % 4000; p.buttons |= k < 150 ? 0x1000 : k >= 1000 && k < 1150 ? 0x8000 : k >= 2000 && k < 2150 ? 0x10 : 0; } static u32 pk[4]; static Pad last[4]; if (memcmp(&last[i], &p, sizeof p)) { last[i] = p; pk[i]++; } *(u32*)o = pk[i]; *(u16*)(o + 4) = p.buttons; o[6] = p.lt; o[7] = p.rt; memcpy(o + 8, p.axis, 8); R(c, 0); }
/** Motors: the game's thread notes a change, a thread of the app waits for it and passes it on. */
static std::mutex rumM; static std::condition_variable rumC; static u32 rumNow[4], rumTold[4];
u64 rumbleWait() { std::unique_lock l(rumM); for (;;) { for (u32 i = 0; i < 4; i++) if (rumNow[i] != rumTold[i]) { rumTold[i] = rumNow[i]; return (u64)i << 32 | rumNow[i]; } rumC.wait(l); } }
API x_SetState(Ctx& c) { u32 i = A4(c, 0); if (noPad(i)) return R(c, 1167); u16* m = (u16*)A(c, 1); u32 v = (u32)m[0] << 16 | m[1]; { std::lock_guard g(rumM); if (rumNow[i] == v) return R(c, 0); rumNow[i] = v; } rumC.notify_one(); R(c, 0); }
API x_GetCaps(Ctx& c) { if (noPad(A4(c, 0))) return R(c, 1167); u8* o = (u8*)A(c, 2); memset(o, 0, 20); o[0] = 1; o[1] = 1; *(u16*)(o + 4) = 0xf3ff; o[6] = o[7] = 255; memset(o + 8, 0xff, 8); R(c, 0); }
// ---- registry, COM, misc
API a_RegOpenKeyExA(Ctx& c) { if (u64 p = A(c, 4)) *(u64*)p = 0; R(c, 2); } API a_RegQueryValueExA(Ctx& c) { R(c, 2); } API a_denied(Ctx& c) { R(c, 5); }
API a_GetUserNameA(Ctx& c) { u64 n = A(c, 1); strcpy((char*)A(c, 0), "Player"); *(u32*)n = 7; R(c, 1); }
API o_CoCreateInstance(Ctx& c) { u32 id = ga<u32>(A(c, 0)); u64 out = A(c, 4); *(u64*)out = 0; if (id == 0x5a508685 || id == 0xdb05ea35) { *(u64*)out = xaudioCreate(); return R(c, 0); } if (id == 0x6a93130e || id == 0xcac1105f) { *(u64*)out = xaudioFx(); return R(c, 0); } hlog("CoCreateInstance %08x not provided", id); R(c, 0x80040154); }
API o_CoCreateGuid(Ctx& c) { arc4random_buf((void*)A(c, 0), 16); R(c, 0); }
API o_SysAllocString(Ctx& c) { u16* s = (u16*)A(c, 0); if (!s) return R(c, 0); u32 n = 0; while (s[n]) n++; u32* p = (u32*)malloc(n * 2 + 10); p[1] = n * 2; memcpy(p + 2, s, n * 2 + 2); R(c, (u64)(p + 2)); } API o_SysFreeString(Ctx& c) { if (u64 p = A(c, 0)) free((u32*)p - 2); }
API p_GetProcessMemoryInfo(Ctx& c) { u64 p = A(c, 1); u32 n = A4(c, 2); memset((void*)p, 0, n); *(u32*)p = n; R(c, 1); }
// ---- Steam stand-ins until the app has its own Steam login. Nothing is sent anywhere.
template<int M> void unusedSteam(Ctx& c) { R(c, 0); }
API s_GetSteamID(Ctx& c) { u64 p = A(c, 1); *(u64*)p = 0x0110000100000001ull; R(c, p); } API s_AppId(Ctx& c) { R(c, 405310); } API s_Lang(Ctx& c) { static char l[] = "english"; R(c, (u64)l); } API s_Name(Ctx& c) { static char l[] = "Player"; R(c, (u64)l); }
namespace sl = steamlocal; static const char* cs(Ctx& c, int i) { return (const char*)A(c, i); }
API rs_Write(Ctx& c) { R(c, sl::fileWrite(cs(c, 1), (void*)A(c, 2), (int)A(c, 3))); } API rs_Read(Ctx& c) { R(c, (u32)sl::fileRead(cs(c, 1), (void*)A(c, 2), (int)A(c, 3))); } API rs_Delete(Ctx& c) { R(c, sl::fileDelete(cs(c, 1))); } API rs_Exists(Ctx& c) { R(c, sl::fileExists(cs(c, 1))); }
API rs_Size(Ctx& c) { R(c, (u32)sl::fileSize(cs(c, 1))); } API rs_Time(Ctx& c) { R(c, sl::fileTime(cs(c, 1))); } API rs_Count(Ctx& c) { R(c, (u32)sl::fileCount()); } API rs_At(Ctx& c) { R(c, (u64)sl::fileAt((int)A(c, 1), (int*)A(c, 2))); } API rs_Quota(Ctx& c) { *(int*)A(c, 1) = *(int*)A(c, 2) = 100 << 20; R(c, 1); }
API us_Request(Ctx& c) { R(c, sl::request()); } API us_Get(Ctx& c) { R(c, sl::achGet(cs(c, 1), (bool*)A(c, 2))); } API us_GetT(Ctx& c) { R(c, sl::achGet(cs(c, 1), (bool*)A(c, 2), (u32*)A(c, 3))); } API us_Set(Ctx& c) { R(c, sl::achSet(cs(c, 1))); } API us_Clear(Ctx& c) { R(c, sl::achClear(cs(c, 1))); } API us_Store(Ctx& c) { R(c, sl::store()); }
API us_Text(Ctx& c) { R(c, (u64)sl::achText(cs(c, 1), cs(c, 2))); }
API us_StatG(Ctx& c) { R(c, sl::statGet(cs(c, 1), (u32*)A(c, 2))); } API us_StatF(Ctx& c) { u32 v; memcpy(&v, &c.x[2], 4); R(c, sl::statSet(cs(c, 1), v)); } API us_StatI(Ctx& c) { R(c, sl::statSet(cs(c, 1), (u32)A(c, 2))); }   // MSVC lists overloads backwards: float first, then integer
API s_Reg(Ctx& c) { sl::reg(A(c, 0), (int)A(c, 1)); R(c, 0); } API s_Unreg(Ctx& c) { sl::unreg(A(c, 0)); R(c, 0); } API s_Run(Ctx& c) { sl::run([](u64 f, u64 o, u64 d) { guest(f, o, d); }); R(c, 0); }
template<int K> void s_obj(Ctx& c) { static u64 o = K == 0 ? makeCom("SteamUser", 60, {{0, k_one}, {1, k_one}, {2, s_GetSteamID}, {13, k_zero}}) : K == 1 ? makeCom("SteamUtils", 60, {{9, s_AppId}}) : K == 2 ? makeCom("SteamApps", 60, {{0, k_one}, {4, s_Lang}, {5, s_Lang}, {6, s_Dlc}, {7, s_Dlc}}) : K == 3 ? makeCom("SteamFriends", 90, {{0, s_Name}, {7, s_Name}}) : K == 4 ? makeCom("SteamUserStats", 80, {{0, us_Request}, {1, us_StatG}, {2, us_StatG}, {3, us_StatF}, {4, us_StatI}, {6, us_Get}, {7, us_Set}, {8, us_Clear}, {9, us_GetT}, {10, us_Store}, {12, us_Text}, {13, k_one}}) : makeCom("SteamRemoteStorage", 80, {{0, rs_Write}, {1, rs_Read}, {2, k_one}, {3, rs_Delete}, {10, rs_Exists}, {11, rs_Exists}, {12, rs_Size}, {13, rs_Time}, {15, rs_Count}, {16, rs_At}, {17, rs_Quota}, {18, k_one}, {19, k_one}}); R(c, o); }
// ---- display adapter and swap chain
API g_ref(Ctx& c) { R(c, 1); } API g_none(Ctx& c) { if (u64 p = A(c, 2)) *(u64*)p = 0; R(c, 0x80004002); }
API out_GetDesc(Ctx& c) { u64 p = A(c, 1); memset((void*)p, 0, 96); wstr(p, "\\\\.\\DISPLAY1", 32); *(u32*)(p + 72) = hc.w; *(u32*)(p + 76) = hc.h; *(u32*)(p + 80) = 1; *(u32*)(p + 84) = 1; *(u64*)(p + 88) = 0x20; R(c, 0); }
API out_Modes(Ctx& c) { static u32 m[][2] = {{854, 480}, {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {0, 0}}; const u32 N = 6; if (!m[5][0]) { bool usual = false; for (u32 i = 0; i < 5; i++) usual |= m[i][0] == (u32)hc.w && m[i][1] == (u32)hc.h; if (!usual) { g_freeMode[0] = hc.w; g_freeMode[1] = hc.h; } m[5][0] = g_freeMode[0]; m[5][1] = g_freeMode[1]; } u32 f = A4(c, 1); u32* n = (u32*)A(c, 3); u32* d = (u32*)A(c, 4); if (d) for (u32 i = 0; i < *n && i < N; i++) { u32 v[7] = {m[i][0], m[i][1], 60, 1, f, 1, 0}; memcpy(d + i * 7, v, 28); } *n = N; R(c, 0); }
API out_Match(Ctx& c) { memcpy((void*)A(c, 2), (void*)A(c, 1), 28); u32* d = (u32*)A(c, 2); if (!d[0]) { d[0] = hc.w; d[1] = hc.h; } if (!d[2]) { d[2] = 60; d[3] = 1; } if (!d[4]) d[4] = 28; R(c, 0); }
u64 dxgiOutput() { static u64 o = makeCom("DxgiOutput", 24, {{0, g_none}, {1, g_ref}, {2, g_ref}, {7, out_GetDesc}, {8, out_Modes}, {9, out_Match}, {10, k_zero}}); return o; }
API ad_Outputs(Ctx& c) { u64 p = A(c, 2); *(u64*)p = A4(c, 1) ? 0 : dxgiOutput(); R(c, A4(c, 1) ? 0x887A0002 : 0); } API ad_GetDesc(Ctx& c) { u64 p = A(c, 1); memset((void*)p, 0, 304); wstr(p, "Vulkan", 128); *(u32*)(p + 256) = 0x5143; *(u32*)(p + 260) = 1; *(u64*)(p + 272) = 2ull << 30; *(u64*)(p + 288) = 2ull << 30; *(u32*)(p + 296) = 1; R(c, 0); }
API ad_Check(Ctx& c) { if (u64 p = A(c, 2)) *(u64*)p = 0x000a000000000000ull; R(c, 0); }
static u64 adapter() { static u64 o = makeCom("DxgiAdapter", 24, {{0, g_none}, {1, g_ref}, {2, g_ref}, {7, ad_Outputs}, {8, ad_GetDesc}, {9, ad_Check}, {10, ad_GetDesc}}); return o; }
API f_Adapters(Ctx& c) { u64 p = A(c, 2); *(u64*)p = A4(c, 1) ? 0 : adapter(); R(c, A4(c, 1) ? 0x887A0002 : 0); } API f_Swap(Ctx& c) { u32* d = (u32*)A(c, 2); hlog("Vulkan picture %ux%u format %u", d[0], d[1], d[4]); *(u64*)A(c, 3) = vkr_swapchain(d[0], d[1], d[4]); R(c, 0); }
API f_Create(Ctx& c) { static u64 o = makeCom("DxgiFactory", 24, {{0, g_none}, {1, g_ref}, {2, g_ref}, {7, f_Adapters}, {8, k_zero}, {10, f_Swap}, {12, f_Adapters}}); *(u64*)A(c, 1) = o; R(c, 0); }
API d_Create(Ctx& c) { u32* l = (u32*)A(c, 4); u32 n = A4(c, 5); u64 d = A(c, 7), ol = A(c, 8), cx = A(c, 9); if (l && n && l[0] > 0xb000) return R(c, 0x80070057); if (ol) *(u32*)ol = 0xb000; if (!d) return R(c, 1); if (!startVulkan()) { hlog("Vulkan could not start"); return R(c, 0x80004005); } *(u64*)d = vkr_device(); if (cx) *(u64*)cx = vkr_context(); R(c, 0); }
// ---- shader information (D3DReflect), read from the shader's own signature and resource chunks
struct Refl { vector<u8> d; const u8 *rdef = 0, *isgn = 0, *osgn = 0, *shex = 0; int ref = 1; };
#define U4(p) (*(const u32*)(p))
static Refl* rf(Ctx& c) { return (Refl*)ga<u64>(A(c, 0) + 8); }
API r_Release(Ctx& c) { u64 o = A(c, 0); Refl* r = rf(c); if (--r->ref <= 0) { delete r; free((void*)o); return R(c, 0); } R(c, r->ref); } API r_AddRef(Ctx& c) { R(c, ++rf(c)->ref); }
API r_Desc(Ctx& c) { Refl* r = rf(c); u32* o = (u32*)A(c, 1); memset(o, 0, 160); if (r->shex) o[0] = U4(r->shex); static char cr[] = "x"; *(u64*)(o + 2) = (u64)cr; if (r->rdef) { o[5] = U4(r->rdef); o[6] = U4(r->rdef + 8); } if (r->isgn) o[7] = U4(r->isgn); if (r->osgn) o[8] = U4(r->osgn); R(c, 0); }
static void sig(Ctx& c, const u8* s, bool out) { u32 i = A4(c, 1); u64 o = A(c, 2); if (!s || i >= U4(s)) return R(c, 0x80070057); const u8* e = s + 8 + i * 24; memset((void*)o, 0, 32); *(u64*)o = (u64)(s + U4(e)); u32 sv = U4(e + 8); if (out && !sv && !strcasecmp((char*)s + U4(e), "SV_Target")) sv = 64; *(u32*)(o + 8) = U4(e + 4); *(u32*)(o + 12) = U4(e + 16); *(u32*)(o + 16) = sv; *(u32*)(o + 20) = U4(e + 12); *(u8*)(o + 24) = e[20]; *(u8*)(o + 25) = e[21]; R(c, 0); }
API r_In(Ctx& c) { sig(c, rf(c)->isgn, false); } API r_Out(Ctx& c) { sig(c, rf(c)->osgn, true); }
static void bindOut(const u8* r, const u8* e, u64 o) { *(u64*)o = (u64)(r + U4(e)); u32* p = (u32*)(o + 8); p[0] = U4(e + 4); p[1] = U4(e + 20); p[2] = U4(e + 24); p[3] = U4(e + 28); p[4] = U4(e + 8); p[5] = U4(e + 12); p[6] = U4(e + 16); }
API r_Bind(Ctx& c) { const u8* r = rf(c)->rdef; u32 i = A4(c, 1); if (!r || i >= U4(r + 8)) return R(c, 0x80070057); bindOut(r, r + U4(r + 12) + i * 32, A(c, 2)); R(c, 0); }
API r_BindName(Ctx& c) { const u8* r = rf(c)->rdef; const char* n = As(c, 1); if (r) for (u32 i = 0; i < U4(r + 8); i++) { const u8* e = r + U4(r + 12) + i * 32; if (!strcmp((char*)r + U4(e), n)) { bindOut(r, e, A(c, 2)); return R(c, 0); } } R(c, 0x80070057); }
API d_Reflect(Ctx& c) { const u8* s = (u8*)A(c, 0); u64 n = A(c, 1); if (n < 32 || U4(s) != 0x43425844) return R(c, 0x80070057); Refl* r = new Refl; r->d.assign(s, s + n); const u8* d = r->d.data(); for (u32 i = 0; i < U4(d + 28); i++) { const u8* k = d + U4(d + 32 + i * 4); u32 t = U4(k); const u8* b = k + 8; if (t == 0x46454452) r->rdef = b; else if (t == 0x4e475349) r->isgn = b; else if (t == 0x4e47534f) r->osgn = b; else if (t == 0x58454853 || t == 0x52444853) r->shex = b; } *(u64*)A(c, 3) = makeCom("ShaderReflection", 24, {{1, r_AddRef}, {2, r_Release}, {3, r_Desc}, {6, r_Bind}, {7, r_In}, {8, r_Out}, {11, r_BindName}}, r); R(c, 0); }

API di_NoDevice(Ctx& c) { if (u64 p = A(c, 2)) *(u64*)p = 0; R(c, 0x80040154); } API di_Create(Ctx& c) { *(u64*)A(c, 3) = makeCom("DirectInput", 12, {{1, g_ref}, {2, g_ref}, {3, di_NoDevice}, {4, k_zero}}); R(c, 0); }   // no devices: controllers come through XInput
void regUser() {
#define U(n) apiSet(#n, u_##n)
  U(RegisterClassExA); U(CreateWindowExA); U(ShowWindow); U(DefWindowProcA); U(PostMessageA); U(SendMessageA); U(PeekMessageA); U(DispatchMessageA); apiSet("GetClientRect", u_rect); apiSet("GetWindowRect", u_rect); for (const char* n : {"GetForegroundWindow", "GetDesktopWindow", "SetFocus", "WindowFromPoint"}) apiSet(n, u_hwnd); U(GetSystemMetrics); U(EnumDisplayMonitors); U(GetMonitorInfoA); U(EnumDisplayDevicesA); U(EnumDisplaySettingsA); U(GetKeyboardLayout); U(GetKeyboardLayoutNameA); U(GetWindowThreadProcessId); U(GetRawInputDeviceList); U(GetRegisteredRawInputDevices); U(MessageBoxA);
  for (const char* n : {"AdjustWindowRect", "ClientToScreen", "ScreenToClient", "SetWindowPos", "SetWindowTextA", "UpdateWindow", "TranslateMessage", "RegisterRawInputDevices", "SetForegroundWindow", "ClipCursor", "SystemParametersInfoA", "IsWindowVisible", "DestroyWindow", "LoadCursorA", "LoadIconA", "SetCursor", "TrackMouseEvent", "ReleaseDC", "EnumWindows", "SteamAPI_Init"}) apiSet(n, k_one);
  for (const char* n : {"SetWindowLongA", "SetWindowLongPtrA", "GetWindowLongA", "GetWindowLongPtrA", "ShowCursor", "MapVirtualKeyExA", "ToUnicodeEx", "GetRawInputDeviceInfoA", "GetRawInputData", "IsIconic", "PostQuitMessage", "MonitorFromWindow", "SteamAPI_RestartAppIfNecessary", "SteamAPI_Shutdown", "CoInitialize", "CoInitializeEx", "CoUninitialize", "CoSetProxyBlanket", "CoTaskMemFree", "RegCloseKey", "EnumProcessModules", "GetModuleBaseNameA", "GetModuleFileNameExA", "InternetOpenA", "MiniDumpWriteDump", "SymInitialize"}) apiSet(n, k_zero);
  apiSet("XINPUT1_3.dll#2", x_GetState); apiSet("XINPUT1_3.dll#3", x_SetState); apiSet("XINPUT1_3.dll#4", x_GetCaps); apiSet("RegOpenKeyExA", a_RegOpenKeyExA); apiSet("RegQueryValueExA", a_RegQueryValueExA); apiSet("RegCreateKeyExA", a_denied); apiSet("RegSetValueExA", a_denied); apiSet("GetUserNameA", a_GetUserNameA); apiSet("CoCreateInstance", o_CoCreateInstance); apiSet("CoCreateGuid", o_CoCreateGuid); apiSet("OLEAUT32.dll#2", o_SysAllocString); apiSet("OLEAUT32.dll#6", o_SysFreeString); apiSet("GetProcessMemoryInfo", p_GetProcessMemoryInfo);
  sl::note = [](const char* m) { hlog("%s", m); }; sl::open(hc.userDir); apiSet("SteamAPI_RegisterCallback", s_Reg); apiSet("SteamAPI_UnregisterCallback", s_Unreg); apiSet("SteamAPI_RunCallbacks", s_Run);
  apiSet("SteamUser", s_obj<0>); apiSet("SteamUtils", s_obj<1>); apiSet("SteamApps", s_obj<2>); apiSet("SteamFriends", s_obj<3>); apiSet("SteamUserStats", s_obj<4>); apiSet("SteamRemoteStorage", s_obj<5>);
  apiSet("DirectInput8Create", di_Create); apiSet("CreateDXGIFactory", f_Create); apiSet("CreateDXGIFactory1", f_Create); apiSet("D3D11CreateDevice", d_Create); apiSet("D3DReflect", d_Reflect); apiSet("WS2_32.dll#115", a_denied);
}

std::string newAchievement() { return steamlocal::popNew(); }
