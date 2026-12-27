// test_dxbc <dxbc dir> <spv dir>: converts every captured shader and reports failures
#include "../render/dxbc.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <iterator>
int main(int, char** v) { std::map<std::string, int> bad; int n = 0, ok = 0; std::filesystem::create_directories(v[2]); for (auto& e : std::filesystem::directory_iterator(v[1])) { std::ifstream f(e.path(), std::ios::binary); std::string d((std::istreambuf_iterator<char>(f)), {}); std::vector<uint32_t> s; ShaderInfo i; std::string err; n++; if (dxbcToSpirv(d.data(), d.size(), s, i, err)) { ok++; std::ofstream((std::filesystem::path(v[2]) / e.path().stem()).string() + ".spv", std::ios::binary).write((char*)s.data(), s.size() * 4); } else bad[err]++; } printf("converted %d of %d\n", ok, n); for (auto& b : bad) printf("  %dx %s\n", b.second, b.first.c_str()); }
