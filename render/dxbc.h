// Converts the game's D3D11 shaders (SM5 vertex and pixel) to SPIR-V 1.3 for Vulkan 1.1. Portable, no dependencies.
// Bindings: set 0 = constant buffers (vertex slot b -> b, pixel slot b -> 16+b)
//           set 1 = textures and samplers (pixel t -> t, s -> 32+s; vertex t -> 64+t, s -> 96+s)
// Spec constant 0 (vertex): bit n set = attribute n holds BGRA data bound as RGBA.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
struct ShaderInput { std::string sem; uint32_t index, reg, type; };   // type: 1 uint, 2 int, 3 float
// How a vertex shader places its corners, if that is simply: POSITION * object matrix * camera matrix. The matrices start at row 0 of constant buffers `world` and `camera`. Some shaders then pull the corner
// towards the eye by |row 2 of the object matrix| * x of row 15 of buffer `pull` (-1: none). Proven by running the shader's own instructions with random numbers, so any other shader gives ok = false.
struct ShaderPlace { bool ok = false; int world = 0, camera = 0, pull = -1; };
struct ShaderInfo { ShaderPlace place; bool pixel = false; std::vector<ShaderInput> inputs; uint32_t cbMask = 0, texMask = 0, smpMask = 0, inRegs = 0, outRegs = 0; uint32_t cbVecs[16] = {}; uint8_t texDim[32] = {}; bool writesDepth = false, kills = false; };
bool dxbcToSpirv(const void* data, size_t size, std::vector<uint32_t>& spv, ShaderInfo& info, std::string& err);

extern bool dxbcKeepNan;   // GPU can promise real NaN/Inf rules; D3D shaders rely on them
