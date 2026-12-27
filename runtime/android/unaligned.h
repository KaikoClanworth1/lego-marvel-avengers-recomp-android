// Finishes load-acquire / store-release instructions that straddle a 16-byte boundary, which ARM64 refuses with SIGBUS.
// x64 allows them, so the game may do it when reading packed data.
#pragma once
#include <signal.h>
#include <string.h>
#include <ucontext.h>
#include <atomic>
static std::atomic<unsigned> g_unaligned; static unsigned long g_unalignedPc[4096]; static std::atomic<unsigned> g_unalignedN[4096];
static inline void unalignedNote(unsigned long pc) { unsigned h = (unsigned)(pc >> 2) * 2654435761u >> 20; for (int t = 0; t < 64; t++, h = (h + 1) & 4095) { if (!g_unalignedPc[h]) g_unalignedPc[h] = pc; if (g_unalignedPc[h] == pc) { g_unalignedN[h].fetch_add(1, std::memory_order_relaxed); return; } } }
static inline bool unalignedFix(ucontext_t* u) {
  auto& m = u->uc_mcontext; unsigned i = *(unsigned*)m.pc; int sz = i >> 30, rn = i >> 5 & 31, rt = i & 31; long off = 0; bool load;
  if ((i & 0x3ffffc00) == 0x38bfc000) load = true;                                       // ldapr
  else if ((i & 0x3ffffc00) == 0x08dffc00) load = true;                                  // ldar
  else if ((i & 0x3ffffc00) == 0x089ffc00) load = false;                                 // stlr
  else if ((i & 0x3f200c00) == 0x19000000) { int op = i >> 22 & 3; off = (long)(int)(i << 11) >> 23; if (op > 1) { load = true; } else load = op == 1; if (op > 1) { // ldapurs (sign extending)
      unsigned long a = (rn == 31 ? m.sp : m.regs[rn]) + off; long v = 0; if (sz == 0) v = *(signed char*)a; else if (sz == 1) { short t; memcpy(&t, (void*)a, 2); v = t; } else { int t; memcpy(&t, (void*)a, 4); v = t; } if (rt != 31) m.regs[rt] = op == 3 ? (unsigned)v : v; __sync_synchronize(); unalignedNote(m.pc); m.pc += 4; g_unaligned++; return true; } }
  else return false;
  unsigned long a = (rn == 31 ? m.sp : m.regs[rn]) + off; int n = 1 << sz; g_unaligned++; unalignedNote(m.pc);
  if (load) { unsigned long v = 0; memcpy(&v, (void*)a, n); __sync_synchronize(); if (rt != 31) m.regs[rt] = v; } else { unsigned long v = rt == 31 ? 0 : m.regs[rt]; __sync_synchronize(); memcpy((void*)a, &v, n); }
  m.pc += 4; return true; }
static inline void unalignedInstall() { struct sigaction s{}; s.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK; s.sa_sigaction = [](int, siginfo_t*, void* u) { if (!unalignedFix((ucontext_t*)u)) signal(SIGBUS, SIG_DFL); }; sigaction(SIGBUS, &s, 0); }
