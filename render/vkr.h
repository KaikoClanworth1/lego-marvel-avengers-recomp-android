// Vulkan 1.1 renderer for the recompiled game. The game's graphics calls arrive as guest calls to addresses in
// [RT_API, RT_API + 16*VKR_SLOTS) and are handled directly from guest registers, so this works the same on Windows and Android.
#pragma once
#include <vector>
#include "../runtime/x64.h"
#define RT_API 0x144000000ull
enum { VKR_SLOTS = 32 * 128 };
extern void (*vkr_api[VKR_SLOTS])(Ctx&);
struct VkrConfig { const char* cacheDir; bool validate; void (*log)(const char*); void (*onPresent)(int frame); u64 (*output)(); bool screen = false; bool plainTex = false; u32 opt = ~0u; void* vulkan = 0; void (*noMemory)(const char* what) = 0; };   // noMemory: the phone gave no more memory even after vkr_trim; should not return
void vkr_window(void* nativeWindow);   // Android: the window to show frames in, or null when it goes away (the game then waits)
bool vkr_visible();
bool vkr_init(const VkrConfig&);
u64 vkr_device(); u64 vkr_context(); u64 vkr_swapchain(u32 w, u32 h, u32 dxgiFormat);
void vkr_saveCache();   // also happens by itself every 20 seconds when something new was built
void vkr_learn(const void* data, size_t size);   // pipelines to build ahead, in the format of recipes.bin   // also happens by itself every 20 seconds when something new was built
void vkr_learn(const void* data, size_t size);   // pipelines to build ahead, in the format of recipes.bin
bool vkr_read(std::vector<u8>& rgba, u32& w, u32& h);   // last presented picture, for tests
void vkr_record(int frames);   // writes the passes of the next frames to the log
void vkr_cull(int c);   // what is left out before drawing: 1 outside the view, 2 hidden behind other things, 3 both (as it starts), 0 nothing; +4 also switches small passes off (to compare); any time
void vkr_test(const char* shaders);   // measuring only: leaves out draws by pixel shader, "9bb161,3360c8"
void vkr_hud(bool on);   // the game's displays and texts are drawn at the screen's size while the world stays at the game's; any time
void vkr_light(int r);   // light and shadow worked out for every pixel (0), every second (1) or every fourth (2); edges and surfaces stay sharp; any time
void vkr_upscale(bool on);   // a picture smaller than the screen is enlarged by the upscaler instead of the display hardware; any time
void vkr_rate(int r);   // surfaces coloured once per 1, 2 or 4 pixels (0, 1, 2); any time, on any thread. No effect if the GPU cannot
void vkr_trim();   // gives picture memory that is not in use back to the system
struct VkrStats { u64 draws, passes, pipelines, sets, warnings; double gpuBusy, gpuWait; u64 memory; };   // seconds: GPU working, CPU waiting for the GPU
 VkrStats vkr_stats();
