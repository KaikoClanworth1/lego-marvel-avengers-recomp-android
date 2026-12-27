// The game's saves (it writes them through Steam's cloud storage interface) and achievements, kept in a local folder.
// Nothing is sent to Steam; once the app has a Steam login, this folder is what gets synced.
// Method numbers follow the interface versions in the game's steam_api64.dll: STEAMREMOTESTORAGE 012 and STEAMUSERSTATS 011.
#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>
namespace steamlocal {
namespace fs = std::filesystem; typedef std::string string;
static std::recursive_mutex mx; static fs::path dir; static std::map<string, long long> unlocked; static std::map<string, uint32_t> stats; static uint32_t cbStats[3]; static uint64_t cbObj[3]; static bool wantStats, wantStored; static std::vector<string> newly;
static void (*note)(const char*) = [](const char*) {};
static void saveText(const char* name, const string& s) { fs::path t = dir / (string(name) + ".new"); FILE* f = fopen(t.string().c_str(), "wb"); if (!f) { note("cannot write Steam data"); return; } bool ok = fwrite(s.data(), 1, s.size(), f) == s.size(); ok &= !fclose(f); std::error_code e; if (ok) fs::rename(t, dir / name, e); if (!ok || e) note("cannot write Steam data"); }
static void open(const string& base) { std::lock_guard g(mx); if (!dir.empty()) return; dir = fs::path(base) / "steam"; std::error_code e; fs::create_directories(dir / "cloud", e); char n[200]; long long t; unsigned v;
  if (FILE* f = fopen((dir / "achievements.txt").string().c_str(), "r")) { while (fscanf(f, "%199s %lld", n, &t) == 2) unlocked[n] = t; fclose(f); } if (FILE* f = fopen((dir / "stats.txt").string().c_str(), "r")) { while (fscanf(f, "%199s %u", n, &v) == 2) stats[n] = v; fclose(f); } }
// cloud names may contain slashes and are not case sensitive
static fs::path path(const char* n) { string s; for (; n && *n; n++) { unsigned char c = (unsigned char)*n; if (c >= 'A' && c <= 'Z') c += 32; if (isalnum(c) || strchr("-_ ()", c) || (c == '.' && !s.empty())) s += (char)c; else { char b[4]; snprintf(b, 4, "%%%02x", c); s += b; } } return dir / "cloud" / (s.empty() ? "%" : s); }
static string unname(const string& s) { string r; for (size_t i = 0; i < s.size(); i++) if (s[i] == '%' && i + 2 < s.size()) { r += (char)strtoul(s.substr(i + 1, 2).c_str(), 0, 16); i += 2; } else r += s[i]; return r; }
static bool fileWrite(const char* n, const void* p, int size) { std::lock_guard g(mx); if (!n || size < 0) return false; fs::path d = path(n), t = d; t += ".new"; FILE* f = fopen(t.string().c_str(), "wb"); if (!f) { note("SAVE FAILED: cannot create the file"); return false; } bool ok = !size || fwrite(p, 1, size, f) == (size_t)size; ok &= !fclose(f); std::error_code e; if (ok) fs::rename(t, d, e); else fs::remove(t, e); if (!ok || e) { note("SAVE FAILED: disk full or not writable"); return false; } char b[300]; snprintf(b, 300, "saved %.200s, %d bytes", n, size); note(b); return true; }   // written beside the old one, then swapped, so a crash cannot leave half a save
static int fileRead(const char* n, void* p, int size) { std::lock_guard g(mx); FILE* f = fopen(path(n).string().c_str(), "rb"); if (!f || size <= 0) { if (f) fclose(f); return 0; } int r = (int)fread(p, 1, size, f); fclose(f); return r; }
static bool fileExists(const char* n) { std::lock_guard g(mx); std::error_code e; return fs::is_regular_file(path(n), e); }
static bool fileDelete(const char* n) { std::lock_guard g(mx); std::error_code e; return fs::remove(path(n), e); }
static int fileSize(const char* n) { std::lock_guard g(mx); std::error_code e; auto s = fs::file_size(path(n), e); return e ? 0 : (int)s; }
static long long fileTime(const char* n) { std::lock_guard g(mx); std::error_code e; auto t = fs::last_write_time(path(n), e); if (e) return 0; return (long long)time(0) - std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - t).count(); }
static std::vector<string> files() { std::vector<string> v; std::error_code e; for (auto& x : fs::directory_iterator(dir / "cloud", e)) { string s = x.path().filename().string(); if (s.size() < 4 || s.compare(s.size() - 4, 4, ".new")) v.push_back(s); } std::sort(v.begin(), v.end()); return v; }
static int fileCount() { std::lock_guard g(mx); return (int)files().size(); }
static const char* fileAt(int i, int* size) { std::lock_guard g(mx); static thread_local string s; auto v = files(); if (i < 0 || i >= (int)v.size()) { if (size) *size = 0; return ""; } s = unname(v[i]); if (size) *size = fileSize(s.c_str()); return s.c_str(); }
static void keep() { string s; for (auto& a : unlocked) s += a.first + " " + std::to_string(a.second) + "\n"; saveText("achievements.txt", s); s.clear(); for (auto& a : stats) s += a.first + " " + std::to_string(a.second) + "\n"; saveText("stats.txt", s); }
static std::vector<string> known;   // every achievement the game asked about, in its own order
static bool achGet(const char* n, bool* on, uint32_t* when = 0) { std::lock_guard g(mx); if (!n || !*n) return false; if (std::find(known.begin(), known.end(), n) == known.end()) known.push_back(n); auto i = unlocked.find(n); bool h = i != unlocked.end(); if (on) *on = h; if (when) *when = h ? (uint32_t)i->second : 0; return true; }
static bool achSet(const char* n) { std::lock_guard g(mx); if (!n || !*n || strpbrk(n, " \r\n\t")) return false; if (unlocked.emplace(n, (long long)time(0)).second) { newly.push_back(n); keep(); note((string("ACHIEVEMENT unlocked: ") + n).c_str()); } return true; }
static bool achClear(const char* n) { std::lock_guard g(mx); if (n && unlocked.erase(n)) keep(); return true; }
static bool statGet(const char* n, uint32_t* v) { std::lock_guard g(mx); if (!n || !v) return false; auto i = stats.find(n); *v = i == stats.end() ? 0 : i->second; return true; }
static bool statSet(const char* n, uint32_t v) { std::lock_guard g(mx); if (!n || !*n || strpbrk(n, " \r\n\t")) return false; stats[n] = v; return true; }
static bool store() { std::lock_guard g(mx); keep(); wantStored = true; return true; }
static bool request() { std::lock_guard g(mx); wantStats = true; return true; }
static const char* achText(const char* n, const char* key) { std::lock_guard g(mx); return n && key && !strcmp(key, "name") ? n : key && !strcmp(key, "hidden") ? "0" : ""; }   // the real titles come from Steam after login
static string popNew() { std::lock_guard g(mx); if (newly.empty()) return ""; string s = newly.front(); newly.erase(newly.begin()); return s; }   // for the on-screen message
// callbacks: 1101 statistics received, 1102 statistics stored. The object is Steam's CCallback: method table, flags at 8, id at 12
static void reg(uint64_t obj, int id) { std::lock_guard g(mx); if (id == 1101 || id == 1102) { cbObj[id - 1101] = obj; *(uint8_t*)(obj + 8) |= 1; } *(int*)(obj + 12) = id; }
static void unreg(uint64_t obj) { std::lock_guard g(mx); for (auto& o : cbObj) if (o == obj) o = 0; *(uint8_t*)(obj + 8) &= ~1; }
template<class F> static void run(F call) { static thread_local uint64_t d[3]; for (int k = 0; k < 2; k++) { uint64_t o; { std::lock_guard g(mx); bool& w = k ? wantStored : wantStats; o = cbObj[k]; if (!w || !o) continue; w = false; } d[0] = 405310; d[1] = 1; d[2] = 0x0110000100000001ull; call((*(uint64_t**)o)[1], o, (uint64_t)d); } }
}
