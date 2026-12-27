// Whole-program register assignment. Each function keeps the registers it uses in local variables; this works out, for every
// call and return, which of them another function can really see, so only those go through the shared Ctx.
enum : u32 { SP = 1u << 4, VOL = 1u << 0 | 1u << 1 | 1u << 2 | 0xfu << 8 | 0x3fu << 16, KEEP = ~(VOL | SP) };   // KEEP: registers the Windows x64 ABI preserves across calls
struct Node { u32 soft = 0, use = 0, def = 0, kill = 0, live = 0, dirty = 0, after = 0, after0 = 0; int save = -1; bool drop = false; vector<int> succ; Line* l; u32 at; };
struct Fun { u32 rva; Out* o; vector<Node> n; int entry = 0; u32 in = 0, saved = 0, RD = 0, RT = 0, WR = 0, LO = 0; vector<int> callees, callers; };

static void scanUse(Node& n, const string& s) {
  bool cond = s.find("if(") != string::npos; u32 hard = 0;
  for (size_t i = 0; (i = s.find("c.", i)) != string::npos;) { size_t b = i; i += 2; if (b && (isalnum((u8)s[b - 1]) || s[b - 1] == '_')) continue; bool x = s.compare(b, 4, "c.x[") == 0; if (!x && s.compare(b, 4, "c.r[")) continue;
    int k = atoi(&s[b + 4]); u32 bit = 1u << (k + (x ? 16 : 0)); size_t e = s.find(']', b) + 1; char p = b ? s[b - 1] : ';'; bool eq = s[e] == '=' && s[e + 1] != '=';
    auto pre = [&](const char* t) { size_t m = strlen(t); return b >= m && !s.compare(b - m, m, t); };
    if (pre("w8(") || pre("w8h(") || pre("w16(") || pre("--")) { if (!(n.use & bit) && !pre("--")) n.soft |= bit; n.use |= bit; n.def |= bit; }
    else if (eq) { n.def |= bit; bool sure = p == ';' || p == '}' || (p == '{' && !(b > 1 && s[b - 2] == ')')); if (cond && p != ';') sure = false; if (sure) n.kill |= bit; else n.use |= bit; }
    else if (s[e] && strchr("+-*/&|^%", s[e]) && s[e + 1] == '=') { n.use |= bit; n.def |= bit; }
    else if (x && s[e] == '.') { size_t q = s.find(']', e); if (strchr("+-*/&|^%", s[q + 1]) && s[q + 1] && s[q + 2] == '=') { n.def |= bit; n.use |= bit; hard |= bit; } else if (s[q + 1] == '=' && s[q + 2] != '=') { n.def |= bit; if (!(n.use & bit)) n.soft |= bit; } n.use |= bit; }
    else { n.use |= bit; n.soft &= ~bit; hard |= bit; } }
  n.soft &= ~hard; auto has = [&](const char* t) { return s.find(t) != string::npos; }; auto rw = [&](u32 m) { n.use |= m; n.def |= m; };
  if (has("push(c,") || has("pop(c)")) rw(SP); if (has("mul1<")) { rw(1); n.def |= 4; if (!has("<u8>") && !has("<u16>")) n.kill |= 4; } if (has("div1<")) rw(1 | 4); if (has("cpuid_(c")) { rw(0xf); }
  if (has("movs<") || has("cmps<")) rw(2 | 0x40 | 0x80); if (has("stos<") || has("scas<")) { rw(2 | 0x80); n.use |= 1; } if (has("lods<")) rw(1 | 0x40); if (has("maskmovdqu(")) n.use |= 0x80;
}
static void buildFun(Fun& f, const std::unordered_map<u32, int>& id) {
  auto& L = f.o->L; std::unordered_map<u32, int> ix; for (auto& l : L) { ix[l.first] = (int)f.n.size(); f.n.push_back({}); f.n.back().l = &l.second; f.n.back().at = l.first; } f.entry = ix[f.rva];
  auto sv = savedRegs.find(f.rva); f.saved = sv == savedRegs.end() ? 0 : sv->second & KEEP;
  for (auto& n : f.n) { scanUse(n, n.l->s); if (!n.l->ends) { auto i = ix.find(n.l->next); if (i != ix.end()) n.succ.push_back(i->second); } for (u32 g : n.l->gotos) n.succ.push_back(ix.at(g)); if (n.l->ct > 1) f.callees.push_back(id.at(n.l->ct)); for (u32 t : n.l->tails) if (t > 1) f.callees.push_back(id.at(t)); }
  // longjmp-like code loads the stack pointer from memory; it never returns to its caller, so its register writes do not count
  bool jumper = false; for (auto& n : f.n) if (n.l->s.find("c.r[4]=(L<u64>") != string::npos || n.l->s.find("\"fnclex\"") != string::npos || n.l->s.find("\"fnstcw\"") != string::npos) jumper = true;
  if (jumper || nativeFor(f.rva).rfind("void", 0) == 0) { for (auto& n : f.n) n.use &= ~KEEP, n.def &= ~KEEP; }
  // saves of preserved registers at function start: the value is still the caller's, so nobody needs it
  vector<u32> in(f.n.size()); vector<int> w{f.entry}; vector<bool> seen(f.n.size()); seen[f.entry] = true;
  while (!w.empty()) { int i = w.back(); w.pop_back(); u32 o = in[i] | f.n[i].def; for (int s : f.n[i].succ) if (!seen[s] || (o & ~in[s])) { seen[s] = true; in[s] |= o; w.push_back(s); } }
  if (f.saved) for (size_t i = 0; i < f.n.size(); i++) { auto& n = f.n[i]; const string& s = n.l->s; int k = -1; size_t z = s.size(); bool push = false;
    if (!s.compare(0, 11, "{u64 v=c.r[") && s.find("];push(c,v);}") != string::npos) { k = atoi(&s[11]); push = true; }
    else if (!s.compare(0, 7, "S<u64>(") || !s.compare(0, 8, "SK<u64>(") || !s.compare(0, 5, "S<X>(") || !s.compare(0, 6, "SK<X>(")) { size_t q = s.rfind(",c."); if (q != string::npos && s[q + 4] == '[' && s.find("]);", q) == z - 3) k = atoi(&s[q + 5]) + (s[q + 3] == 'x' ? 16 : 0); }
    if (k >= 0 && (f.saved >> k & 1) && !(in[i] >> k & 1)) { u32 b = 1u << k; string t = s; size_t c = 0; string nm = F(k > 15 ? "c.x[%d]" : "c.r[%d]", k & 15); for (size_t q = 0; (q = t.find(nm, q)) != string::npos; q++) c++; if (c == 1) { n.use &= ~b; n.save = k; n.l->s = push ? "c.r[4]-=8;" : ";"; n.use |= push ? SP : 0; if (!push) n.use = 0; } } }
}
template<class Fn> static void parFor(size_t n, int nt, Fn fn) { std::atomic<size_t> ix{0}; vector<std::thread> th; for (int k = 0; k < nt; k++) th.emplace_back([&] { for (size_t i; (i = ix.fetch_add(64)) < n;) for (size_t j = i; j < std::min(n, i + 64); j++) fn(j); }); for (auto& t : th) t.join(); }

static void assignRegisters(std::map<u32, Out>& res, const std::set<u32>& taken, int nt) {
  vector<Fun> f(res.size()); std::unordered_map<u32, int> id; { int i = 0; for (auto& r : res) { f[i].rva = r.first; f[i].o = &r.second; id[r.first] = i++; } }
  parFor(f.size(), nt, [&](size_t i) { buildFun(f[i], id); }); for (size_t i = 0; i < f.size(); i++) for (int c : f[i].callees) f[c].callers.push_back((int)i);
  vector<bool> at(f.size()); for (u32 t : taken) { auto i = id.find(t); if (i != id.end()) at[i->second] = true; } for (size_t i = 0; i < f.size(); i++) if (f[i].callers.empty()) at[i] = true;   // reached some other way
  u32 WI = VOL, RI = 1 | 2 | 4 | 0x300 | 0xf0000, LI = 1 | 1u << 16;
  auto wr = [&](u32 t) { return t == 1 ? WI : f[id[t]].WR; }; auto rdOf = [&](u32 t) { return t == 1 ? RI : f[id[t]].RD; };
  std::unordered_map<u32, int>& idr = id; (void)idr;
  // 1. what a call can change
  for (bool ch = true; ch;) { ch = false; for (auto& x : f) { u32 w = 0; for (auto& n : x.n) { w |= n.def; if (n.l->ct) w |= wr(n.l->ct); for (u32 t : n.l->tails) w |= wr(t); } w &= ~SP; w &= ~x.saved; if (w & ~x.WR) { x.WR |= w; ch = true; } } u32 w = VOL; for (size_t i = 0; i < f.size(); i++) if (at[i]) w |= f[i].WR; if (w & ~WI) { WI |= w; ch = true; } }
  { size_t a = 0, b = 0; std::map<u32, int> bits; for (size_t i = 0; i < f.size(); i++) { auto& x = f[i]; u32 w = 0; for (auto& n : x.n) w |= n.def; w &= KEEP & ~x.saved; if (w) { a++; if (at[i]) b++; if (getenv("ODD") && true) printf("  own write %x mask %x saved %x at %d callers %zu lines %zu first %s\n", x.rva, w, x.saved, (int)at[i], x.callers.size(), x.n.size(), x.n[x.entry].l->s.c_str()); } } printf("own writes: %zu functions, %zu by pointer\n", a, b); }
  // 2. and 3. backwards liveness: first what each function reads, then which results its callers use
  // mode 0: RD, everything a call might look at (a call through a pointer might take any argument register)
  // mode 1: RT, only registers some instruction really reads, here or in functions called by name
  // mode 2: like 1, plus the results this function's own callers use
  auto rdM = [&](u32 t, int mode) { if (t == 1) return mode ? RI & (KEEP | 1u | 1u << 16) : RI; auto& g = f[id.find(t)->second]; return mode ? g.RT : g.RD; };
  auto flow = [&](Fun& x, int mode) { bool full = mode == 2; int m = (int)x.n.size(); for (bool ch = true; ch;) { ch = false; for (int i = m - 1; i >= 0; i--) { auto& n = x.n[i]; u32 o = 0; for (int s : n.succ) o |= x.n[s].live; if (n.l->ret && full) o |= x.LO; for (u32 t : n.l->tails) o |= rdM(t, mode) | (full ? x.LO : 0);
        n.after = o; if (n.l->ct) { auto g = n.l->ct == 1 ? nullptr : &f[id.find(n.l->ct)->second]; o = (o & ~((g ? g->WR : WI) & VOL)) | rdM(n.l->ct, mode); } u32 v = (n.use | (o & ~n.kill)) & ~SP; if (v & ~n.live) { n.live |= v; ch = true; } } } };
  int rounds = 0; for (bool ch = true; ch; rounds++) { ch = false; parFor(f.size(), nt, [&](size_t i) { flow(f[i], 0); }); if (!rounds) { int k = 0; for (size_t i = 0; i < f.size(); i++) if (u32 v = f[i].n[f[i].entry].live & KEEP & ~f[i].saved) { k++; if (getenv("ODD") && true) printf("  own read %x mask %x at %d callers %zu lines %zu std %d\n", f[i].rva, v, (int)at[i], f[i].callers.size(), f[i].n.size(), (int)savedRegs.count(f[i].rva)); } printf("own reads: %d\n", k); } for (auto& x : f) { u32 v = x.n[x.entry].live & ~x.saved; if (v & ~x.RD) { x.RD |= v; ch = true; } } u32 r = RI; for (size_t i = 0; i < f.size(); i++) if (at[i]) r |= f[i].RD; if (r != RI) { RI = r; ch = true; } }
  auto reset = [&] { for (auto& x : f) for (auto& n : x.n) n.live = 0; };
  for (auto& x : f) { x.in = x.n[x.entry].live; for (auto& n : x.n) n.after0 = n.after; } reset();
  for (bool ch = true; ch; rounds++) { ch = false; parFor(f.size(), nt, [&](size_t i) { flow(f[i], 1); }); for (auto& x : f) { u32 v = x.n[x.entry].live & ~x.saved; if (v & ~x.RT) { x.RT |= v; ch = true; } } } reset();
  for (bool ch = true; ch; rounds++) { ch = false; parFor(f.size(), nt, [&](size_t i) { flow(f[i], 2); }); u32 li = LI; for (auto& x : f) for (auto& n : x.n) { if (n.l->ct) { if (n.l->ct > 1) { u32 a = n.after & wr(n.l->ct); auto& g = f[id[n.l->ct]]; if (a & ~g.LO) { g.LO |= a; ch = true; } } } for (u32 t : n.l->tails) { if (t > 1) { auto& g = f[id[t]]; if (x.LO & ~g.LO) { g.LO |= x.LO; ch = true; } } } }
    if (li != LI) { LI = li; ch = true; } for (size_t i = 0; i < f.size(); i++) if (at[i] && (LI & ~f[i].LO)) { f[i].LO |= LI; ch = true; } }
  size_t odd = 0, oddT = 0, fl = 0, rl = 0, calls = 0, drops = 0; for (size_t i = 0; i < f.size(); i++) { if ((f[i].RD | f[i].WR) & KEEP) { odd++; if (at[i]) { oddT++; if (oddT <= 30) printf("  unusual convention at %x reads %x writes %x\n", f[i].rva, f[i].RD & KEEP, f[i].WR & KEEP); } } }
  if (getenv("ODD")) { int k = 0, tot = 0; for (auto& x : f) { vector<u32> lv(x.n.size()); for (bool ch = true; ch;) { ch = false; for (int i = (int)x.n.size() - 1; i >= 0; i--) { auto& n = x.n[i]; u32 o = 0; for (int s : n.succ) o |= lv[s]; if (n.l->ct) { u32 bad = o & VOL & wr(n.l->ct) & ~(1u | 1u << 16); if (bad && !ch) n.save = -100 - 0, n.dirty = bad; else n.dirty = 0; o &= ~VOL; } u32 v = ((n.use & ~n.soft) | (o & ~(n.def))) & ~SP; if (v & ~lv[i]) { lv[i] |= v; ch = true; } } }
      for (auto& n : x.n) if (n.dirty) { tot++; if (k++ < 400) printf("  extra result: in %x at %x call %x regs %x\n", x.rva, n.at, n.l->ct, n.dirty); n.dirty = 0; if (n.save == -100) n.save = -1; } } printf("extra results %d\n", tot); }
  // debugging aid: functions in this address range share every scratch register at every call and return, to find analysis mistakes by halving
  u32 consLo = 0, consHi = 0; if (auto* e = getenv("CONS")) sscanf(e, "%x-%x", &consLo, &consHi);
  // 4. forward: which locals differ from the shared copy; then write the code
  std::atomic<size_t> aF{0}, aR{0}, aC{0}, aD{0};
  parFor(f.size(), nt, [&](size_t fi) { Fun& x = f[fi]; auto WRc = [&](u32 t) { return t == 1 ? WI : f[id.find(t)->second].WR; }; auto RDc = [&](u32 t) { return t == 1 ? RI : f[id.find(t)->second].RD; }; bool cons = x.rva >= consLo && x.rva < consHi; int m = (int)x.n.size(); vector<int> w; vector<bool> seen(m); w.push_back(x.entry); seen[x.entry] = true;
    auto out = [&](Node& n) { u32 d = n.dirty | n.def; if (n.l->ct) d = d & ~RDc(n.l->ct) & ~WRc(n.l->ct); return d; };
    while (!w.empty()) { int i = w.back(); w.pop_back(); u32 o = out(x.n[i]); for (int s : x.n[i].succ) if (!seen[s] || (o & ~x.n[s].dirty)) { seen[s] = true; x.n[s].dirty |= o; w.push_back(s); } }
    auto list = [](u32 m, const char* r, const char* xm) { string s; for (int k = 0; k < 32; k++) if (m >> k & 1) s += F("%s(%d)", k < 16 ? r : xm, k & 15); return s; };
    string& c = x.o->code; c = F("void f_%x(Ctx&C){Fl f{};Rg c;I(4)", x.rva) + list(((x.n[x.entry].live | x.in) & ~SP & ~x.saved) | (cons ? VOL : 0), "I", "XI"); for (int k = 0; k < 32; k++) if ((x.n[x.entry].live | x.in) & x.saved & (1u << k)) c += F(k < 16 ? "c.r[%d]=0;" : "c.x[%d]=X{};", k & 15); bool gs = false; for (auto& n : x.n) gs |= n.l->s.find("c.gs") != string::npos; if (gs) c += "c.gs=C.gs;"; c += "\n";
    if (x.n[0].at != x.rva) c += F("goto L_%x;\n", x.rva); auto& lab = x.o->lab;
    for (int i = 0; i < m; i++) { auto& n = x.n[i]; const string& s = n.l->s; if (lab.count(n.at)) c += F("L_%x:;", n.at); u32 d = n.dirty | n.def;
      for (size_t p = 0; p < s.size();) { size_t q = s.find('@', p); if (q == string::npos) { c.append(s, p, string::npos); break; } c.append(s, p, q - p);
        if (s[q + 1] == 'R') { c += "{" + list((d & x.LO & ~SP) | (cons ? VOL : 0), "O", "XO") + "return;}"; p = q + 2; }
        else if (s[q + 1] == 'C') { u32 t = n.l->ct; u32 need = ((RDc(t) & (d | KEEP)) | (d & WRc(t) & (n.after | n.after0))) & ~SP, back = WRc(t) & n.after & ~SP & (t == 1 ? 1u | 1u << 16 : ~0u);   // through a pointer only the ABI result registers come back
          if (cons) need |= VOL, back |= VOL;
          aC++; aF += __builtin_popcount(need); aR += __builtin_popcount(back); c += F("SK<u64>(c.r[4]-8,IMG+0x%x);C.r[4]=c.r[4]-8;", n.l->next) + list(need, "O", "XO") + (t == 1 ? string("rt_icall(C,t);") : F("f_%x(C);", t)) + list(back, "I", "XI"); p = q + 2; }
        else { u32 t = (u32)strtoul(&s[q + 2], 0, 16); u32 need = ((d & (RDc(t) | x.LO)) | (RDc(t) & KEEP) | (cons ? VOL : 0)) & ~SP; size_t e = s.find(';', q); c += "{O(4)" + list(need, "O", "XO") + (t == 1 ? string("TAIL rt_ijmp(C);}") : F("TAIL f_%x(C);}", t)); p = e + 1; } }
      if (n.save >= 0) aD++; if (!n.l->ends && (i + 1 == m || x.n[i + 1].at != n.l->next)) c += F("goto L_%x;", n.l->next); c += "\n"; }
    c += "}\n"; for (size_t q = 0; (q = c.find("rt_trap(c,", q)) != string::npos;) c[q + 8] = 'C'; });
  printf("registers: %d rounds, %zu calls, %.2f written and %.2f read back per call, %zu saves removed, %zu functions with their own convention (%zu reachable by pointer)\n", rounds, (size_t)aC, (double)aF / aC, (double)aR / aC, (size_t)aD, odd, oddT); (void)fl; (void)rl; (void)calls; (void)drops;
}
