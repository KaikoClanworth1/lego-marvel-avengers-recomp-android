// Command-line start, used for tests over adb: lar <gamedir> <userdir> <workdir> [--secs N] [--press N] [--shot ms]
#include "host.h"
#include <pthread.h>
#include <cstdlib>
int main(int ac, char** av) { if (ac < 4) { puts("usage: lar <gamedir> <userdir> <workdir>"); return 1; } HostCfg c; c.gameDir = av[1]; c.userDir = av[2]; c.workDir = av[3]; for (int i = 4; i < ac; i++) { std::string s = av[i]; if (s == "--check") c.check = true; else if (i + 1 < ac) { int v = atoi(av[++i]); if (s == "--secs") c.secs = v; else if (s == "--press") c.press = v; else if (s == "--shot") c.shot = v; } }
  pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 64 << 20); pthread_t t; pthread_create(&t, &a, [](void* p) -> void* { return (void*)(long)hostMain(*(HostCfg*)p); }, &c); void* r; pthread_join(t, &r); return (int)(long)r; }
