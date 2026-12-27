#include "dxbc.h"
#include <array>
#include <cmath>
#include <cstring>
#include <map>
typedef uint32_t u32; typedef std::vector<u32> W; using std::string;
namespace {
enum K { F, S, U };                      // how a vec4 value is typed
struct Opd { u32 type = 0, mode = 0, mask = 0, sw[4] = {0, 1, 2, 3}, nc = 0, mod = 0, dim = 0; u32 idx[3] = {}; bool rel[3] = {}; u32 relReg[3] = {}, relComp[3] = {}; u32 imm[4] = {}; };
struct Fail { string s; };

struct Conv {
  W cap, dec, glob, fn, body; u32 next = 1; std::map<W, u32> cache; ShaderInfo* info; const u32* t; u32 n; bool ps;
  u32 ext, tVoid, tBool, tF, tI, tU, vF, vI, vU, vB, v2F, v3F, fnT; W iface;
  std::map<u32, u32> tmp, in, out, cb, tex, smp, texTy; std::map<u32, bool> cmpTex; W vars; u32 icb = 0, icbN = 0, depth = 0, killed = 0, flat = 0; u32 inputBody = 0;
  struct Sig { string name; u32 idx, sv, type, reg, mask; }; std::vector<Sig> isg, osg; std::map<u32, u32> interp; bool open = true;

  u32 id() { return next++; }
  u32 fals() { W k{42, tBool}; auto it = cache.find(k); if (it != cache.end()) return it->second; u32 r = id(); op(glob, 42, {tBool, r}); return cache[k] = r; }
  static void op(W& w, u32 o, const W& a) { w.push_back(((u32)a.size() + 1) << 16 | o); w.insert(w.end(), a.begin(), a.end()); }
  u32 glob1(u32 o, const W& a, bool resFirst = true) { W k{o}; k.insert(k.end(), a.begin(), a.end()); auto it = cache.find(k); if (it != cache.end()) return it->second; u32 r = id(); W b{r}; b.insert(b.end(), a.begin(), a.end()); op(glob, o, b); return cache[k] = r; }
  u32 con(u32 ty, u32 v) { W k{43, ty, v}; auto it = cache.find(k); if (it != cache.end()) return it->second; u32 r = id(); op(glob, 43, {ty, r, v}); return cache[k] = r; }
  u32 conc(u32 ty, const W& v) { W k{44, ty}; k.insert(k.end(), v.begin(), v.end()); auto it = cache.find(k); if (it != cache.end()) return it->second; u32 r = id(); W a{ty, r}; a.insert(a.end(), v.begin(), v.end()); op(glob, 44, a); return cache[k] = r; }
  u32 ptr(u32 sc, u32 ty) { return glob1(32, {sc, ty}); }
  u32 var(u32 sc, u32 ty) { u32 r = id(); if (sc == 7) op(vars, 59, {ptr(sc, ty), r, sc}); else op(glob, 59, {ptr(sc, ty), r, sc}); return r; }
  u32 E(u32 o, u32 ty, W a) { u32 r = id(); a.insert(a.begin(), {ty, r}); op(body, o, a); return r; }
  u32 X(u32 e, u32 ty, W a) { a.insert(a.begin(), {ext, e}); return E(12, ty, a); }
  void store(u32 p, u32 v) { op(body, 62, {p, v}); } u32 load(u32 ty, u32 p) { return E(61, ty, {p}); }
  u32 vt(K k) { return k == F ? vF : k == S ? vI : vU; } u32 st(K k) { return k == F ? tF : k == S ? tI : tU; }
  u32 cast(u32 v, K a, K b) { return a == b ? v : E(124, vt(b), {v}); }
  u32 splat(K k, u32 bits) { u32 c = con(st(k), bits); return conc(vt(k), {c, c, c, c}); }
  void label(u32 l) { op(body, 248, {l}); open = true; } void br(u32 l) { if (open) op(body, 249, {l}); open = false; }

  Opd opd(u32& p) {
    Opd o; u32 k = t[p++]; u32 nc = k & 3; o.nc = nc == 2 ? 4 : nc; o.type = (k >> 12) & 0xff; o.mode = (k >> 2) & 3; o.dim = (k >> 20) & 3;
    if (nc == 2) { if (o.mode == 0) o.mask = (k >> 4) & 15; else if (o.mode == 1) for (int i = 0; i < 4; i++) o.sw[i] = (k >> (4 + 2 * i)) & 3; else for (int i = 0; i < 4; i++) o.sw[i] = (k >> 4) & 3; } else { o.mask = 1; for (int i = 0; i < 4; i++) o.sw[i] = 0; }
    for (u32 e = k; e >> 31;) { e = t[p++]; if ((e & 63) == 1) o.mod = (e >> 6) & 3; }
    if (o.type == 4) { for (u32 i = 0; i < o.nc; i++) o.imm[i] = t[p++]; if (o.nc == 1) o.imm[1] = o.imm[2] = o.imm[3] = o.imm[0]; for (int i = 0; i < 4; i++) o.sw[i] = i; return o; }
    for (u32 d = 0; d < o.dim; d++) { u32 r = (k >> (22 + 3 * d)) & 7; if (r == 0 || r == 3) o.idx[d] = t[p++]; if (r == 2 || r == 3) { Opd q = opd(p); if (q.type != 0 || q.rel[0]) throw Fail{"relative index not from a temp"}; o.rel[d] = true; o.relReg[d] = q.idx[0]; o.relComp[d] = q.sw[0]; } if (r == 1 || r > 3) throw Fail{"index kind"}; }
    return o; }
  u32 index(const Opd& o, int d) { u32 i = con(tI, o.idx[d]); if (!o.rel[d]) return i; u32 v = E(81, tU, {load(vU, tmp.at(o.relReg[d])), o.relComp[d]}); v = E(124, tI, {v}); return o.idx[d] ? E(128, tI, {v, i}) : v; }
  u32 src(const Opd& o, K want) {
    u32 v; K have = U;
    switch (o.type) {
      case 0: if (!tmp.count(o.idx[0])) throw Fail{"temp"}; v = load(vU, tmp[o.idx[0]]); break;
      case 1: if (!in.count(o.idx[0])) throw Fail{"undeclared input"}; v = load(vU, in[o.idx[0]]); break;
      case 2: v = load(vU, out.at(o.idx[0])); break;
      case 4: { W c; for (int i = 0; i < 4; i++) c.push_back(con(st(want), o.imm[i])); v = conc(vt(want), c); have = want; break; }
      case 8: { u32 s = o.idx[0]; if (!cb.count(s)) throw Fail{"undeclared cbuffer"}; v = load(vF, E(65, ptr(2, vF), {cb[s], con(tI, 0), index(o, 1)})); have = F; break; }
      case 9: { if (!icb) throw Fail{"icb"}; v = load(vU, E(65, ptr(6, vU), {icb, index(o, 0)})); break; }
      default: throw Fail{"source operand type " + std::to_string(o.type)};
    }
    if (o.type != 4 && !(o.sw[0] == 0 && o.sw[1] == 1 && o.sw[2] == 2 && o.sw[3] == 3)) v = E(79, vt(have), {v, v, o.sw[0], o.sw[1], o.sw[2], o.sw[3]});
    v = cast(v, have, want);
    if (o.mod & 2) v = want == F ? X(4, vF, {v}) : X(5, vt(want), {v}); if (o.mod & 1) v = E(want == F ? 127 : 126, vt(want), {v});
    return v; }
  void dst(const Opd& o, u32 v, K k, bool sat = false) {
    if (o.type == 13) return; if (sat) v = X(81, vF, {v, splat(F, 0), splat(F, 0x3f800000)});
    if (o.type == 12) { store(depth, E(81, tF, {cast(v, k, F), 0})); return; }
    u32 p = o.type == 0 ? tmp.at(o.idx[0]) : o.type == 2 ? out.at(o.idx[0]) : throw Fail{"destination operand type"}; v = cast(v, k, U);
    if (o.mask != 15) { u32 old = load(vU, p); W a{old, v}; for (u32 i = 0; i < 4; i++) a.push_back(o.mask >> i & 1 ? 4 + i : i); v = E(79, vU, a); } store(p, v); }
  u32 bools(u32 b) { return E(169, vU, {b, splat(U, ~0u), splat(U, 0)}); }
  u32 nz(u32 v) { return E(171, vB, {v, splat(U, 0)}); }
  u32 cond(const Opd& o, bool nonzero) { return E(nonzero ? 171 : 170, tBool, {E(81, tU, {src(o, U), 0}), con(tU, 0)}); }
  u32 vec4of(u32 s) { return E(80, vF, {s, s, s, s}); }

  static u32 rd(const uint8_t* d, size_t o) { u32 v; memcpy(&v, d + o, 4); return v; }
  void sig(const uint8_t* c, std::vector<Sig>& v) { u32 k = rd(c, 0); for (u32 i = 0; i < k; i++) { const uint8_t* e = c + 8 + 24 * i; v.push_back({string((const char*)c + rd(e, 0)), rd(e, 4), rd(e, 8), rd(e, 12), rd(e, 16), rd(e, 20) & 0xff}); } }

  // Declarations come first in the token stream; collect which textures are used with comparison before typing them.
  void scan() { for (u32 i = 2; i < n;) { u32 k = t[i], o = k & 0x7ff, l = o == 53 ? t[i + 1] : (k >> 24) & 0x7f; if (!l) throw Fail{"bad token"}; if (o == 71 || o == 70 || o == 126) { u32 p = i + 1; for (u32 e = k; e >> 31;) e = t[p++]; opd(p); opd(p); Opd r = opd(p); cmpTex[r.idx[0]] = true; } i += l; } }

  void decl(u32 o, u32 k, u32 p) {
    if (o == 104) { for (u32 i = 0; i < t[p]; i++) tmp[i] = var(7, vU); return; }
    if (o == 106) return;
    Opd d = opd(p);
    switch (o) {
      case 89: { u32 s = d.idx[0], sz = d.idx[1]; if (!sz) sz = 4096; u32 arr = id(); op(glob, 28, {arr, vF, con(tU, sz)}); op(dec, 71, {arr, 6, 16}); u32 str = id(); op(glob, 30, {str, arr}); op(dec, 71, {str, 2}); op(dec, 72, {str, 0, 35, 0}); u32 v = var(2, str); op(dec, 71, {v, 34, 0}); op(dec, 71, {v, 33, s + (ps ? 16 : 0)}); cb[s] = v; info->cbMask |= 1u << s; info->cbVecs[s & 15] = sz; break; }
      case 90: { u32 s = d.idx[0]; u32 v = var(0, glob1(26, {})); op(dec, 71, {v, 34, 1}); op(dec, 71, {v, 33, s + (ps ? 32 : 96)}); smp[s] = v; info->smpMask |= 1u << s; break; }
      case 88: { u32 s = d.idx[0], dim = (k >> 11) & 31; u32 sd = dim == 3 ? 1 : dim == 5 ? 2 : dim == 6 ? 3 : 99; if (sd == 99 || (t[p] & 15) != 5) throw Fail{"texture type " + std::to_string(dim)}; u32 ty = glob1(25, {tF, sd, cmpTex.count(s) ? 1u : 0u, 0, 0, 1, 0}); u32 v = var(0, ty); op(dec, 71, {v, 34, 1}); op(dec, 71, {v, 33, s + (ps ? 0 : 64)}); tex[s] = v; texTy[s] = ty; info->texMask |= 1u << s; info->texDim[s & 31] = dim; break; }
      case 95: case 98: in[d.idx[0]]; if (o == 98) { u32 m = (k >> 11) & 15; interp[d.idx[0]] = m; } break;
      case 96: case 97: case 99: case 100: in[d.idx[0]]; break;
      case 101: case 102: case 103: if (d.type == 12) { if (!depth) depth = var(6, tF); } else if (!out.count(d.idx[0])) out[d.idx[0]] = var(6, vU); break;
      default: throw Fail{"declaration " + std::to_string(o)};
    } }

  void inputs() {        // fills private uvec4 registers from the real shader inputs, at the start of main
    u32 spec = 0; for (auto& r : in) { u32 reg = r.first; r.second = var(6, vU); u32 cur = 0; bool plain = false; K kind = F;
      for (auto& s : isg) if (s.reg == reg) {
        bool pos = s.sv == 1 && ps, face = s.sv == 9, vid = s.sv == 6, iid = s.sv == 8;
        if (pos) { u32 v = var(1, vF); op(dec, 71, {v, 11, 15}); iface.push_back(v); u32 q = load(vF, v); u32 w = E(136, tF, {con(tF, 0x3f800000), E(81, tF, {q, 3})}); cur = cast(E(82, vF, {w, q, 3}), F, U); }
        else if (face) { u32 v = var(1, tBool); op(dec, 71, {v, 11, 17}); iface.push_back(v); u32 q = E(169, tU, {load(tBool, v), con(tU, ~0u), con(tU, 0)}); u32 i = 0; while (!(s.mask >> i & 1)) i++; cur = E(82, vU, {q, cur ? cur : splat(U, 0), i}); }
        else if (vid || iid) { u32 v = var(1, tI); op(dec, 71, {v, 11, vid ? 42u : 43u}); iface.push_back(v); u32 q = E(124, tU, {load(tI, v)}); u32 i = 0; while (!(s.mask >> i & 1)) i++; cur = E(82, vU, {q, cur ? cur : splat(U, 0), i}); }
        else { if (!plain) kind = s.type == 1 ? U : s.type == 2 ? S : F; plain = true; } }
      if (plain) { if (ps) kind = F; u32 v = var(1, vt(kind)); op(dec, 71, {v, 30, reg}); if (ps) { u32 m = interp.count(reg) ? interp[reg] : 2; if (m == 1) op(dec, 71, {v, 14}); if (m == 3 || m == 5) op(dec, 71, {v, 16}); if (m == 4 || m == 5) op(dec, 71, {v, 13}); } iface.push_back(v); info->inRegs |= 1u << reg; u32 q = load(vt(kind), v);
        if (!ps && kind == F) { if (!spec) { spec = id(); op(glob, 50, {tU, spec, 0}); op(dec, 71, {spec, 1, 0}); } u32 b = E(171, tBool, {E(199, tU, {spec, con(tU, 1u << reg)}), con(tU, 0)}); u32 bb = E(80, vB, {b, b, b, b}); q = E(169, vF, {bb, E(79, vF, {q, q, 2, 1, 0, 3}), q}); }
        u32 f = cast(q, kind, U); if (cur) { u32 m = 0; for (auto& s : isg) if (s.reg == reg && (s.sv == 9 || s.sv == 6 || s.sv == 8)) m |= s.mask; W a{cur, f}; for (u32 i = 0; i < 4; i++) a.push_back(m >> i & 1 ? i : 4 + i); f = E(79, vU, a); } cur = f; }
      store(r.second, cur ? cur : splat(U, 0)); }
    for (auto& o : out) store(o.second, splat(U, 0)); if (killed) store(killed, fals()); }

  void outputs() {
    if (killed) { u32 a = id(), b = id(); u32 c = load(tBool, killed); op(body, 247, {b, 0}); op(body, 250, {c, a, b}); label(a); op(body, 252, {}); label(b); }
    std::map<u32, bool> done; for (auto& o : out) { u32 r = o.first; bool pos = false; u32 loc = r; for (auto& s : osg) if (s.reg == r) { if (!ps && s.sv == 1) pos = true; if (ps) loc = s.idx; }
      u32 v = var(3, vF); op(dec, 71, pos ? W{v, 11, 0} : W{v, 30, loc}); if (pos) op(dec, 71, {v, 18}); iface.push_back(v); if (!pos) info->outRegs |= 1u << loc; store(v, cast(load(vU, o.second), U, F)); }
    if (depth) { u32 v = var(3, tF); op(dec, 71, {v, 11, 22}); iface.push_back(v); store(v, load(tF, depth)); info->writesDepth = true; } }

  struct Flow { char k; u32 a, b, c; bool els; }; std::vector<Flow> fl;
  void ins(u32 o, u32 k, u32 p) {
    bool sat = k >> 13 & 1; int off[3] = {}; bool hasOff = false;
    for (u32 e = k; e >> 31;) { e = t[p++]; if ((e & 63) == 1) { for (int i = 0; i < 3; i++) { off[i] = (int)(e >> (9 + 4 * i) & 15); if (off[i] > 7) off[i] -= 16; hasOff |= off[i] != 0; } } }
    if (!open && o != 18 && o != 21 && o != 22) label(id());        // code after ret/break
    auto un = [&](u32 e) { Opd d = opd(p); dst(d, X(e, vF, {src(opd(p), F)}), F, sat); };
    auto bi = [&](u32 e, K kk, bool ex = false) { Opd d = opd(p); u32 a = src(opd(p), kk), b = src(opd(p), kk); dst(d, ex ? X(e, vt(kk), {a, b}) : E(e, vt(kk), {a, b}), kk, sat); };
    auto cmp = [&](u32 e, K kk) { Opd d = opd(p); u32 a = src(opd(p), kk), b = src(opd(p), kk); dst(d, bools(E(e, vB, {a, b})), U); };
    auto dot = [&](int c) { Opd d = opd(p); u32 a = src(opd(p), F), b = src(opd(p), F); if (c < 4) { u32 ty = c == 3 ? v3F : v2F; W x{a, a, 0, 1}, y{b, b, 0, 1}; if (c == 3) x.push_back(2), y.push_back(2); a = E(79, ty, x); b = E(79, ty, y); } dst(d, vec4of(E(148, tF, {a, b})), F, sat); };
    switch (o) {
      case 0: bi(129, F); break; case 56: bi(133, F); break; case 14: bi(136, F); break; case 51: bi(79, F, true); break; case 52: bi(80, F, true); break;
      case 50: { Opd d = opd(p); u32 a = src(opd(p), F), b = src(opd(p), F), c = src(opd(p), F); dst(d, E(129, vF, {E(133, vF, {a, b}), c}), F, sat); break; }
      case 15: dot(2); break; case 16: dot(3); break; case 17: dot(4); break;
      case 54: { Opd d = opd(p); Opd s = opd(p); bool f = sat || s.mod; dst(d, src(s, f ? F : U), f ? F : U, sat); break; }
      case 55: { Opd d = opd(p); u32 c = nz(src(opd(p), U)); Opd a = opd(p), b = opd(p); bool f = sat || a.mod || b.mod; K kk = f ? F : U; u32 x = src(a, kk), y = src(b, kk); dst(d, E(169, vt(kk), {c, x, y}), kk, sat); break; }
      case 25: un(29); break; case 47: un(30); break; case 68: un(32); break; case 75: un(31); break; case 26: un(10); break; case 64: un(2); break; case 65: un(8); break; case 66: un(9); break; case 67: un(3); break;
      case 77: { Opd a = opd(p), b = opd(p); u32 v = src(opd(p), F); u32 s = a.type != 13 ? X(13, vF, {v}) : 0, c = b.type != 13 ? X(14, vF, {v}) : 0; if (s) dst(a, s, F, sat); if (c) dst(b, c, F, sat); break; }
      case 49: cmp(184, F); break; case 29: cmp(190, F); break; case 24: cmp(180, F); break; case 57: cmp(183, F); break;
      case 34: cmp(177, S); break; case 33: cmp(175, S); break; case 32: cmp(170, U); break; case 39: cmp(171, U); break; case 79: cmp(176, U); break; case 80: cmp(174, U); break;
      case 1: bi(199, U); break; case 60: bi(197, U); break; case 87: bi(198, U); break; case 30: bi(128, U); break; case 36: bi(42, S, true); break; case 37: bi(39, S, true); break; case 83: bi(41, U, true); break; case 84: bi(38, U, true); break;
      case 41: case 42: case 85: { Opd d = opd(p); K kk = o == 42 ? S : U; u32 a = src(opd(p), kk), b = E(199, vU, {src(opd(p), U), splat(U, 31)}); dst(d, E(o == 41 ? 196 : o == 42 ? 195 : 194, vt(kk), {a, b}), kk); break; }
      case 59: { Opd d = opd(p); dst(d, E(200, vU, {src(opd(p), U)}), U); break; } case 40: { Opd d = opd(p); dst(d, E(126, vI, {src(opd(p), S)}), S); break; }
      case 35: case 82: { Opd d = opd(p); u32 a = src(opd(p), U), b = src(opd(p), U), c = src(opd(p), U); dst(d, E(128, vU, {E(132, vU, {a, b}), c}), U); break; }
      case 38: case 81: { Opd h = opd(p), l = opd(p); if (h.type != 13) throw Fail{"64-bit multiply"}; u32 a = src(opd(p), U), b = src(opd(p), U); dst(l, E(132, vU, {a, b}), U); break; }
      case 27: { Opd d = opd(p); dst(d, E(110, vI, {src(opd(p), F)}), S); break; } case 28: { Opd d = opd(p); dst(d, E(109, vU, {X(80, vF, {src(opd(p), F), splat(F, 0)})}), U); break; }
      case 43: { Opd d = opd(p); dst(d, E(111, vF, {src(opd(p), S)}), F, sat); break; } case 86: { Opd d = opd(p); dst(d, E(112, vF, {src(opd(p), U)}), F, sat); break; }
      case 11: case 122: case 123: { Opd d = opd(p); dst(d, E(207, vF, {src(opd(p), F)}), F, sat); break; } case 12: case 124: case 125: { Opd d = opd(p); dst(d, E(208, vF, {src(opd(p), F)}), F, sat); break; }
      case 69: case 72: case 74: case 71: case 70: case 73: case 109: case 126: {
        Opd d = opd(p), c = opd(p), r = opd(p), s = opd(p); u32 T = r.idx[0]; if (!tex.count(T) || !smp.count(s.idx[0])) throw Fail{"undeclared texture"}; int nc = info->texDim[T & 31] == 3 ? 2 : 3; u32 cf = src(c, F); W a{cf, cf, 0, 1}; if (nc == 3) a.push_back(2); u32 co = E(79, nc == 3 ? v3F : v2F, a);
        u32 si = E(86, glob1(27, {texTy[T]}), {load(texTy[T], tex[T]), load(glob1(26, {}), smp[s.idx[0]])}); W tail; u32 bits = 0; W opsv; auto sc = [&](Opd q) { return E(81, tF, {src(q, F), 0}); }; u32 v = 0;
        u32 offId = 0; if (hasOff) { W oc; for (int i = 0; i < nc; i++) oc.push_back(con(tI, (u32)off[i])); offId = conc(glob1(23, {tI, (u32)nc}), oc); }
        auto finish = [&](u32 opc, u32 ty, W q) { if (offId) { bits |= 8; opsv.push_back(offId); } if (bits) { q.push_back(bits); q.insert(q.end(), opsv.begin(), opsv.end()); } return E(opc, ty, q); };
        if (o == 69) v = finish(ps ? 87 : (bits = 2, opsv = {con(tF, 0)}, 88), vF, {si, co}); else if (o == 74) { bits = 1; opsv = {sc(opd(p))}; v = finish(87, vF, {si, co}); } else if (o == 72) { bits = 2; opsv = {sc(opd(p))}; v = finish(88, vF, {si, co}); }
        else if (o == 73) { u32 dx = src(opd(p), F), dy = src(opd(p), F); W x{dx, dx, 0, 1}, y{dy, dy, 0, 1}; if (nc == 3) x.push_back(2), y.push_back(2); bits = 4; u32 ty = nc == 3 ? v3F : v2F; opsv = {E(79, ty, x), E(79, ty, y)}; v = finish(88, vF, {si, co}); }
        else if (o == 71) { u32 ref = sc(opd(p)); bits = 2; opsv = {con(tF, 0)}; v = vec4of(finish(90, tF, {si, co, ref})); } else if (o == 70) { u32 ref = sc(opd(p)); v = vec4of(finish(89, tF, {si, co, ref})); }
        else if (o == 109) v = finish(96, vF, {si, co, con(tI, s.sw[0])}); else { u32 ref = sc(opd(p)); v = finish(97, vF, {si, co, ref}); }
        if (!(r.sw[0] == 0 && r.sw[1] == 1 && r.sw[2] == 2 && r.sw[3] == 3)) v = E(79, vF, {v, v, r.sw[0], r.sw[1], r.sw[2], r.sw[3]}); dst(d, v, F, sat); break; }
      case 13: { u32 c = cond(opd(p), k >> 18 & 1); store(killed, E(166, tBool, {load(tBool, killed), c})); break; }     // applied at the end so derivatives stay valid
      case 62: op(body, 253, {}); open = false; break;
      case 63: { u32 c = cond(opd(p), k >> 18 & 1), a = id(), b = id(); op(body, 247, {b, 0}); op(body, 250, {c, a, b}); label(a); op(body, 253, {}); label(b); break; }
      case 31: { u32 c = cond(opd(p), k >> 18 & 1), a = id(), e = id(), m = id(); op(body, 247, {m, 0}); op(body, 250, {c, a, e}); label(a); fl.push_back({'i', e, m, 0, false}); break; }
      case 18: { auto& f = fl.back(); br(f.b); label(f.a); f.els = true; break; }
      case 21: { auto f = fl.back(); fl.pop_back(); br(f.b); if (!f.els) { label(f.a); br(f.b); } label(f.b); break; }
      case 48: { u32 h = id(), b = id(), c = id(), m = id(); br(h); label(h); op(body, 246, {m, c, 0}); br(b); label(b); fl.push_back({'l', h, c, m, false}); break; }
      case 22: { auto f = fl.back(); fl.pop_back(); br(f.b); label(f.b); br(f.a); label(f.c); break; }
      case 2: case 7: case 3: case 8: { Flow* f = 0; for (auto& q : fl) if (q.k == 'l') f = &q; if (!f) throw Fail{"break outside loop"}; u32 to = o == 2 || o == 3 ? f->c : f->b; if (o == 2 || o == 7) br(to); else { u32 c = cond(opd(p), k >> 18 & 1), b = id(), a = id(); op(body, 247, {b, 0}); op(body, 250, {c, a, b}); label(a); br(to); label(b); } break; }
      case 58: break;
      default: throw Fail{"instruction " + std::to_string(o)};
    } }

  // ---- see ShaderPlace
  static double rnd(u32 a, u32 b, u32 c, u32 d) { u32 h = 2166136261u; for (u32 v : {a, b, c, d}) { h = (h ^ v) * 16777619u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; } return (h % 200003u) / 50000.0 - 2.0; }
  struct Num { double v = 0; bool ok = false; };
  bool numbers(const std::vector<std::pair<u32, u32>>& code_, u32 tr, u32 outReg, double res[4]) { std::map<u32, std::array<Num, 4>> T, O; auto val = [&](const Opd& o, int c) { Num x; u32 w = o.sw[c]; if (o.type == 0) { if (!o.rel[0]) x = T[o.idx[0]][w]; } else if (o.type == 2) x = O[o.idx[0]][w]; else if (o.type == 1) x = {rnd(tr, 1, o.idx[0], w), !o.rel[0]}; else if (o.type == 8) x = {rnd(tr, 100 + o.idx[0], o.idx[1], w), !o.rel[0] && !o.rel[1]}; else if (o.type == 4) { float f; memcpy(&f, &o.imm[w], 4); x = {f, true}; } if (o.mod & 2) x.v = fabs(x.v); if (o.mod & 1) x.v = -x.v; return x; };
    for (auto& c : code_) { u32 k = t[c.first], o = c.second, p = c.first + 1; for (u32 e = k; e >> 31;) e = t[p++]; if (o == 62) break; if (o == 58) continue; if (o == 18 || o == 21 || o == 22 || o == 23 || o == 31 || o == 48 || o == 63 || o == 76 || (o >= 2 && o <= 8 && o != 5) || o == 10) return false; Opd d = opd(p); std::array<Num, 4> r; int ns = o == 54 || o == 68 || o == 75 ? 1 : o == 0 || o == 56 || o == 14 || (o >= 15 && o <= 17) ? 2 : o == 50 ? 3 : 0; if (k >> 13 & 1) ns = 0;
      if (ns) { Opd s[3]; for (int i = 0; i < ns; i++) s[i] = opd(p); if (o >= 15 && o <= 17) { Num x{0, true}; for (u32 i = 0; i < o - 13; i++) { Num a = val(s[0], i), b = val(s[1], i); x.v += a.v * b.v; x.ok &= a.ok && b.ok; } r.fill(x); } else for (int i = 0; i < 4; i++) { Num a = val(s[0], i), b = ns > 1 ? val(s[1], i) : Num{0, true}, e = ns > 2 ? val(s[2], i) : Num{0, true}; r[i].ok = a.ok && b.ok && e.ok; r[i].v = o == 54 ? a.v : o == 0 ? a.v + b.v : o == 56 ? a.v * b.v : o == 14 ? a.v / b.v : o == 50 ? a.v * b.v + e.v : o == 68 ? 1 / sqrt(a.v) : sqrt(a.v); } }
      auto put = [&](const Opd& q) { if (q.type != 0 && q.type != 2) return; auto& R = (q.type ? O : T)[q.idx[0]]; for (int i = 0; i < 4; i++) if (q.mask >> i & 1) R[i] = r[i]; }; put(d); if (o == 77 || o == 38 || o == 78 || o == 81 || o == 142) { r = {}; put(opd(p)); } }
    for (int i = 0; i < 4; i++) { Num x = O[outReg][i]; if (!x.ok || !std::isfinite(x.v)) return false; res[i] = x.v; } return true; }
  void place(const std::vector<std::pair<u32, u32>>& code_) { u32 in_ = ~0u, out_ = ~0u; for (auto& s : isg) if (!strcasecmp_(s.name, "POSITION") && !s.idx) in_ = s.reg; for (auto& s : osg) if (!strcasecmp_(s.name, "SV_POSITION")) out_ = s.reg; if (in_ == ~0u || out_ == ~0u) return; double a[2][4]; for (u32 tr = 0; tr < 2; tr++) if (!numbers(code_, tr, out_, a[tr])) return;
    for (int w = 0; w < 14; w++) for (int c = 0; c < 14; c++) if (info->cbMask >> w & 1 && info->cbMask >> c & 1 && w != c) for (int m = -1; m < 14; m++) if (m < 0 || info->cbMask >> m & 1) { bool ok = true; for (u32 tr = 0; tr < 2 && ok; tr++) { auto W = [&](int r, int k) { return rnd(tr, 100 + w, r, k); }; auto V = [&](int r, int k) { return rnd(tr, 100 + c, r, k); }; double q[3]; for (int k = 0; k < 3; k++) { q[k] = W(3, k); for (int i = 0; i < 3; i++) q[k] += rnd(tr, 1, in_, i) * W(i, k); }
          if (m >= 0) { double e[3], l = 0, z = 0; for (int k = 0; k < 3; k++) { e[k] = V(8, k) - q[k]; l += e[k] * e[k]; z += W(2, k) * W(2, k); } for (int k = 0; k < 3; k++) q[k] += e[k] / sqrt(l) * sqrt(z) * rnd(tr, 100 + m, 15, 0); } for (int k = 0; k < 4; k++) { double x = V(3, k); for (int i = 0; i < 3; i++) x += q[i] * V(i, k); if (fabs(x - a[tr][k]) > 1e-5 * (1 + fabs(x))) ok = false; } } if (ok) { info->place = {true, w, c, m}; return; } } }
  static int strcasecmp_(const string& a, const char* b) { size_t i = 0; for (; i < a.size() && b[i]; i++) if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return 1; return i < a.size() || b[i]; }

  void run(const void* data, size_t size, W& spv) {
    const uint8_t* d = (const uint8_t*)data; if (size < 32 || memcmp(d, "DXBC", 4)) throw Fail{"not DXBC"}; const uint8_t* code = 0; u32 cn = rd(d, 28);
    for (u32 i = 0; i < cn; i++) { const uint8_t* c = d + rd(d, 32 + 4 * i); if (!memcmp(c, "SHEX", 4) || !memcmp(c, "SHDR", 4)) code = c + 8; if (!memcmp(c, "ISGN", 4)) sig(c + 8, isg); if (!memcmp(c, "OSGN", 4)) sig(c + 8, osg); }
    if (!code) throw Fail{"no code"}; W tok(rd(code, 4)); memcpy(tok.data(), code, tok.size() * 4); t = tok.data(); n = (u32)tok.size(); u32 kind = t[0] >> 16; if (kind > 1) throw Fail{"stage"}; ps = kind == 0; info->pixel = ps;
    tVoid = glob1(19, {}); tBool = glob1(20, {}); tF = glob1(22, {32}); tI = glob1(21, {32, 1}); tU = glob1(21, {32, 0}); vF = glob1(23, {tF, 4}); vI = glob1(23, {tI, 4}); vU = glob1(23, {tU, 4}); vB = glob1(23, {tBool, 4}); v2F = glob1(23, {tF, 2}); v3F = glob1(23, {tF, 3}); fnT = glob1(33, {tVoid}); ext = id();
    scan(); W fnBody; bool started = false; std::vector<std::pair<u32, u32>> code_;
    for (u32 i = 2; i < n;) { u32 k = t[i], o = k & 0x7ff, l = o == 53 ? t[i + 1] : (k >> 24) & 0x7f;
      if (o == 53) { if ((k >> 11) == 3) { icbN = (l - 2) / 4; W rows; for (u32 r = 0; r < icbN; r++) { W c; for (int j = 0; j < 4; j++) c.push_back(con(tU, t[i + 2 + r * 4 + j])); rows.push_back(conc(vU, c)); } u32 arr = glob1(28, {vU, con(tU, icbN)}); u32 init = conc(arr, rows); icb = id(); op(glob, 59, {ptr(6, arr), icb, 6, init}); } }
      else if (o >= 88 && o <= 106) { u32 p = i + 1; for (u32 e = k; e >> 31;) e = t[p++]; decl(o, k, p); } else { if (o == 13) info->kills = true; code_.push_back({i, o}); } i += l; }
    if (info->kills) killed = var(6, tBool);
    if (!ps) try { place(code_); } catch (Fail&) {}
    // body is a separate function so an early return still runs the output code
    u32 mainId = id(), bodyId = id(), l0 = id(); op(body, 248, {l0}); inputs(); op(body, 57, {tVoid, id(), bodyId}); outputs(); op(body, 253, {}); W mainB = body; body.clear();
    open = true; for (auto& c : code_) ins(c.second, t[c.first], c.first + 1); if (open) op(body, 253, {}); W bodyB = body;
    for (auto& s : isg) if (!ps) info->inputs.push_back({s.name, s.idx, s.reg, s.type});
    W o{0x07230203, 0x00010300, 0, next, 0}; auto add = [&](const W& w) { o.insert(o.end(), w.begin(), w.end()); };
    op(o, 17, {1}); if (dxbcKeepNan) { op(o, 17, {4466}); const char x[24] = "SPV_KHR_float_controls"; W a(6); memcpy(a.data(), x, 24); op(o, 10, a); } { W a{ext}; u32 z[4] = {}; memcpy(z, "GLSL.std.450", 12); a.insert(a.end(), z, z + 4); op(o, 11, a); } op(o, 14, {0, 1});
    { W a{ps ? 4u : 0u, mainId, 0x6e69616d, 0}; a.insert(a.end(), iface.begin(), iface.end()); op(o, 15, a); } if (dxbcKeepNan) op(o, 16, {mainId, 4461, 32}); if (ps) { op(o, 16, {mainId, 7}); if (depth) op(o, 16, {mainId, 12}); }
    add(dec); add(glob); op(o, 54, {tVoid, mainId, 0, fnT}); add(mainB); op(o, 56, {}); op(o, 54, {tVoid, bodyId, 0, fnT}); op(o, 248, {id()}); add(vars); add(bodyB); op(o, 56, {}); o[3] = next; spv = o; }
};
}
bool dxbcKeepNan = false;
bool dxbcToSpirv(const void* d, size_t s, std::vector<uint32_t>& spv, ShaderInfo& info, string& err) { info = {}; Conv c; c.info = &info; try { c.run(d, s, spv); return true; } catch (Fail& f) { err = f.s; } catch (std::exception& e) { err = e.what(); } return false; }
