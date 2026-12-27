// Which vertex shaders in a folder place their corners simply (see ShaderPlace)? Prints one line each.
#include "../render/dxbc.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
int main(int, char** a) { int n = 0, ok = 0, pull = 0; for (auto& e : std::filesystem::directory_iterator(a[1])) { auto f = e.path().filename().string(); if (f.compare(0, 3, "vs_")) continue; std::ifstream i(e.path(), std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(i)), {}); std::vector<uint32_t> s; ShaderInfo x; std::string er; dxbcToSpirv(b.data(), b.size(), s, x, er); n++; ok += x.place.ok; pull += x.place.pull >= 0; printf("%s %d %d %d %d\n", f.c_str(), x.place.ok, x.place.world, x.place.camera, x.place.pull); } fprintf(stderr, "%d shaders, %d simple, %d of them pulled\n", n, ok, pull); }
