// Checks the local save and achievement store: contents survive a restart, repeats do not unlock twice, odd names are safe.
#include "../runtime/steamlocal.h"
#include <cstdio>
using namespace steamlocal; static int bad;
#define T(x) do { if (!(x)) { bad++; printf("FAILED: %s\n", #x); } } while (0)
int main(int n, char** a) { open(a[1]); bool on = true; uint32_t when = 0; if (a[2][0] == '1') { T(achGet("FIRST", &on) && !on); T(achSet("FIRST") && achSet("FIRST")); T(popNew() == "FIRST"); T(popNew().empty()); T(!achSet("") && !achSet("two words")); statSet("COUNT", 7); store(); T(fileWrite("SavedGames/Slot1/a.dat", "hello", 5)); T(fileWrite("SavedGames/Slot1/a.dat", "bye", 3)); T(fileWrite("../../escape", "x", 1)); }
  else { char b[9] = {}; int z = 0; uint32_t v = 0; T(achGet("FIRST", &on, &when) && on && when > 1700000000); T(popNew().empty()); T(statGet("COUNT", &v) && v == 7); T(fileCount() == 2); T(fileExists("savedgames/slot1/A.DAT") && fileSize("savedgames/slot1/a.dat") == 3); T(fileRead("savedgames/slot1/a.dat", b, 8) == 3 && !strcmp(b, "bye")); T(string(fileAt(1, &z)) == "savedgames/slot1/a.dat" && z == 3); long long t = fileTime("savedgames/slot1/a.dat"); T(t > time(0) - 60 && t <= time(0) + 1); T(!fileExists("nothing") && fileRead("nothing", b, 8) == 0); T(fileDelete("savedgames/slot1/a.dat") && fileCount() == 1); T(!std::filesystem::exists(std::filesystem::path(a[1]) / ".." / "escape")); }
  printf("part %s: %s\n", a[2], bad ? "FAILED" : "ok"); return bad; }
