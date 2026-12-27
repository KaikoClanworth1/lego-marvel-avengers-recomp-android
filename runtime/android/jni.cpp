// App entry points: starts the game on its own thread and passes it the screen and the controller state
#include "host.h"
#include <jni.h>
#include <android/native_window_jni.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <malloc.h>
#include "../live.h"
#define J(r, n) extern "C" __attribute__((visibility("default"))) JNIEXPORT r JNICALL Java_dev_recomp_lar_Main_##n
static std::string js(JNIEnv* e, jstring s) { const char* p = e->GetStringUTFChars(s, 0); std::string r = p; e->ReleaseStringUTFChars(s, p); return r; }
J(void, start)(JNIEnv* e, jclass, jstring g, jstring u, jstring w, jint sw, jint sh, jint secs, jint press, jint shot, jboolean snd) { static HostCfg c; c.gameDir = js(e, g); c.userDir = js(e, u); c.workDir = js(e, w); c.w = sw; c.h = sh; c.secs = secs; c.press = press; c.shot = shot; c.app = true; g_soundOn = snd; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 64 << 20); pthread_t t; pthread_create(&t, &a, [](void*) -> void* { hostMain(c); return 0; }, 0); }
J(void, surface)(JNIEnv* e, jclass, jobject s) { static ANativeWindow* cur; ANativeWindow* n = s ? ANativeWindow_fromSurface(e, s) : 0; vkr_window(n); if (cur) ANativeWindow_release(cur); cur = n; }
J(void, pad)(JNIEnv*, jclass, jint i, jboolean on, jint b, jint lt, jint rt, jint lx, jint ly, jint rx, jint ry) { Pad p; p.on = on; p.buttons = b; p.lt = lt; p.rt = rt; p.axis[0] = lx; p.axis[1] = ly; p.axis[2] = rx; p.axis[3] = ry; g_pad[i & 3] = p; }
J(jlong, rumble)(JNIEnv*, jclass) { return rumbleWait(); }
std::string newAchievement();
J(jstring, achievement)(JNIEnv* e, jclass) { return e->NewStringUTF(newAchievement().c_str()); }
J(void, size)(JNIEnv*, jclass, jint w, jint h) { g_wantSize = (u64)w << 32 | (u32)h; }
extern std::atomic<int> g_fps, g_saver;
J(void, tune)(JNIEnv*, jclass, jint fps, jint saver, jint rate) { vkr_cull((rate & 16 ? 0 : 3) | (rate & 32 ? 4 : 0)); rate &= 15; /* test runs only, 16: draws hidden things too, 32: small passes off */ int f = std::clamp((int)fps, 20, 60); if (f == g_fps && saver == g_saver) { vkr_rate(rate); return; } g_fps = f; g_saver = saver; vkr_rate(rate); hlog("tuned: %d pictures a second, processor %s, surfaces 1/%d", f, saver ? "saving" : "fast", rate == 2 ? 4 : rate + 1); }
J(void, light)(JNIEnv*, jclass, jint r) { vkr_light(r); }
J(void, driver)(JNIEnv* e, jclass, jstring lib, jstring dir, jstring name) { g_hookDir = js(e, lib); g_driverDir = js(e, dir); g_driverLib = js(e, name); }
J(jint, frames)(JNIEnv*, jclass) { return frames; }
J(void, hud)(JNIEnv*, jclass, jboolean on) { vkr_hud(on); }
J(void, sharp)(JNIEnv*, jclass, jboolean on) { vkr_upscale(on); }
J(void, trim)(JNIEnv*, jclass) { if (frames) vkr_trim(); mallopt(M_PURGE, 0); }
J(void, leave)(JNIEnv* e, jclass, jstring why) { std::string w = why ? js(e, why) : ""; quitSafe(why ? w.c_str() : 0); }
/** What the game uses: its own memory in RAM, plus what the graphics driver was asked for. In MB. */
static long usedMb() { long pages = 0, x; if (FILE* f = fopen("/proc/self/statm", "r")) { if (fscanf(f, "%ld %ld", &x, &pages) != 2) pages = 0; fclose(f); } return pages * (sysconf(_SC_PAGESIZE) / 1024) / 1024; }
J(void, note)(JNIEnv* e, jclass, jstring s) { hlog("%s; game %ld MB, graphics %llu MB", js(e, s).c_str(), usedMb(), (unsigned long long)(frames ? vkr_stats().memory >> 20 : 0)); }
// Text for the debug overlay; each call covers the time since the previous one
J(jstring, stats)(JNIEnv* e, jclass) { static double lt = 0, lc = 0; static int lf = 0; static VkrStats lv{}; timespec ts; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts); double c = ts.tv_sec + ts.tv_nsec * 1e-9, t = nowS(), d = t - lt; if (!frames) return e->NewStringUTF("starting"); auto v = vkr_stats(); int f = frames, n = f - lf; char b[200];
  static const int cores = (int)sysconf(_SC_NPROCESSORS_CONF); double cpu = (c - lc) / d; char mhz[24] = ""; if (int m = gpuMhz(false)) { static const int top = gpuMhz(true); snprintf(mhz, 24, " at %d%% speed", top ? m * 100 / top : 0); } snprintf(b, sizeof b, "%.0f fps   CPU %.0f%% (%.1f of %d cores)   GPU %.0f%%%s\n%.1f ms game  %.1f ms gpu  %.0f draws  %dx%d  %.1f GB", n / d, cpu * 100 / cores, cpu, cores, std::min(100., (v.gpuBusy - lv.gpuBusy) / d * 100), mhz, busyMs, n ? (v.gpuBusy - lv.gpuBusy) * 1000 / n : 0., n ? (double)(v.draws - lv.draws) / n : 0., hc.w, hc.h, usedMb() / 1024.); lt = t; lc = c; lf = f; lv = v; return e->NewStringUTF(b); }
