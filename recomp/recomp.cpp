// Static recompiler: Windows x64 PE -> C++ using runtime/x64.h.
//   recomp <game.exe> <outdir>            translate everything
//   recomp <game.exe> <outdir> --test N   emit N samples per instruction form for tests/difftest.cpp
// The output is derived from the user's own game file and must never be committed or shipped.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <capstone/capstone.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstdio>
#include <cstdarg>
#include <cstdint>
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64; typedef int64_t s64;
using std::string; using std::vector;

static decltype(&cs_open) p_open; static decltype(&cs_option) p_option; static decltype(&cs_malloc) p_malloc;
static decltype(&cs_disasm_iter) p_iter; static decltype(&cs_reg_name) p_reg;

static vector<u8> im; static u32 T0, T1;          // image and .text bounds (RVAs)
struct Sec { u32 va, vs; }; static std::map<string, Sec> secs;
struct Rng { u32 b, e; };
static std::map<u32, vector<Rng>> prim;           // function entry -> its ranges, chained parts included
static std::map<u32, u32> savedRegs;              // function entry -> preserved registers its unwind data says it saves (bit n: register, 16+n: xmm)
static vector<std::pair<Rng, u32>> owner;         // sorted range -> function entry
static const u64 IMG = 0x140000000ull;
template<class T> static T rd(u32 a) { T v{}; if ((u64)a + sizeof(T) <= im.size()) memcpy(&v, &im[a], sizeof(T)); return v; }

static string F(const char* f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }

struct Reg { int n = -1, sz = 0; bool hi = false; bool xmm = false; };
static Reg regs[X86_REG_ENDING];
static void initRegs(csh h) {
  static const char* q[] = {"rax","rcx","rdx","rbx","rsp","rbp","rsi","rdi"}; static const char* d[] = {"eax","ecx","edx","ebx","esp","ebp","esi","edi"};
  static const char* w[] = {"ax","cx","dx","bx","sp","bp","si","di"}; static const char* b[] = {"al","cl","dl","bl","spl","bpl","sil","dil"}; static const char* hb[] = {"ah","ch","dh","bh"};
  std::map<string, Reg> m;
  for (int i = 0; i < 8; i++) { m[q[i]] = {i, 8}; m[d[i]] = {i, 4}; m[w[i]] = {i, 2}; m[b[i]] = {i, 1}; if (i < 4) m[hb[i]] = {i, 1, true}; }
  for (int i = 8; i < 16; i++) { string s = "r" + std::to_string(i); m[s] = {i, 8}; m[s + "d"] = {i, 4}; m[s + "w"] = {i, 2}; m[s + "b"] = {i, 1}; }
  for (int i = 0; i < 16; i++) m["xmm" + std::to_string(i)] = {i, 16, false, true};
  for (int i = 1; i < X86_REG_ENDING; i++) { const char* s = p_reg(h, i); if (s) { auto it = m.find(s); if (it != m.end()) regs[i] = it->second; } }
}

struct Line { string s; u32 next = 0; bool ends = false; u32 ct = 0; bool ret = false; vector<u32> tails, gotos; };   // ct: called function, 1 = through a pointer; tails: 1 = through a pointer
struct Out {                       // result of translating one function
  std::map<u32, Line> L; std::set<u32> lab;
  string code; vector<u32> calls; vector<u32> refs; vector<string> traps; int insns = 0, tables = 0, badjmp = 0;
};

struct Tr {
  csh h; cs_insn* I; Out* o; string s;       // s: body of the current instruction
  Tr() { p_open(CS_ARCH_X86, CS_MODE_64, &h); p_option(h, CS_OPT_DETAIL, CS_OPT_ON); I = p_malloc(h); }
  bool dec(u32 a, u32 end) { const u8* p = &im[a]; size_t n = end - a; u64 ad = a; if (!p_iter(h, &p, &n, &ad, I)) return false; return true; }

  cs_x86& D() { return I->detail->x86; } cs_x86_op& O(int i) { return D().operands[i]; }
  static string U(int sz) { return sz == 16 ? "X" : "u" + std::to_string(sz * 8); }
  bool isR(int i) { return O(i).type == X86_OP_REG; } bool isM(int i) { return O(i).type == X86_OP_MEM; }
  Reg R(int i) { return regs[O(i).reg]; }
  string ea(int i) {
    auto& m = O(i).mem; string r;
    if (m.base == X86_REG_RIP || m.base == X86_REG_EIP) { u32 t = (u32)(I->address + I->size + m.disp); if (o) o->refs.push_back(t); return F("(IMG+0x%xu)", t); }
    if (m.segment == X86_REG_GS) r = "c.gs"; else if (m.segment == X86_REG_FS) throw 1;
    auto add = [&](const string& t) { if (!r.empty()) r += "+"; r += t; };
    if (m.base != X86_REG_INVALID) { if (regs[m.base].n < 0) throw 1; add(F("c.r[%d]", regs[m.base].n)); }
    if (m.index != X86_REG_INVALID) { string n = p_reg(h, m.index); if (n != "riz" && n != "eiz") { if (regs[m.index].n < 0) throw 1; add(F(m.scale > 1 ? "c.r[%d]*%d" : "c.r[%d]", regs[m.index].n, m.scale)); } }
    if (m.disp || r.empty()) add(F("0x%llxull", (u64)m.disp));
    return D().addr_size == 4 ? "(u64)(u32)(" + r + ")" : "(" + r + ")";
  }
  // LK/SK: the thread's own stack. Everything else keeps x64 memory ordering, which costs a little on ARM.
  string mo(int i, bool st) { auto& m = O(i).mem; bool k = m.base == X86_REG_RSP && m.segment == X86_REG_INVALID; return st ? (k ? "SK<" : "S<") : (k ? "LK<" : "L<"); }
  string g(int i, int sz = 0) {               // read operand as unsigned value of its size
    auto& p = O(i); if (!sz) sz = p.size;
    if (p.type == X86_OP_IMM) return F("(%s)0x%llxull", U(sz).c_str(), (u64)p.imm);
    if (p.type == X86_OP_MEM) return mo(i, false) + U(sz) + ">(" + ea(i) + ")";
    Reg r = R(i); if (r.n < 0) throw 1;
    if (r.xmm) return sz == 16 ? F("c.x[%d]", r.n) : sz == 8 ? F("c.x[%d].q[0]", r.n) : F("c.x[%d].u[0]", r.n);
    if (r.hi) return F("(u8)(c.r[%d]>>8)", r.n);
    return r.sz == 8 && sz == 8 ? F("c.r[%d]", r.n) : F("(%s)c.r[%d]", U(sz).c_str(), r.n);
  }
  string wr(int i, const string& v, int sz = 0) {
    auto& p = O(i); if (!sz) sz = p.size;
    if (p.type == X86_OP_MEM) return mo(i, true) + U(sz) + ">(" + ea(i) + "," + v + ");";
    Reg r = R(i); if (r.n < 0) throw 1;
    if (r.xmm) return F("c.x[%d]=", r.n) + v + ";";
    if (r.hi) return F("w8h(c.r[%d],", r.n) + v + ");";
    if (r.sz == 1) return F("w8(c.r[%d],", r.n) + v + ");"; if (r.sz == 2) return F("w16(c.r[%d],", r.n) + v + ");";
    return F("c.r[%d]=", r.n) + (r.sz == 4 ? "(u32)(" : "(") + v + ");";
  }
  string fs(int i, bool dbl) { if (isM(i)) return mo(i, false) + (dbl ? "f64>(" : "f32>(") + ea(i) + ")"; return F(dbl ? "c.x[%d].d[0]" : "c.x[%d].f[0]", R(i).n); }
  string xd() { return F("c.x[%d]", R(0).n); }
  static string cond(int cc) {
    static const char* t[] = {"f.of","f.cf","f.zf","(f.cf||f.zf)","f.sf","PF(f)","(f.sf!=f.of)","(f.zf||f.sf!=f.of)"};
    return (cc & 1) ? string("!") + t[cc >> 1] : t[cc >> 1];
  }
  int opc() { auto& d = D(); return d.opcode[0] == 0x0f ? 0x0f00 | d.opcode[1] : d.opcode[0]; }
  int imm8() { return I->bytes[I->size - 1]; }

  // Straight-line instructions. Returns false if not supported.
  bool simple() {
    auto& d = D(); u32 id = I->id; int n = d.op_count; int sz = n ? O(0).size : 0; string T = U(sz); bool lock = d.prefix[0] == X86_PREFIX_LOCK; int op = opc();
    int rep = d.prefix[0] == X86_PREFIX_REP ? 1 : d.prefix[0] == X86_PREFIX_REPNE ? 2 : 0;
    string mn = I->mnemonic; size_t sp = mn.rfind(' '); if (sp != string::npos) mn = mn.substr(sp + 1);
    if ((op >> 4) == 0xf4) { s = "{" + T + " v=" + g(0) + ";if(" + cond(op & 15) + ")v=" + g(1) + ";" + wr(0, "v") + "}"; return true; }
    if ((op >> 4) == 0xf9) { s = wr(0, "(u8)(" + cond(op & 15) + ")"); return true; }
    if (op == 0x0fc2) { bool pd = d.prefix[2] == 0x66; int p = imm8(); if (p > 7) return false;
      if (rep == 0) s = xd() + "=" + (pd ? "cmppd(" : "cmpps(") + xd() + "," + g(1, 16) + F(",%d);", p);
      else if (rep == 1) s = F("c.x[%d].u[0]=fcmp<f32>(", R(0).n) + fs(0, 0) + "," + fs(1, 0) + F(",%d)?~0u:0;", p);
      else s = F("c.x[%d].q[0]=fcmp<f64>(", R(0).n) + fs(0, 1) + "," + fs(1, 1) + F(",%d)?~0ull:0;", p);
      return true; }
    auto bin = [&](const char* fn) { s = "{" + T + " v=" + fn + "<" + T + ">(f," + g(0) + "," + g(1, sz) + ");" + wr(0, "v") + "}"; };
    auto un = [&](const char* fn) { s = "{" + T + " v=" + fn + "<" + T + ">(f," + g(0) + ");" + wr(0, "v") + "}"; };
    auto lk = [&](const char* a, const char* fn, const string& v) { s = "{" + T + " b=" + v + ",a=" + a + "<" + T + ">(" + ea(0) + ",b);" + fn + "}"; };
    auto pk = [&](const char* fn) { if (isR(1) && O(0).reg == O(1).reg && (!strcmp(fn, "pxor") || !strncmp(fn, "psub", 4))) { s = xd() + "=X{};"; return; } if (isR(1) && O(0).reg == O(1).reg && !strcmp(fn, "pcmpeqd")) { s = xd() + "=X{.q={~0ull,~0ull}};"; return; } s = xd() + "=" + fn + "(" + xd() + "," + g(1, 16) + ");"; };
    auto sf = [&](char o_, bool db) { s = fs(0, db) + F("%c=", o_) + fs(1, db) + ";"; };
    auto shift = [&](const char* fn) { string c = n > 1 ? g(1, 1) : "1"; s = "{" + T + " v=" + fn + "<" + T + ">(f," + g(0) + "," + c + ");" + wr(0, "v") + "}"; };
    auto str = [&](const char* fn, int z, bool k) { s = string(fn) + "<" + U(z) + ">(c,f" + (k ? F(",%d", rep) : "") + ");"; };
    if (lock) switch (id) {
      case X86_INS_ADD: lk("a_xadd", F("fadd_<%s>(f,a,b);", T.c_str()).c_str(), g(1, sz)); return true;
      case X86_INS_SUB: s = "{" + T + " b=" + g(1, sz) + ",a=a_xadd<" + T + ">(" + ea(0) + ",(" + T + ")(0-b));fsub_<" + T + ">(f,a,b);}"; return true;
      case X86_INS_INC: lk("a_xadd", F("finc<%s>(f,a);", T.c_str()).c_str(), "1"); return true;
      case X86_INS_DEC: s = "{" + T + " a=a_xadd<" + T + ">(" + ea(0) + ",(" + T + ")~0ull);fdec<" + T + ">(f,a);}"; return true;
      case X86_INS_AND: lk("a_and", F("flog<%s>(f,a&b);", T.c_str()).c_str(), g(1, sz)); return true;
      case X86_INS_OR: lk("a_or", F("flog<%s>(f,a|b);", T.c_str()).c_str(), g(1, sz)); return true;
      case X86_INS_XOR: lk("a_xor", F("flog<%s>(f,a^b);", T.c_str()).c_str(), g(1, sz)); return true;
      case X86_INS_XADD: s = "{" + T + " b=" + g(1) + ",a=a_xadd<" + T + ">(" + ea(0) + ",b);fadd_<" + T + ">(f,a,b);" + wr(1, "a") + "}"; return true;
      case X86_INS_CMPXCHG: case X86_INS_XCHG: break;
      default: return false;
    }
    switch (id) {
      case X86_INS_NOP: case X86_INS_PREFETCHW: case X86_INS_PREFETCHNTA: case X86_INS_PREFETCHT0: case X86_INS_PREFETCHT1: case X86_INS_PREFETCHT2: case X86_INS_PAUSE: s = ";"; return true;
      case X86_INS_MFENCE: case X86_INS_LFENCE: case X86_INS_SFENCE: s = "__atomic_thread_fence(__ATOMIC_SEQ_CST);"; return true;
      case X86_INS_MOV: case X86_INS_MOVABS: case X86_INS_MOVNTI: s = wr(0, g(1, sz)); return true;
      case X86_INS_LEA: s = wr(0, "(" + T + ")" + ea(1)); return true;
      case X86_INS_MOVZX: s = wr(0, "(" + T + ")" + g(1)); return true;
      case X86_INS_MOVSX: case X86_INS_MOVSXD: s = wr(0, "(" + T + ")(s64)(s" + std::to_string(O(1).size * 8) + ")" + g(1)); return true;
      case X86_INS_ADD: bin("fadd_"); return true; case X86_INS_SUB: bin("fsub_"); return true;
      case X86_INS_ADC: bin("fadc"); return true; case X86_INS_SBB: if (isR(0) && isR(1) && O(0).reg == O(1).reg) { s = "{" + T + " v=fsbb<" + T + ">(f,0,0);" + wr(0, "v") + "}"; return true; } bin("fsbb"); return true;
      case X86_INS_CMP: s = "fsub_<" + T + ">(f," + g(0) + "," + g(1, sz) + ");"; return true;
      case X86_INS_TEST: s = "flog<" + T + ">(f," + g(0) + "&" + g(1, sz) + ");"; return true;
      case X86_INS_AND: case X86_INS_OR: case X86_INS_XOR: {
        if (id == X86_INS_XOR && isR(0) && isR(1) && O(0).reg == O(1).reg) { s = "flog<" + T + ">(f,0);" + wr(0, "0"); return true; }
        if (id == X86_INS_OR && isR(0) && O(1).type == X86_OP_IMM && (int)O(1).imm == -1 && sz >= 4) { s = "flog<" + T + ">(f,(" + T + ")~0ull);" + wr(0, "(" + T + ")~0ull"); return true; }
        char k = id == X86_INS_AND ? '&' : id == X86_INS_OR ? '|' : '^'; s = "{" + T + " v=flog<" + T + ">(f,(" + T + ")(" + g(0) + k + g(1, sz) + "));" + wr(0, "v") + "}"; return true; }
      case X86_INS_NOT: s = wr(0, "(" + T + ")~" + g(0)); return true;
      case X86_INS_NEG: un("fneg"); return true; case X86_INS_INC: un("finc"); return true; case X86_INS_DEC: un("fdec"); return true;
      case X86_INS_SHL: case X86_INS_SAL: shift("fshl"); return true; case X86_INS_SHR: shift("fshr"); return true; case X86_INS_SAR: shift("fsar"); return true;
      case X86_INS_ROL: shift("frol"); return true; case X86_INS_ROR: shift("fror"); return true;
      case X86_INS_SHLD: case X86_INS_SHRD: s = "{" + T + " v=" + (id == X86_INS_SHLD ? "fshld<" : "fshrd<") + T + ">(f," + g(0) + "," + g(1) + "," + g(2, 1) + ");" + wr(0, "v") + "}"; return true;
      case X86_INS_IMUL: if (n == 1) s = "imul1<" + T + ">(c,f," + g(0) + ");"; else s = "{" + T + " v=fimul<" + T + ">(f," + g(n - 2) + "," + g(n - 1, sz) + ");" + wr(0, "v") + "}"; return true;
      case X86_INS_MUL: s = "mul1<" + T + ">(c,f," + g(0) + ");"; return true;
      case X86_INS_DIV: s = "div1<" + T + ">(c," + g(0) + ");"; return true; case X86_INS_IDIV: s = "idiv1<" + T + ">(c," + g(0) + ");"; return true;
      case X86_INS_CDQ: s = "c.r[2]=(u32)((s32)c.r[0]>>31);"; return true; case X86_INS_CQO: s = "c.r[2]=(u64)((s64)c.r[0]>>63);"; return true;
      case X86_INS_CDQE: s = "c.r[0]=(u64)(s64)(s32)c.r[0];"; return true; case X86_INS_CWDE: s = "c.r[0]=(u32)(s32)(s16)c.r[0];"; return true;
      case X86_INS_CBW: s = "w16(c.r[0],(u16)(s16)(s8)c.r[0]);"; return true; case X86_INS_CWD: s = "w16(c.r[2],(u16)((s16)c.r[0]>>15));"; return true;
      case X86_INS_XCHG: if (isM(0) || isM(1)) { int m = isM(0) ? 0 : 1; s = "{" + T + " a=a_xchg<" + T + ">(" + ea(m) + "," + g(1 - m) + ");" + wr(1 - m, "a") + "}"; } else s = "{" + T + " a=" + g(0) + ",b=" + g(1) + ";" + wr(0, "b") + wr(1, "a") + "}"; return true;
      case X86_INS_XADD: s = "{" + T + " a=" + g(0) + ",b=" + g(1) + ",v=fadd_<" + T + ">(f,a,b);" + wr(1, "a") + wr(0, "v") + "}"; return true;
      case X86_INS_CMPXCHG: { string A = "(" + T + ")c.r[0]"; string setA = sz == 1 ? "w8(c.r[0],a);" : sz == 2 ? "w16(c.r[0],a);" : "c.r[0]=a;";
        if (isM(0)) s = "{" + T + " e=" + A + ",a=a_cas<" + T + ">(" + ea(0) + ",e," + g(1) + ");fsub_<" + T + ">(f,e,a);if(!f.zf){" + setA + "}}";
        else s = "{" + T + " a=" + g(0) + ";fsub_<" + T + ">(f," + A + ",a);if(f.zf){" + wr(0, g(1)) + "}else{" + setA + "}}"; return true; }
      case X86_INS_PUSH: s = "{u64 v=" + (O(0).type == X86_OP_IMM ? F("0x%llxull", (u64)O(0).imm) : g(0)) + ";push(c,v);}"; return sz == 8 || O(0).type == X86_OP_IMM;
      case X86_INS_POP: if (sz != 8) return false; s = "{u64 v=pop(c);" + wr(0, "v") + "}"; return true;
      case X86_INS_LEAVE: s = "c.r[4]=c.r[5];c.r[5]=pop(c);"; return true;
      case X86_INS_BSF: case X86_INS_BSR: s = "{" + T + " v=" + (id == X86_INS_BSF ? "bsf_<" : "bsr_<") + T + ">(f," + g(0) + "," + g(1) + ");if(!f.zf){" + wr(0, "v") + "}}"; return true;
      case X86_INS_BSWAP: s = wr(0, F("__builtin_bswap%d(", sz * 8) + g(0) + ")"); return sz >= 4;
      case X86_INS_BT: case X86_INS_BTS: case X86_INS_BTR: case X86_INS_BTC: {
        int b = sz * 8; string upd = id == X86_INS_BT ? "" : id == X86_INS_BTS ? "v|m" : id == X86_INS_BTR ? "v&~m" : "v^m";
        if (isM(0) && isR(1)) { string S_ = "s" + std::to_string(b); s = "{" + S_ + " n=(" + S_ + ")" + g(1) + ";u64 p=" + ea(0) + "+(s64)(n>>" + F("%d", sz == 8 ? 6 : sz == 4 ? 5 : 4) + ")*" + F("%d", sz) + ";" + T + " v=L<" + T + ">(p),m=(" + T + ")((" + T + ")1<<(n&" + F("%d", b - 1) + "));f.cf=(v&m)!=0;" + (upd.empty() ? "" : "S<" + T + ">(p,(" + T + ")(" + upd + "));") + "}"; }
        else s = "{" + T + " v=" + g(0) + ",m=(" + T + ")((" + T + ")1<<(" + g(1, sz) + "&" + F("%d", b - 1) + "));f.cf=(v&m)!=0;" + (upd.empty() ? "" : wr(0, "(" + T + ")(" + upd + ")")) + "}"; return true; }
      case X86_INS_CLD: s = "f.df=0;"; return true; case X86_INS_STD: s = "f.df=1;"; return true;
      case X86_INS_CLC: s = "f.cf=0;"; return true; case X86_INS_STC: s = "f.cf=1;"; return true; case X86_INS_CMC: s = "f.cf=!f.cf;"; return true;
      case X86_INS_CPUID: s = "cpuid_(c);"; return true;
      case X86_INS_LDMXCSR: s = "C.mxcsr=" + g(0) + ";"; return true; case X86_INS_STMXCSR: s = wr(0, "C.mxcsr"); return true;
      case X86_INS_STOSB: str("stos", 1, 1); return true; case X86_INS_STOSW: str("stos", 2, 1); return true; case X86_INS_STOSD: str("stos", 4, 1); return true; case X86_INS_STOSQ: str("stos", 8, 1); return true;
      case X86_INS_MOVSB: str("movs", 1, 1); return true; case X86_INS_MOVSW: str("movs", 2, 1); return true; case X86_INS_MOVSQ: str("movs", 8, 1); return true;
      case X86_INS_LODSB: str("lods", 1, 0); return !rep; case X86_INS_LODSW: str("lods", 2, 0); return !rep; case X86_INS_LODSD: str("lods", 4, 0); return !rep; case X86_INS_LODSQ: str("lods", 8, 0); return !rep;
      case X86_INS_SCASB: str("scas", 1, 1); return true; case X86_INS_SCASW: str("scas", 2, 1); return true; case X86_INS_SCASD: str("scas", 4, 1); return true;
      case X86_INS_CMPSB: str("cmps", 1, 1); return true; case X86_INS_CMPSW: str("cmps", 2, 1); return true; case X86_INS_CMPSQ: str("cmps", 8, 1); return true;
      // SSE moves
      case X86_INS_MOVSD: if (isM(0) && isM(1)) { str("movs", 4, 1); return true; } [[fallthrough]];
      case X86_INS_MOVSS: { bool q = id == X86_INS_MOVSD; string e = q ? "q" : "u", t = q ? "u64" : "u32";
        if (isM(0)) s = wr(0, g(1, q ? 8 : 4), q ? 8 : 4); else if (isM(1)) s = "{X v{};v." + e + "[0]=" + g(1, q ? 8 : 4) + ";" + wr(0, "v") + "}"; else s = F("c.x[%d].", R(0).n) + e + "[0]=" + F("c.x[%d].", R(1).n) + e + "[0];"; return true; }
      case X86_INS_MOVAPS: case X86_INS_MOVUPS: case X86_INS_MOVAPD: case X86_INS_MOVUPD: case X86_INS_MOVDQA: case X86_INS_MOVDQU: case X86_INS_MOVNTPS: case X86_INS_MOVNTDQ: case X86_INS_LDDQU: s = wr(0, g(1, 16), 16); return true;
      case X86_INS_MOVD: case X86_INS_MOVQ: { bool q = id == X86_INS_MOVQ || O(0).size == 8 && !(isR(0) && R(0).xmm) || O(1).size == 8 && !(isR(1) && R(1).xmm); int z = q ? 8 : 4;
        if (isR(0) && R(0).xmm) s = string("{X v{};v.") + (q ? "q" : "u") + "[0]=" + g(1, z) + ";" + wr(0, "v") + "}"; else s = wr(0, g(1, z), z); return true; }
      case X86_INS_MOVLPS: case X86_INS_MOVLPD: s = isM(0) ? wr(0, g(1, 8), 8) : F("c.x[%d].q[0]=", R(0).n) + g(1, 8) + ";"; return true;
      case X86_INS_MOVHPS: case X86_INS_MOVHPD: s = isM(0) ? wr(0, F("c.x[%d].q[1]", R(1).n), 8) : F("c.x[%d].q[1]=", R(0).n) + g(1, 8) + ";"; return true;
      case X86_INS_MOVHLPS: s = F("c.x[%d].q[0]=c.x[%d].q[1];", R(0).n, R(1).n); return true; case X86_INS_MOVLHPS: s = F("c.x[%d].q[1]=c.x[%d].q[0];", R(0).n, R(1).n); return true;
#define PK(ID, fn) case X86_INS_##ID: pk(#fn); return true;
      PK(ADDPS, addps) PK(SUBPS, subps) PK(MULPS, mulps) PK(DIVPS, divps) PK(MINPS, minps) PK(MAXPS, maxps) PK(SQRTPS, sqrtps) PK(RCPPS, rcpps) PK(RSQRTPS, rsqrtps)
      PK(ADDPD, addpd) PK(SUBPD, subpd) PK(MULPD, mulpd) PK(DIVPD, divpd) PK(MINPD, minpd) PK(MAXPD, maxpd) PK(SQRTPD, sqrtpd)
      PK(ANDPS, pand) PK(ANDPD, pand) PK(PAND, pand) PK(ORPS, por) PK(ORPD, por) PK(POR, por) PK(XORPS, pxor) PK(XORPD, pxor) PK(PXOR, pxor) PK(ANDNPS, pandn) PK(ANDNPD, pandn) PK(PANDN, pandn)
      PK(UNPCKLPS, unpcklps) PK(UNPCKHPS, unpckhps) PK(UNPCKLPD, unpcklpd) PK(UNPCKHPD, unpckhpd) PK(PUNPCKLDQ, unpcklps) PK(PUNPCKHDQ, unpckhps) PK(PUNPCKLQDQ, unpcklpd) PK(PUNPCKHQDQ, unpckhpd) PK(PUNPCKLBW, punpcklbw) PK(PUNPCKLWD, punpcklwd)
      PK(PADDB, paddb) PK(PADDW, paddw) PK(PADDD, paddd) PK(PADDQ, paddq) PK(PSUBB, psubb) PK(PSUBW, psubw) PK(PSUBD, psubd) PK(PSUBQ, psubq) PK(PMULUDQ, pmuludq) PK(PACKUSWB, packuswb)
      PK(PCMPEQB, pcmpeqb) PK(PCMPEQW, pcmpeqw) PK(PCMPEQD, pcmpeqd) PK(PCMPGTB, pcmpgtb) PK(PCMPGTW, pcmpgtw) PK(PCMPGTD, pcmpgtd)
      case X86_INS_ADDSS: sf('+', 0); return true; case X86_INS_SUBSS: sf('-', 0); return true; case X86_INS_MULSS: sf('*', 0); return true; case X86_INS_DIVSS: sf('/', 0); return true;
      case X86_INS_ADDSD: sf('+', 1); return true; case X86_INS_SUBSD: sf('-', 1); return true; case X86_INS_MULSD: sf('*', 1); return true; case X86_INS_DIVSD: sf('/', 1); return true;
      case X86_INS_MINSS: case X86_INS_MAXSS: case X86_INS_MINSD: case X86_INS_MAXSD: { bool q = id == X86_INS_MINSD || id == X86_INS_MAXSD; bool mx = id == X86_INS_MAXSS || id == X86_INS_MAXSD; string t = q ? "f64" : "f32"; s = "{" + t + " a=" + fs(0, q) + ",b=" + fs(1, q) + ";" + fs(0, q) + "=a" + (mx ? ">" : "<") + "b?a:b;}"; return true; }
      case X86_INS_SQRTSS: s = fs(0, 0) + "=__builtin_sqrtf(" + fs(1, 0) + ");"; return true; case X86_INS_SQRTSD: s = fs(0, 1) + "=__builtin_sqrt(" + fs(1, 1) + ");"; return true;
      case X86_INS_COMISS: case X86_INS_UCOMISS: s = "comi<f32>(f," + fs(0, 0) + "," + fs(1, 0) + ");"; return true; case X86_INS_COMISD: case X86_INS_UCOMISD: s = "comi<f64>(f," + fs(0, 1) + "," + fs(1, 1) + ");"; return true;
      case X86_INS_SHUFPS: s = xd() + "=shufps(" + xd() + "," + g(1, 16) + F(",%d);", imm8()); return true; case X86_INS_SHUFPD: s = xd() + "=shufpd(" + xd() + "," + g(1, 16) + F(",%d);", imm8()); return true;
      case X86_INS_PSHUFD: case X86_INS_PSHUFLW: case X86_INS_PSHUFHW: s = xd() + "=" + mn + "(" + g(1, 16) + F(",%d);", imm8()); return true;
      case X86_INS_PSRLDQ: case X86_INS_PSLLDQ: s = xd() + "=" + mn + "(" + xd() + F(",%d);", imm8()); return true;
      case X86_INS_PSRLQ: case X86_INS_PSLLQ: case X86_INS_PSRLD: case X86_INS_PSLLD: case X86_INS_PSRAD: s = xd() + "=" + mn + "(" + xd() + "," + (O(1).type == X86_OP_IMM ? F("%d", imm8()) : g(1, 8)) + ");"; return true;
      case X86_INS_MOVMSKPS: case X86_INS_MOVMSKPD: case X86_INS_PMOVMSKB: s = F("c.r[%d]=", R(0).n) + mn + "(" + F("c.x[%d]", R(1).n) + ");"; return true;
      case X86_INS_PEXTRW: s = F("c.r[%d]=c.x[%d].w[%d];", R(0).n, R(1).n, imm8() & 7); return isR(0); case X86_INS_PINSRW: s = F("c.x[%d].w[%d]=(u16)", R(0).n, imm8() & 7) + (isM(1) ? g(1, 2) : g(1)) + ";"; return true;
      case X86_INS_CVTSI2SS: case X86_INS_CVTSI2SD: { bool q = id == X86_INS_CVTSI2SD; s = fs(0, q) + "=(" + (q ? "f64" : "f32") + ")(s" + F("%d", O(1).size * 8) + ")" + g(1) + ";"; return true; }
      case X86_INS_CVTTSS2SI: case X86_INS_CVTTSD2SI: { bool q = id == X86_INS_CVTTSD2SI; s = wr(0, string("cvtt") + F("%d<%s>(", O(0).size * 8, q ? "f64" : "f32") + fs(1, q) + ")"); return true; }
      case X86_INS_CVTSS2SI: case X86_INS_CVTSD2SI: s = wr(0, F("cvtt%d<f64>(rnd(", O(0).size * 8) + fs(1, id == X86_INS_CVTSD2SI) + "))"); return true;
      case X86_INS_CVTSS2SD: s = fs(0, 1) + "=(f64)" + fs(1, 0) + ";"; return true; case X86_INS_CVTSD2SS: s = fs(0, 0) + "=(f32)" + fs(1, 1) + ";"; return true;
      case X86_INS_CVTPS2PD: case X86_INS_CVTDQ2PD: s = xd() + "=" + mn + "(" + g(1, 8) + ");"; return true;
      case X86_INS_CVTPD2PS: case X86_INS_CVTDQ2PS: case X86_INS_CVTTPS2DQ: case X86_INS_CVTPS2DQ: case X86_INS_CVTTPD2DQ: case X86_INS_CVTPD2DQ: s = xd() + "=" + mn + "(" + g(1, 16) + ");"; return true;
      case X86_INS_MASKMOVDQU: s = "maskmovdqu(c," + g(0, 16) + "," + g(1, 16) + ");"; return true;
      default: return false;
    }
  }

  void func(u32 entry, Out& out) {
    o = &out; vector<Rng> rs; auto it = prim.find(entry);
    auto up = std::upper_bound(owner.begin(), owner.end(), entry, [](u32 a, const std::pair<Rng, u32>& r) { return a < r.first.b; });
    if (it != prim.end()) rs = it->second;
    else if (up != owner.begin() && entry < std::prev(up)->first.e) rs = prim[std::prev(up)->second];
    else rs = {{entry, up == owner.end() ? T1 : up->first.b}};
    auto lim = [&](u32 a) -> u32 { for (auto& r : rs) if (a >= r.b && a < r.e) return r.e; return 0; };
    auto& L = out.L; auto& lab = out.lab; lab.insert(entry); vector<u32> tl, gt; vector<u32> wl{entry}; std::unordered_set<u32> cl;
    auto call = [&](u32 t) { if (cl.insert(t).second) out.calls.push_back(t); return F("f_%x", t); };
    auto text = [&](u32 t) { return t >= T0 && t < T1; };
    auto go = [&](u32 t) -> string { if (!text(t)) return "rt_trap(c,0,\"jump out\");"; if (lim(t)) { lab.insert(t); wl.push_back(t); gt.push_back(t); return F("goto L_%x;", t); } call(t); tl.push_back(t); return F("@T%x;", t); };
    struct H { u32 a; u8 dst; u32 tab; };
    while (!wl.empty()) {
      u32 a = wl.back(); wl.pop_back(); u32 tab = 0; int tabAge = 99;     // most recent table-shaped load in this run
      while (!L.count(a)) {
        u32 e = lim(a); if (!e) { call(a); L[a] = {F("@T%x;", a), 0, true, 0, false, {a}, {}}; break; }
        if (!dec(a, e)) { L[a] = {F("rt_trap(c,0x%x,\"undecodable\");", a), 0, true}; out.traps.push_back("undecodable"); break; }
        u32 nx = a + I->size, id = I->id; auto& d = D(); out.insns++; string z; bool end = false, ret = false; u32 ct = 0; tl.clear(); gt.clear(); tabAge++;
        try {
          if (id == X86_INS_CALL) {
            if (O(0).type == X86_OP_IMM) { u32 t = (u32)O(0).imm; if (!text(t)) z = "rt_trap(c,0,\"call out\");"; else if (t == nx) z = F("push(c,IMG+0x%x);", nx); else { call(t); ct = t; z = "@C"; } }
            else { ct = 1; z = "{u64 t=" + g(0, 8) + ";@C}"; }
          } else if (id == X86_INS_RET) { end = ret = true; if (d.op_count && O(0).imm) throw 1; z = "@R"; }
          else if (id == X86_INS_JMP) {
            end = true;
            if (O(0).type == X86_OP_IMM) z = go((u32)O(0).imm);
            else if (O(0).type == X86_OP_REG && tab && tabAge < 8) {
              std::set<u32> t; for (u32 k = tab, i = 0; i < 4096; i++, k += 4) { u32 v = rd<u32>(k); if (!text(v) || !lim(v)) break; t.insert(v); }
              if (t.empty()) { out.badjmp++; tl.push_back(1); z = "C.ic=" + g(0, 8) + ";@T1;"; }
              else { out.tables++; z = "switch((u32)(" + g(0, 8) + "-IMG)){"; for (u32 v : t) z += F("case 0x%x:", v) + go(v); z += F("}rt_trap(c,0x%x,\"jump table\");", a); }
            } else { if (O(0).type == X86_OP_REG) out.badjmp++; tl.push_back(1); z = "C.ic=" + g(0, 8) + ";@T1;"; }
          } else if (opc() >= 0x70 && opc() <= 0x7f || (opc() >> 4) == 0xf8) z = "if(" + cond(opc() & 15) + ")" + "{" + go((u32)O(0).imm) + "}";
          else if (id == X86_INS_JRCXZ) z = "if(!c.r[1]){" + go((u32)O(0).imm) + "}";
          else if (id == X86_INS_LOOP) z = "if(--c.r[1]){" + go((u32)O(0).imm) + "}";
          else if (id == X86_INS_INT3 || id == X86_INS_UD2 || id == X86_INS_HLT) { end = true; z = F("rt_trap(c,0x%x,\"%s\");", a, I->mnemonic); }
          else if (id == X86_INS_INT) { end = true; z = F("rt_trap(c,0x%x,\"int 0x%x\");", a, (int)O(0).imm); }
          else {
            if (id == X86_INS_MOV && d.op_count == 2 && isM(1) && O(1).size == 4 && O(1).mem.scale == 4 && O(1).mem.disp >= (s64)T0 && O(1).mem.disp < (s64)T1) { tab = (u32)O(1).mem.disp; tabAge = 0; }
            s.clear(); if (!simple()) throw 1; z = s;
            if (id == X86_INS_LEA && isM(1) && O(1).mem.base == X86_REG_RIP) { }
          }
        } catch (int) { z = F("rt_trap(c,0x%x,\"%s\");", a, I->mnemonic); end = true; out.traps.push_back(I->mnemonic); tl.clear(); gt.clear(); ret = false; ct = 0; }
        L[a] = {z, nx, end, ct, ret, tl, gt}; if (end) break; a = nx;
      }
    }
  }
};
// Library routines the runtime does natively, found by how they start (memory copy and fill)
/** Functions of the game that get a different start. f_1f8a20 decides the shape of the 3D view; with AspectRatio 3 ("from the resolution") the game still falls back to 16:9 on narrow screens. It should always fill the screen. */
static string nativeFor(u32 r) { if (r == 0x1f8a20) return "if(L<u32>(IMG+0x19bcd64)==3){C.x[0]=X{};C.x[0].f[0]=L<f32>(C.r[1]+0xc0);return;}"; if (r == 0x201860) return "bool hostView(Ctx&);if(hostView(C))return;"; if (r == 0x139bb0 || r == 0x138670) return F("bool hostSize(Ctx&,void(*)(Ctx&));if(hostSize(C,f_%x))return;", r); if (r == 0x139e60) return "void hostHeart(Ctx&);hostHeart(C);"; if (r == 0xb88f50) return "void hostFace(Ctx&);hostFace(C);"; if (r == 0x2014f0) return "bool hostLens(Ctx&,void(*)(Ctx&));if(hostLens(C,f_2014f0))return;"; static const u8 mv[] = {0x4c, 0x8b, 0xd9, 0x4c, 0x8b, 0xd2, 0x49, 0x83, 0xf8, 0x10}, st[] = {0x4c, 0x8b, 0xd9, 0x49, 0x83, 0xf8, 0x08, 0x72, 0x6b, 0x0f, 0xb6, 0xd2}; auto is = [&](const u8* p, size_t n) { for (size_t i = 0; i < n; i++) if (rd<u8>(r + i) != p[i]) return false; return true; }; const char* h = is(mv, sizeof mv) ? "hostMove" : is(st, sizeof st) ? "hostFill" : 0; if (h) return F("void %s(Ctx&);%s(C);return;", h, h);
  // The game surveys the computer for the publisher's usage statistics in the middle of play, on the thread every frame waits for. Nothing uses the result: left out. Found by the name of its job.
  static const char job[] = "NuEngineAnalytics::SubmitHardwareStats"; for (u32 a = r; a < r + 0xb0 && a + 7 < T1; a++) if (rd<u8>(a) == 0x4c && rd<u8>(a + 1) == 0x8d && rd<u8>(a + 2) == 0x05) { u32 t = a + 7 + rd<u32>(a + 3); if (t < im.size() - sizeof job && !memcmp(&im[t], job, sizeof job)) { bool own = true; for (u32 k = r; k + 1 < a; k++) if (rd<u8>(k) == 0xcc && rd<u8>(k + 1) == 0xcc) own = false; if (own) return "void hostSkip(Ctx&);hostSkip(C);return;"; } }
  // Slow routines that run thousands of times in one frame when a level starts: "is this object a kind of X" (walks the class tree) and sprintf (plain texts only, the rest goes on to the original)
  static const u8 kd[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x41, 0x68, 0x48, 0x8b, 0xfa, 0x48, 0x85, 0xc0, 0x75, 0x06, 0x48, 0x83, 0xc4, 0x20, 0x5f, 0xc3, 0x48, 0x8b, 0x40, 0x18, 0x48, 0x89, 0x5c, 0x24, 0x30, 0x48, 0x8d, 0x1d}, k2[] = {0x48, 0x85, 0xc0, 0x48, 0x0f, 0x45, 0xd8, 0x48, 0x8b, 0x5b, 0x18, 0x48, 0x85, 0xdb, 0x74, 0x29, 0x0f, 0x1f, 0x84, 0, 0, 0, 0, 0, 0x48, 0x8b, 0x07, 0x48, 0x39, 0x43, 0x68, 0x74, 0x25, 0x48, 0x8b, 0xd7, 0x48, 0x8b, 0xcb, 0xe8, 0xac, 0xff, 0xff, 0xff, 0x84, 0xc0, 0x75, 0x16, 0x48, 0x8b, 0x5b, 0x18, 0x48, 0x85, 0xdb, 0x75, 0xdf, 0x32, 0xc0, 0x48, 0x8b, 0x5c, 0x24, 0x30, 0x48, 0x83, 0xc4, 0x20, 0x5f, 0xc3, 0xb0, 0x01};
  static const u8 sp[] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x4c, 0x89, 0x44, 0x24, 0x18, 0x4c, 0x89, 0x4c, 0x24, 0x20, 0x55, 0x53, 0x57, 0x48, 0x8b, 0xec, 0x48, 0x83, 0xec, 0x50, 0x48, 0x83, 0x65, 0xd0, 0x00, 0x48, 0x8b, 0xfa, 0x33, 0xd2, 0x48, 0x8b, 0xd9, 0x48, 0x8d, 0x4d, 0xd8, 0x44, 0x8d, 0x42, 0x28, 0xe8}, s2[] = {0xc7, 0x45, 0xd8, 0xff, 0xff, 0xff, 0x7f, 0xc7, 0x45, 0xe8, 0x42, 0, 0, 0, 0x48, 0x89, 0x5d, 0xe0, 0x48, 0x89, 0x5d, 0xd0, 0xe8};
  if (is(kd, sizeof kd) && !memcmp(&im[r + 0x28], k2, sizeof k2)) return F("bool hostKind(Ctx&,u64,void(*)(Ctx&));if(hostKind(C,IMG+0x%xu,f_%x))return;", r + 0x28 + rd<u32>(r + 0x24), r);
  if (is(sp, sizeof sp) && !memcmp(&im[r + 0x60], s2, sizeof s2)) return F("bool hostSprintf(Ctx&,void(*)(Ctx&));if(hostSprintf(C,f_%x))return;", r);
  return ""; }
#include "regs.h"

static bool load(const char* p) {
  FILE* f = fopen(p, "rb"); if (!f) return false; fseek(f, 0, SEEK_END); vector<u8> d(ftell(f)); rewind(f); fread(d.data(), 1, d.size(), f); fclose(f);
  auto* nt = (IMAGE_NT_HEADERS64*)&d[((IMAGE_DOS_HEADER*)d.data())->e_lfanew]; if (nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt->OptionalHeader.ImageBase != IMG) return false;
  im.assign(nt->OptionalHeader.SizeOfImage, 0); auto* s = IMAGE_FIRST_SECTION(nt);
  for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) { char n[9]{}; memcpy(n, s[i].Name, 8); secs[n] = {s[i].VirtualAddress, s[i].Misc.VirtualSize}; memcpy(&im[s[i].VirtualAddress], &d[s[i].PointerToRawData], std::min(s[i].SizeOfRawData, s[i].Misc.VirtualSize)); }
  T0 = secs[".text"].va; T1 = T0 + secs[".text"].vs; Sec pd = secs[".pdata"];
  for (u32 a = pd.va; a + 12 <= pd.va + pd.vs; a += 12) {
    u32 b = rd<u32>(a), e = rd<u32>(a + 4), u = rd<u32>(a + 8); if (!b) continue; u32 root = b; u32 sv = 0;
    { int n = rd<u8>(u + 2); for (int k = 0; k < n;) { u8 q = rd<u8>(u + 4 + k * 2 + 1); int op = q & 15, in = q >> 4; if (op == 0 || op == 4 || op == 5) sv |= 1u << in; if (op == 8 || op == 9) sv |= 1u << (16 + in); k += op == 1 ? (in ? 3 : 2) : op == 4 || op == 8 ? 2 : op == 5 || op == 9 ? 3 : 1; } }
    for (int k = 0; k < 64 && (rd<u8>(u) >> 3 & 4); k++) { u32 q = u + 4 + ((rd<u8>(u + 2) + 1) & ~1) * 2; root = rd<u32>(q); u = rd<u32>(q + 8); }
    prim[root].push_back({b, e}); savedRegs[root] |= sv; owner.push_back({{b, e}, root});
  }
  std::sort(owner.begin(), owner.end(), [](auto& a, auto& b) { return a.first.b < b.first.b; }); return true;
}

static void pointers(std::set<u32>& S) {     // code addresses stored in data (vtables, callbacks), via relocations
  Sec r = secs[".reloc"]; u32 a = r.va, e = r.va + r.vs;
  while (a + 8 <= e) { u32 pg = rd<u32>(a), n = rd<u32>(a + 4); if (n < 8) break; for (u32 k = a + 8; k < a + n; k += 2) { u32 v = rd<uint16_t>(k); if (v >> 12 == 10) { u64 p = rd<u64>(pg + (v & 0xfff)) - IMG; if (p >= T0 && p < T1) S.insert((u32)p); } } a += n; }
}

static void tests(const string& dir, int N) {
  std::map<string, int> seen; Tr t; FILE* f = fopen((dir + "/tests.inc").c_str(), "w"); string tab; int k = 0; std::map<string, int> unsup;
  t.o = nullptr;
  for (auto& w : owner) for (u32 a = w.first.b; a < w.first.e;) {
    if (!t.dec(a, w.first.e)) break; auto* I = t.I; u32 at = a; a += I->size; auto& d = t.D(); string key = I->mnemonic; bool skip = false; int m = -1;
    for (int i = 0; i < d.op_count; i++) { auto& p = d.operands[i]; key += F(" %d.%d", p.type, p.size); if (p.type == X86_OP_REG) { if (regs[p.reg].n < 0) skip = true; if (regs[p.reg].hi) key += "h"; }
      if (p.type == X86_OP_MEM) { m = i; if (p.mem.base == X86_REG_RIP || p.mem.segment != X86_REG_INVALID || (p.mem.base == X86_REG_INVALID)) skip = true; } }
    u32 id = I->id; bool str = d.op_count == 2 && d.operands[0].type == X86_OP_MEM && d.operands[1].type == X86_OP_MEM || id == X86_INS_STOSB || id == X86_INS_STOSD || id == X86_INS_STOSW || id == X86_INS_STOSQ || id == X86_INS_SCASB || id == X86_INS_SCASW || id == X86_INS_SCASD || id == X86_INS_LODSB || id == X86_INS_LODSD;
    for (int i = 0; i < I->detail->groups_count; i++) { int g = I->detail->groups[i]; if (g == CS_GRP_JUMP || g == CS_GRP_CALL || g == CS_GRP_RET || g == CS_GRP_INT || g == CS_GRP_PRIVILEGE) skip = true; }
    if (id == X86_INS_CPUID || id == X86_INS_LDMXCSR || id == X86_INS_STMXCSR || id == X86_INS_STD || id == X86_INS_LEAVE || id == X86_INS_POPFQ || id == X86_INS_PUSHFQ || id == X86_INS_CLD) skip = true;
    if ((id == X86_INS_BT || id == X86_INS_BTS || id == X86_INS_BTR || id == X86_INS_BTC) && m == 0 && t.isR(1)) skip = true;
    if (skip || seen[key] >= N) continue; seen[key]++;
    bool ok = false; try { t.s.clear(); ok = t.simple(); } catch (int) {} if (!ok) { unsup[I->mnemonic]++; continue; }
    int b = -1, x = -1, sc = 1; s64 dp = 0; if (m >= 0 && !str) { auto& q = d.operands[m].mem; b = regs[q.base].n; if (q.index != X86_REG_INVALID) x = regs[q.index].n; sc = q.scale; dp = q.disp; }
    fprintf(f, "static void t_%d(Ctx&c,Fl&f){%s}\n", k, t.s.c_str());
    tab += F("{t_%d,\"%s %s\",0x%x,%d,{", k, I->mnemonic, I->op_str, at, I->size); for (int i = 0; i < I->size; i++) tab += F("%d,", I->bytes[i]); tab += F("},%d,%d,%d,%lldll,%d},\n", b, x, sc, (long long)dp, (int)str); k++;
  }
  fprintf(f, "static const Test T[]={\n%s};\n", tab.c_str()); fclose(f); printf("test forms %zu, cases %d, unsupported:", seen.size(), k); for (auto& u : unsup) printf(" %s", u.first.c_str()); puts("");
}

int main(int ac, char** av) {
  HMODULE m = LoadLibraryA(getenv("CAPSTONE_DLL") ? getenv("CAPSTONE_DLL") : "capstone.dll"); if (!m) { puts("capstone.dll not found"); return 1; }
#define G(p, n) p = (decltype(p))GetProcAddress(m, #n)
  G(p_open, cs_open); G(p_option, cs_option); G(p_malloc, cs_malloc); G(p_iter, cs_disasm_iter); G(p_reg, cs_reg_name);
  if (ac < 3 || !load(av[1])) { puts("usage: recomp <64-bit game exe> <outdir> [--test N]"); return 1; }
  string dir = av[2]; CreateDirectoryA(dir.c_str(), 0); { Tr t; initRegs(t.h); }
  if (ac > 4 && !strcmp(av[3], "--test")) { tests(dir, atoi(av[4])); return 0; }
  std::set<u32> all, taken; pointers(taken); all = taken; for (auto& p : prim) all.insert(p.first); for (auto it = all.begin(); it != all.end();) it = *it < T0 || *it >= T1 ? all.erase(it) : std::next(it);
  { u32 nt = rd<u32>(0x3c); taken.insert(rd<u32>(nt + 40)); }
  std::set<u32> loose, skipped; std::map<u32, Out> res; vector<u32> todo(all.begin(), all.end()); int nt = std::max(1u, std::thread::hardware_concurrency() * 3 / 4); vector<Tr> trs(nt);
  for (int round = 0; !todo.empty(); round++) {
    vector<Out> out(todo.size()); std::atomic<size_t> ix{0}; vector<std::thread> th;
    for (int k = 0; k < nt; k++) th.emplace_back([&, k] { for (size_t i; (i = ix++) < todo.size();) trs[k].func(todo[i], out[i]); });
    for (auto& t : th) t.join(); std::set<u32> nw;
    for (size_t i = 0; i < todo.size(); i++) { for (u32 r : out[i].refs) taken.insert(r); for (u32 c : out[i].calls) nw.insert(c);
      for (u32 r : out[i].refs) if (r >= T0 && r < T1) { auto up = std::upper_bound(owner.begin(), owner.end(), r, [](u32 a, auto& q) { return a < q.first.b; }); if (up == owner.begin() || r >= std::prev(up)->first.e) { if (!(r & 15) ? rd<u8>(r - 1) != 0 : rd<u8>(r - 1) == 0xcc || rd<u8>(r - 1) == 0xc3) { if (r & 15) loose.insert(r); nw.insert(r); } else skipped.insert(r); } } }
    for (size_t i = 0; i < todo.size(); i++) res[todo[i]] = std::move(out[i]);
    printf("round %d: %zu functions\n", round, todo.size()); todo.clear(); for (u32 c : nw) if (!res.count(c)) todo.push_back(c);
  }
  for (auto& r : res) skipped.erase(r.first); printf("small stubs found by address use %zu, code addresses left alone %zu:", loose.size(), skipped.size()); int sk = 0; for (u32 r : skipped) if (sk++ < 40) printf(" %x", r); puts("");
  assignRegisters(res, taken, nt);
  std::map<string, int> traps; size_t bytes = 0, insns = 0, tb = 0, bj = 0, un = 0; for (auto& r : res) { for (auto& t : r.second.traps) traps[t]++; bytes += r.second.code.size(); insns += r.second.insns; tb += r.second.tables; bj += r.second.badjmp; un += r.first & 15 ? 1 : 0; }
  std::set<u32> split; if (FILE* f = fopen("recomp/split.txt", "r")) { char b[200]; while (fgets(b, 200, f)) if (*b != '#') split.insert((u32)strtoul(b, 0, 16)); fclose(f); }   // functions that need the never-faulting memory access
  int files = 0; auto it = res.begin(); vector<string> names;
  while (it != res.end()) {
    string body; std::set<u32> decl; for (size_t n = 0; it != res.end() && n < 40000; ++it) { n += it->second.insns; { string t = it->second.code; if (string h = nativeFor(it->first); !h.empty()) t.insert(t.find('{') + 1, h); if (split.count(it->first)) for (size_t q = 0; (q = t.find("<u", q)) != string::npos; q += 2) { char k = q ? t[q - 1] : 0, b = q > 1 ? t[q - 2] : 0; if ((k == 'L' || k == 'S') && t[q + 2] != '8' && !isalnum((u8)b) && b != '_') t.insert(q++, "U"); } body += t; } for (u32 c : it->second.calls) decl.insert(c); }
    string all_ = "#include \"x64.h\"\n#define TAIL [[clang::musttail]] return\n"; for (u32 d : decl) all_ += F("void f_%x(Ctx&);\n", d); all_ += body; string pth = dir + F("/g%03d.cpp", files++); { std::string old; if (FILE* f = fopen(pth.c_str(), "rb")) { fseek(f, 0, SEEK_END); old.resize(ftell(f)); rewind(f); fread(old.data(), 1, old.size(), f); fclose(f); } if (old == all_) continue; }   // unchanged files keep their date, so only real changes are compiled again
    FILE* f = fopen(pth.c_str(), "wb"); if (!f) { puts("cannot write output"); return 1; } fwrite(all_.data(), 1, all_.size(), f); fclose(f);
  }
  for (int k = files; k < 400; k++) remove((dir + F("/g%03d.cpp", k)).c_str());   // left over from an earlier, longer output
  FILE* f = fopen((dir + "/table.cpp").c_str(), "wb"); fputs("#include \"x64.h\"\n", f); for (auto& r : res) fprintf(f, "void f_%x(Ctx&);\n", r.first);
  fputs("struct FnEnt{u32 rva;Fn fn;};extern const FnEnt g_fns[]={\n", f); for (auto& r : res) fprintf(f, "{0x%x,f_%x},\n", r.first, r.first); fprintf(f, "};extern const u32 g_nfns=%zu;\n", res.size()); fclose(f);
  printf("functions %zu (unaligned %zu), instructions %zu, files %d, %.0f MB, jump tables %zu, unresolved register jumps %zu\ntraps:", res.size(), un, insns, files, bytes / 1e6, tb, bj);
  vector<std::pair<int, string>> v; for (auto& t : traps) v.push_back({t.second, t.first}); std::sort(v.rbegin(), v.rend()); for (auto& t : v) printf(" %s:%d", t.second.c_str(), t.first); puts("");
}
