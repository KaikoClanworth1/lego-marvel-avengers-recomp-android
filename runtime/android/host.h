// Android host for the recompiled game. Outside calls arrive as guest calls to [HOST_API, HOST_API + 16*n) and are handled
// natively from guest registers: no Windows code and no translation layer is involved.
#pragma once
#include <vector>
#include "../../render/vkr.h"
#include <string>
#define HOST_API (RT_API + 16ull * VKR_SLOTS)
struct FnEnt { u32 rva; Fn fn; }; extern const FnEnt g_fns[]; extern const u32 g_nfns;
extern u32 T0, T1, imgSize;
template<class T> inline T ga(u64 a) { T v; memcpy(&v, (void*)a, sizeof v); return v; }
inline u64 A(Ctx& c, int i) { return i == 0 ? c.r[1] : i == 1 ? c.r[2] : i == 2 ? c.r[8] : i == 3 ? c.r[9] : ga<u64>(c.r[4] + 8 + 8 * i); }
inline u32 A4(Ctx& c, int i) { return (u32)A(c, i); }
inline const char* As(Ctx& c, int i) { return (const char*)A(c, i); }
inline void R(Ctx& c, u64 v) { c.r[0] = v; }
#define API static void
typedef void (*Api)(Ctx&);
u64 apiAddr(const char* name, Api f);                // makes an address the game can call
void apiSet(const char* name, Api f);                // registers an import by name ("Sleep", "XINPUT1_3.dll#2")
u64 apiFind(const char* name);                       // address for a name, 0 if unknown
void s_Dlc(Ctx& c);   // Steam: is this pack here (kernel.cpp)
u64 makeCom(const char* cls, int methods, const std::vector<std::pair<int, Api>>& f, void* self = 0);   // object with a method table; unlisted methods log once and return 0
void hlog(const char* f, ...); u64 nowMs(); double nowS(); u32 threadId();
u64 guest(u64 fn, u64 a = 0, u64 b = 0, u64 c = 0, u64 d = 0); void setErr(u32 e); void gtrace(Ctx& c, int max = 24);
[[noreturn]] void quit(int code); [[noreturn]] void quitSafe(const char* why);   // quitSafe: lets a save that is being written finish first; "memory" leaves a note for the start page
struct HostCfg { std::string gameDir, userDir, workDir; int secs = 0, press = 0, shot = 0, w = 1280, h = 720; bool check = false, app = false; }; extern HostCfg hc; extern int frames;
extern std::string g_hookDir, g_driverDir, g_driverLib;   // another graphics driver to use: where the app's own libraries are, the driver's folder (ending in /) and its file name; empty = the phone's driver
// player 1 is always there (touch), the others only with a controller
struct Pad { u16 buttons = 0; u8 lt = 0, rt = 0; s16 axis[4] = {}; bool on = false; }; extern Pad g_pad[4]; u64 rumbleWait(); extern bool g_soundOn;
void regKernel(); void regUser(); void regAudio();
void audioPump();
extern double busyMs;
int hostMain(HostCfg& cfg);

int gpuMhz(bool top);
