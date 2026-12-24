/* The geometry coprocessor's commands. Registers as in gte.h: 16 bit ones are kept extended to 32 bit. */
#include "rec.h"
#include "state.h"
typedef C Cpu;
typedef long long s64; typedef unsigned u32; typedef unsigned char u8;
GteRegs g_gte; int mips_hi, mips_lo;
#define D g_gte.d
#define C g_gte.c
#define FE 0x80000000u
#if defined(__arm__)
GI s64 row(u32 m, u32 xy, int c, int z) { s64 a = (s64)c * z; int lo = (int)a, hi = (int)(a >> 32); __asm__("smlald %0, %1, %2, %3" : "+r"(lo), "+r"(hi) : "r"(m), "r"(xy)); return ((s64)hi << 32) | (u32)lo; }
#else
GI s64 row(u32 m, u32 xy, int c, int z) { return (s64)((short)m * (short)xy) + (s64)((short)(m >> 16) * (short)(xy >> 16)) + (s64)c * z; }
#endif
static u8 s_divt[258];
void gte_start(void) { int i; for (i = 0; i < 257; i++) { int q = (0x40000 / (i + 0x100) + 1) / 2 - 0x101; s_divt[i] = q < 0 ? 0 : q; } }
GI u32 divi(u32 n, u32 d) { int sh, r1, r2, r3; u32 q; if (n >= d * 2) return 0x1ffff;
	sh = __builtin_clz(d) - 16; r1 = (d << sh) & 0x7fff; r2 = s_divt[(r1 + 0x40) >> 7] + 0x101; r3 = ((0x80 - (r2 * (r1 + 0x8000))) >> 8) & 0x1ffff;
	q = (u32)((((unsigned long long)(u32)(((u32)(r2 * r3) + 0x80) >> 8) * (n << sh)) + 0x8000) >> 16); return q > 0x1ffff ? 0x1ffff : q; }
GI void push(u32 *f, int z) { if (z & ~0xffff) { z = z < 0 ? 0 : 0xffff; *f |= FE | 1 << 18; } D[16] = D[17]; D[17] = D[18]; D[18] = D[19]; D[19] = z; }
GI int lim(u32 *f, int v, int lo, int hi, u32 bit) { if (v < lo) { *f |= bit; return lo; } if (v > hi) { *f |= bit; return hi; } return v; }
GI u32 persp(u32 xy, int z, u32 *flag) { u32 f = *flag, h, hh; int m1, m2, m3, sz, sx, sy, t, hi; s64 px, py;
	m1 = (int)C[5] + (int)(row(C[0], xy, (short)C[1], z) >> 12); m2 = (int)C[6] + (int)(row(C[1] >> 16 | C[2] << 16, xy, (int)C[2] >> 16, z) >> 12); m3 = (int)C[7] + (int)(row(C[3], xy, (short)C[4], z) >> 12);
	D[25] = m1; D[26] = m2; D[27] = m3;
	if (m1 != (short)m1) { m1 = m1 < 0 ? -0x8000 : 0x7fff; f |= FE | 1 << 24; }
	if (m2 != (short)m2) { m2 = m2 < 0 ? -0x8000 : 0x7fff; f |= FE | 1 << 23; }
	sz = m3; if (sz & ~0xffff) { sz = sz < 0 ? 0 : 0xffff; f |= FE | 1 << 18; }
	if (m3 != (short)m3) { m3 = m3 < 0 ? -0x8000 : 0x7fff; f |= 1 << 22; }
	D[9] = m1; D[10] = m2; D[11] = m3; D[16] = D[17]; D[17] = D[18]; D[18] = D[19]; D[19] = sz;
	hh = C[26] & 0xffff; if (hh >= (u32)sz * 2) { f |= FE | 1 << 17; h = 0x1ffff; } else h = divi(hh, sz);
	px = (s64)(int)C[24] + (s64)m1 * (int)h; py = (s64)(int)C[25] + (s64)m2 * (int)h;
	if (px != (int)px) f |= px > 0 ? FE | 1 << 16 : FE | 1 << 15;
	if (py != (int)py) f |= py > 0 ? FE | 1 << 16 : FE | 1 << 15;
	hi = (int)(px >> 32); t = (int)(px >> 16); if (hi > 32767) t = 0x7fffffff; if (t > 0x3ff || t < -0x400) { t = t < 0 ? -0x400 : 0x3ff; f |= FE | 1 << 14; } sx = t;
	hi = (int)(py >> 32); t = (int)(py >> 16); if (hi > 32767) t = 0x7fffffff; if (t > 0x3ff || t < -0x400) { t = t < 0 ? -0x400 : 0x3ff; f |= FE | 1 << 13; } sy = t;
	D[12] = D[13]; D[13] = D[14]; D[14] = (sx & 0xffff) | (u32)sy << 16; *flag = f; return h; }
GI void depthq(u32 h, u32 f) { s64 a = (s64)(int)C[28] + (s64)(short)C[27] * (int)h; int v; if (a != (int)a) f |= a > 0 ? FE | 1 << 16 : FE | 1 << 15; D[24] = (u32)a;
	v = (int)(a >> 12); if (v < 0 || v > 0x1000) { f |= 1 << 12; v = v < 0 ? 0 : 0x1000; } D[8] = v; C[31] = f; }
#define NOI __attribute__((noinline))
static NOI void rtpsLong(void) { u32 f = 0, h = persp(D[0], (short)D[1], &f); depthq(h, f); }
static NOI void rtptLong(void) { u32 f = 0, h; persp(D[0], (short)D[1], &f); persp(D[2], (short)D[3], &f); h = persp(D[4], (short)D[5], &f); depthq(h, f); }
/* The same for a point with nothing out of range (no flag to set): about a third of the work. Anything unusual: nothing is written yet, and the long way does it all again */
#if defined(__arm__)
GI int row12(int t, u32 m, u32 xy, int c, int z) { int lo, hi; __asm__("smull %0, %1, %2, %3" : "=&r"(lo), "=&r"(hi) : "r"(c), "r"(z)); __asm__("smlald %0, %1, %2, %3" : "+r"(lo), "+r"(hi) : "r"(m), "r"(xy)); t += (u32)lo >> 12; return t + (int)((u32)hi << 20); }
GI int smlaw(int a, int b, int s) { int r; __asm__("smlawb %0, %1, %2, %3" : "=r"(r) : "r"(b), "r"(s), "r"(a)); return r; }
#else
GI int row12(int t, u32 m, u32 xy, int c, int z) { return t + (int)(row(m, xy, c, z) >> 12); }
GI int smlaw(int a, int b, int s) { return a + (int)((s64)b * (short)s >> 16); }
#endif
typedef struct { int m1, m2, m3; u32 xy, h; } Pt;
#define CAM u32 a0 = C[0], a2 = C[2], ma = C[1] >> 16 | a2 << 16, a3 = C[3], hh = C[26] & 0xffff; int c1 = (short)C[1], c2 = (int)a2 >> 16, c4 = (short)C[4], ox = C[24], oy = C[25]; if ((ox | oy) & 0xffff) goto slow; ox >>= 16; oy >>= 16;
#define POINT(o, vxy, vz) { u32 xy = vxy, d, r1, r2, r3, n; int z = (short)(vz), sh, sx, sy; o.m1 = row12(C[5], a0, xy, c1, z); o.m2 = row12(C[6], ma, xy, c2, z); o.m3 = row12(C[7], a3, xy, c4, z); \
	if ((((u32)o.m1 + 0x8000) | ((u32)o.m2 + 0x8000) | (u32)o.m3 << 1) >> 16 || o.m3 < 0) goto slow; d = o.m3; if (hh >= d * 2) goto slow; \
	sh = __builtin_clz(d) - 16; r1 = d << sh; r2 = s_divt[(r1 - 0x8000 + 0x40) >> 7] + 0x101; r3 = ((0x80 - r2 * r1) >> 8) & 0x1ffff; n = (r2 * r3 + 0x80) >> 8; \
	{ unsigned long long w_ = (unsigned long long)n * (hh << sh) + 0x8000; o.h = (u32)(w_ >> 16); } if (o.h > 0x1ffff) o.h = 0x1ffff; \
	sx = smlaw(ox, o.h, o.m1); sy = smlaw(oy, o.h, o.m2); if (((u32)(sx + 0x400) | (u32)(sy + 0x400)) >> 11) goto slow; o.xy = (sx & 0xffff) | (u32)sy << 16; }
GI void ptEnd(const Pt *o) { int v; s64 a = (s64)(int)C[28] + (s64)(short)C[27] * (int)o->h; u32 f = 0; D[25] = D[9] = o->m1; D[26] = D[10] = o->m2; D[27] = D[11] = o->m3; if (a != (int)a) f = a > 0 ? FE | 1 << 16 : FE | 1 << 15; D[24] = (u32)a;
	v = (int)(a >> 12); if ((u32)v > 0x1000) { f |= 1 << 12; v = v < 0 ? 0 : 0x1000; } D[8] = v; C[31] = f; }
void gte_0x0180001(void) { Pt o; CAM POINT(o, D[0], D[1]) D[16] = D[17]; D[17] = D[18]; D[18] = D[19]; D[19] = o.m3; D[12] = D[13]; D[13] = D[14]; D[14] = o.xy; ptEnd(&o); return;
slow: rtpsLong(); }
void gte_0x0280030(void) { Pt o, p, q; CAM POINT(o, D[0], D[1]) POINT(p, D[2], D[3]) POINT(q, D[4], D[5]) D[16] = D[19]; D[17] = o.m3; D[18] = p.m3; D[19] = q.m3; D[12] = o.xy; D[13] = p.xy; D[14] = q.xy; ptEnd(&q); return;
slow: rtptLong(); }
void gte_0x1400006(void) { int x0 = (short)D[12], y0 = (int)D[12] >> 16, x1 = (short)D[13], y1 = (int)D[13] >> 16, x2 = (short)D[14], y2 = (int)D[14] >> 16; s64 a = (s64)x0 * (y1 - y2) + (s64)x1 * (y2 - y0) + (s64)x2 * (y0 - y1);
	C[31] = a == (int)a ? 0 : a > 0 ? FE | 1 << 16 : FE | 1 << 15; D[24] = (u32)a; }
/* results of three rows into MAC and IR */
GI void irs(u32 *f, int m1, int m2, int m3, int lm) { int lo = lm ? 0 : -0x8000; D[25] = m1; D[26] = m2; D[27] = m3;
	D[9] = lim(f, m1, lo, 0x7fff, FE | 1 << 24); D[10] = lim(f, m2, lo, 0x7fff, FE | 1 << 23); D[11] = lim(f, m3, lo, 0x7fff, 1 << 22); }
GI u32 ovf(s64 a, int k) { return a > 0x7ffffffffffLL ? FE | 1 << (30 - k) : a < -0x80000000000LL ? FE | 1 << (27 - k) : 0; }
GI void mvmva(int sf, int mx, int v, int cv, int lm) { const u32 *m = C + mx * 8; u32 xy, f = 0; int z, sh = sf * 12; s64 a, b, c;
	if (v == 3) { xy = (D[9] & 0xffff) | D[10] << 16; z = (short)D[11]; } else { xy = D[v * 2]; z = (short)D[v * 2 + 1]; }
	a = row(m[0], xy, (short)m[1], z); b = row(m[1] >> 16 | m[2] << 16, xy, (int)m[2] >> 16, z); c = row(m[3], xy, (short)m[4], z);
	if (cv != 3) { const u32 *t = C + 5 + cv * 8; a += (s64)(int)t[0] << 12; b += (s64)(int)t[1] << 12; c += (s64)(int)t[2] << 12; f = ovf(a, 0) | ovf(b, 1) | ovf(c, 2); }
	irs(&f, (int)(a >> sh), (int)(b >> sh), (int)(c >> sh), lm); C[31] = f; }
#define MV(op) void gte_##op(void) { mvmva(op >> 19 & 1, op >> 17 & 3, op >> 15 & 3, op >> 13 & 3, op >> 10 & 1); }
MV(0x0480012) MV(0x0486012) MV(0x0498012) MV(0x049e012) MV(0x041e012) MV(0x04a6412) MV(0x04da412) MV(0x048e012) MV(0x0496012) MV(0x04a6012)
/* MAC to the colour FIFO */
GI void rgb(u32 *f) { u32 r = lim(f, (int)D[25] >> 4, 0, 255, 1 << 21), g = lim(f, (int)D[26] >> 4, 0, 255, 1 << 20), b = lim(f, (int)D[27] >> 4, 0, 255, 1 << 19); D[20] = D[21]; D[21] = D[22]; D[22] = r | g << 8 | b << 16 | (D[6] & 0xff000000u); }
GI void dpc(u32 *f, u32 c) { int i0 = D[8], m[3], k; for (k = 0; k < 3; k++) { int v = (int)(c >> 8 * k & 255) << 16; int t = lim(f, (int)((((s64)(int)C[21 + k] << 12) - v) >> 12), -0x8000, 0x7fff, k == 0 ? FE | 1 << 24 : k == 1 ? FE | 1 << 23 : 1 << 22); m[k] = (int)((v + (s64)t * i0) >> 12); }
	irs(f, m[0], m[1], m[2], 0); rgb(f); }
void gte_0x0780010(void) { u32 f = 0; dpc(&f, D[6]); C[31] = f; }
/* the colour times light, plain or with the fog; m: the three results before the shift */
GI void ccol(u32 *f) { u32 c = D[6]; irs(f, (int)((c & 255) * D[9]) >> 8, (int)((c >> 8 & 255) * D[10]) >> 8, (int)((c >> 16 & 255) * D[11]) >> 8, 1); rgb(f); }
GI void fog(u32 *f, const int *v, int lm) { int i0 = D[8], m[3], k; for (k = 0; k < 3; k++) { int t = lim(f, (int)((((s64)(int)C[21 + k] << 12) - v[k]) >> 12), -0x8000, 0x7fff, k == 0 ? FE | 1 << 24 : k == 1 ? FE | 1 << 23 : 1 << 22); m[k] = (int)((v[k] + (s64)t * i0) >> 12); } irs(f, m[0], m[1], m[2], lm); rgb(f); }
GI void cfog(u32 *f, int lm) { u32 c = D[6]; int v[3], k; for (k = 0; k < 3; k++) v[k] = (int)(c >> 8 * k & 255) * (int)D[9 + k] << 4; fog(f, v, lm); }
#define NCOL(op, n, last) void gte_##op(void) { u32 f = 0; int k; for (k = 0; k < n; k++) { mvmva(1, 1, k, 3, 1); mvmva(1, 2, 3, 1, 1); last; } C[31] = f; }
NCOL(0x0c8041e, 1, irs(&f, D[25], D[26], D[27], 1); rgb(&f)) NCOL(0x0d80420, 3, irs(&f, D[25], D[26], D[27], 1); rgb(&f)) NCOL(0x108041b, 1, ccol(&f)) NCOL(0x118043f, 3, ccol(&f)) NCOL(0x0e80413, 1, cfog(&f, 1)) NCOL(0x0f80416, 3, cfog(&f, 1))
void gte_0x138041c(void) { u32 f = 0; mvmva(1, 2, 3, 1, 1); ccol(&f); C[31] = f; }
void gte_0x1280414(void) { u32 f = 0; mvmva(1, 2, 3, 1, 1); cfog(&f, 1); C[31] = f; }
void gte_0x0680029(void) { u32 f = 0; cfog(&f, 0); C[31] = f; }
void gte_0x0980011(void) { u32 f = 0; int v[3], k; for (k = 0; k < 3; k++) v[k] = (int)D[9 + k] << 12; fog(&f, v, 0); C[31] = f; }
GI void avsz(int s, int w) { s64 a = (s64)s * (short)w; int v = (int)(a >> 12); D[24] = (u32)a; C[31] = 0; if (v < 0 || v > 0xffff) { C[31] = FE | 1 << 18; v = v < 0 ? 0 : 0xffff; } D[7] = v; }
void gte_0x158002d(void) { avsz(D[17] + D[18] + D[19], C[29]); }
void gte_0x168002e(void) { avsz(D[16] + D[17] + D[18] + D[19], C[30]); }
void gte_0x0f8002a(void) { u32 f = 0; dpc(&f, D[20]); dpc(&f, D[20]); dpc(&f, D[20]); C[31] = f; }
GI void sqr(int sh) { u32 f = 0; int a = (short)D[9], b = (short)D[10], c = (short)D[11]; irs(&f, a * a >> sh, b * b >> sh, c * c >> sh, 1); C[31] = f; }
void gte_0x0a00428(void) { sqr(0); }
void gte_0x0a80428(void) { sqr(12); }
GI void op(int sh) { u32 f = 0; int a = (short)D[9], b = (short)D[10], c = (short)D[11], d1 = (short)C[0], d2 = (short)C[2], d3 = (short)C[4]; irs(&f, (c * d2 - b * d3) >> sh, (a * d3 - c * d1) >> sh, (b * d1 - a * d2) >> sh, 0); C[31] = f; }
void gte_0x170000c(void) { op(0); }
void gte_0x178000c(void) { op(12); }
GI void gp(int sf, int add) { u32 f = 0; int i0 = (short)D[8], sh = sf * 12; s64 a = (short)D[9] * i0, b = (short)D[10] * i0, c = (short)D[11] * i0; if (add) { a += (s64)(int)D[25] << sh; b += (s64)(int)D[26] << sh; c += (s64)(int)D[27] << sh; } irs(&f, (int)(a >> sh), (int)(b >> sh), (int)(c >> sh), 0); rgb(&f); C[31] = f; }
void gte_0x190003d(void) { gp(0, 0); }
void gte_0x198003d(void) { gp(1, 0); }
void gte_0x1a0003e(void) { gp(0, 1); }
void gte_0x1a8003e(void) { gp(1, 1); }


/* ---- The game's own routines that bring the triangles of its models to the screen, written anew: the translated ones took a third of a picture's instructions on a slow phone.
   Same lists, byte for byte (PC: CHECKW=1 runs both and compares). A point that belongs to several triangles is worked out once: the store is emptied for every object, in GsSortObject4J ---- */
#define HW(a) void h_##a(Cpu *c)
#define RG(n) c->r[n]
#define FMASK 0x7f85e000u
typedef unsigned short u16; typedef struct { u32 key, xy, f; int z, h; } WPt; typedef struct { u32 key, col; u8 u, v; } WNrm;
static NOSAVE WPt s_wp[256]; static NOSAVE WNrm s_wn[128]; static NOSAVE u32 s_wgen, s_dpKey, s_dpOut; static NOSAVE int s_dpI, s_dpOk;
void world_object(void) { s_wgen += 0x10000; s_dpOk = 0; if (!(s_wgen & 0xffff0000u)) { int i; for (i = 0; i < 256; i++) s_wp[i].key = 0; for (i = 0; i < 128; i++) s_wn[i].key = 0; s_wgen = 0x10000; } }
/* nothing in the setting that could overflow in the depth cue: then its two flags never come */
GI int wPlain(void) { int a = (short)C[27], b = (int)C[28]; a = a < 0 ? -a : a; b = b < 0 ? -b : b; return s_wgen && b >= 0 && a < 0x2000 && b < 0x30000000; }
static NOI void wLong(WPt *w, u32 vxy, int vz) { u32 f = 0; w->h = persp(vxy, (short)vz, &f); w->xy = D[14]; w->z = D[19]; w->f = f; }
GI void wPoint(WPt *w, u32 vxy, u32 vz) { Pt o; CAM POINT(o, vxy, vz) w->xy = o.xy; w->z = o.m3; w->h = o.h; w->f = 0; return; slow: wLong(w, vxy, vz); }
static NOI void wMake(WPt *w, const u32 *v) { wPoint(w, v[0], v[1]); }
GI const WPt *wGet(const u32 *vt, u32 i) { WPt *w = &s_wp[i & 255]; if (w->key != (s_wgen | i)) { w->key = s_wgen | i; wMake(w, vt + i * 2); } return w; }
GI int wTurn(u32 a, u32 b, u32 c) { int x0 = (short)a, y0 = (int)a >> 16, x1 = (short)b, y1 = (int)b >> 16, x2 = (short)c, y2 = (int)c >> 16; return (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0); }
GI int wDepth(int h) { int v = (int)(((s64)(int)C[28] + (s64)(short)C[27] * h) >> 12); return v < 0 ? 0 : v > 0x1000 ? 0x1000 : v; }
GI int wAvg(int s, int w) { int v = (int)((s64)s * (short)w >> 12); return v < 0 ? 0 : v > 0xffff ? 0xffff : v; }
static NOI u32 wFogMake(u32 col, int i0) { u32 o = col & 0xff000000u; int k; for (k = 0; k < 3; k++) { int v = (int)(col >> 8 * k & 255) << 16, t = (int)((((s64)(int)C[21 + k] << 12) - v) >> 12); t = t < -0x8000 ? -0x8000 : t > 0x7fff ? 0x7fff : t; t = (int)((v + (s64)t * i0) >> 12) >> 4; o |= (u32)(t < 0 ? 0 : t > 255 ? 255 : t) << 8 * k; } s_dpKey = col; s_dpI = i0; s_dpOut = o; s_dpOk = 1; return o; }
GI u32 wFog(u32 col, int i0) { return s_dpOk && s_dpKey == col && s_dpI == i0 ? s_dpOut : wFogMake(col, i0); }
#define W4(q, o) (*(u32 *)((q) + (o)))
#define W2(q, o) (*(u16 *)((q) + (o)))
#define LINK(q, qa, e, len) { u32 *e_ = (e); W4(q, 0) = (*e_ & 0xffffff) | (len); *e_ = (qa) & 0xffffff; }
#define TRI3(i, j, k) const WPt *w_ = wGet(vt, W2(p, i)); u32 xa = w_->xy, xb, xd, f = w_->f; int z = w_->z; w_ = wGet(vt, W2(p, j)); xb = w_->xy; f |= w_->f; z += w_->z; w_ = wGet(vt, W2(p, k)); xd = w_->xy; f |= w_->f; z += w_->z;
#define OTB(a) ((u32 *)P(L32((a) + 4)))
void f_800215c4(Cpu *), f_80021958(Cpu *), f_8001dad4(Cpu *), f_800201bc(Cpu *), f_80020520(Cpu *);
/* textured four-cornered, one colour with fog: 32 bytes in, 40 out */
static void w215c4(Cpu *c) { const u8 *p = (const u8 *)P(RG(4)); const u32 *vt = (const u32 *)P(RG(5)); u32 qa = RG(6); u8 *q = (u8 *)P(qa); int n = RG(7), sh = L32(RG(29) + 16) & 31; u32 *ot = OTB(L32(RG(29) + 20));
	for (; n > 0; n--, p += 32) { TRI3(24, 26, 28) const WPt *e;
		if ((f & FMASK) || wTurn(xa, xb, xd) <= 0) continue; e = wGet(vt, W2(p, 30)); if (e->f & FMASK) continue; z = wAvg(z + e->z, C[30]);
		W4(q, 4) = (wFog(W4(p, 20), wDepth(e->h)) & 0xffffff) | (u32)(p[3] & 254) << 24; W4(q, 8) = xa; W4(q, 12) = W4(p, 4); W4(q, 16) = xb; W4(q, 20) = W4(p, 8); W4(q, 24) = xd; W2(q, 28) = W2(p, 12); W4(q, 32) = e->xy; W2(q, 36) = W2(p, 16);
		LINK(q, qa, ot + (z >> sh), 0x9000000u) q += 40; qa += 40; }
	RG(2) = qa; }
/* the same with a colour for every corner: 44 in, 52 out */
static void w21958(Cpu *c) { const u8 *p = (const u8 *)P(RG(4)); const u32 *vt = (const u32 *)P(RG(5)); u32 qa = RG(6); u8 *q = (u8 *)P(qa); int n = RG(7), sh = L32(RG(29) + 16) & 31; u32 *ot = OTB(L32(RG(29) + 20));
	for (; n > 0; n--, p += 44) { TRI3(36, 38, 40) const WPt *e; u32 hi; int i0;
		if ((f & FMASK) || wTurn(xa, xb, xd) <= 0) continue; e = wGet(vt, W2(p, 42)); if (e->f & FMASK) continue; z = wAvg(z + e->z, C[30]); i0 = wDepth(e->h); hi = W4(p, 28) & 0xff000000u;
		W4(q, 4) = (wFog(W4(p, 20), i0) & 0xffffff) | (u32)(p[3] & 254) << 24; W4(q, 16) = (wFog(W4(p, 24), i0) & 0xffffff) | hi; W4(q, 28) = wFog(W4(p, 28), i0); W4(q, 40) = wFog(W4(p, 32), i0);
		W4(q, 8) = xa; W4(q, 12) = W4(p, 4); W4(q, 20) = xb; W4(q, 24) = W4(p, 8); W4(q, 32) = xd; W2(q, 36) = W2(p, 12); W4(q, 44) = e->xy; W2(q, 48) = W2(p, 16);
		LINK(q, qa, ot + (z >> sh), 0xc000000u) q += 52; qa += 52; }
	RG(2) = qa; }
/* the ground: a near one is drawn once more in four parts */
#define MID(o, a, b) { const short *a_ = (const short *)(a), *b_ = (const short *)(b); wPoint(&o, (u32)((a_[0] + b_[0]) >> 1 & 0xffff) | (u32)((a_[1] + b_[1]) >> 1) << 16, (u32)((a_[2] + b_[2]) >> 1)); }
static void w1dad4(Cpu *c) { const u8 *p = (const u8 *)P(RG(4)); const u32 *vt = (const u32 *)P(RG(5)); u32 qa = RG(6); u8 *q = (u8 *)P(qa); int n = RG(7), sh = L32(RG(29) + 16) & 31; u32 *ot = OTB(L32(RG(29) + 20));
	for (; n > 0; n--, p += 32) { u32 ia = W2(p, 24), ib = W2(p, 26), id = W2(p, 28), ie = W2(p, 30); WPt P4[4], M[5]; u32 *e, col, code; int z, k;
		P4[0] = *wGet(vt, ia); P4[1] = *wGet(vt, ib); P4[2] = *wGet(vt, id); if (wTurn(P4[0].xy, P4[1].xy, P4[2].xy) <= 0) continue; P4[3] = *wGet(vt, ie);
		z = P4[0].z; if (P4[1].z > z) z = P4[1].z; if (P4[2].z > z) z = P4[2].z; else if (P4[3].z > z) z = P4[3].z; z >>= 2;     /* as the original: the fourth is not looked at when the third is the farthest */ e = ot + (z >> sh); code = (u32)(p[3] & 254) << 24;
		k = (int)(P4[0].f | P4[1].f | P4[2].f) < 0; if (k && z >= 250) continue; col = (wFog(W4(p, 20), wDepth(P4[3].h)) & 0xffffff) | code;
		if (!k) { W4(q, 4) = col; W4(q, 8) = P4[0].xy; W4(q, 12) = W4(p, 4); W4(q, 16) = P4[1].xy; W4(q, 20) = W4(p, 8); W4(q, 24) = P4[2].xy; W2(q, 28) = W2(p, 12); W4(q, 32) = P4[3].xy; W2(q, 36) = W2(p, 16); LINK(q, qa, e + 1, 0x9000000u) q += 40; qa += 40; }
		if (z >= 250) continue;
		{ const short *a = (const short *)(vt + ia * 2), *b = (const short *)(vt + ib * 2), *d = (const short *)(vt + id * 2), *g = (const short *)(vt + ie * 2); const WPt *S[4][4] = { { &P4[0], &M[0], &M[1], &M[4] }, { &M[0], &P4[1], &M[4], &M[2] }, { &M[1], &M[4], &P4[2], &M[3] }, { &M[4], &M[2], &M[3], &P4[3] } };
			u32 u0 = p[4], v0 = p[5], u1 = p[8], v1 = p[9], u2 = p[12], v2 = p[13], u3 = p[16], v3 = p[17], cl = (u32)W2(p, 6) << 16, tp = (u32)W2(p, 10) << 16, U[4][4];
			u32 t01 = (u0 + u1) >> 1 | (v0 + v1) >> 1 << 8, t02 = (u0 + u2) >> 1 | (v0 + v2) >> 1 << 8, t13 = (u1 + u3) >> 1 | (v1 + v3) >> 1 << 8, t23 = (u2 + u3) >> 1 | (v2 + v3) >> 1 << 8, tc = (u0 + u1 + u2 + u3) >> 2 | (v0 + v1 + v2 + v3) >> 2 << 8;
			U[0][0] = W4(p, 4); U[0][1] = tp | t01; U[0][2] = t02; U[0][3] = tc; U[1][0] = cl | t01; U[1][1] = W4(p, 8); U[1][2] = tc; U[1][3] = t13; U[2][0] = cl | t02; U[2][1] = tp | tc; U[2][2] = u2 | v2 << 8; U[2][3] = t23; U[3][0] = cl | tc; U[3][1] = tp | t13; U[3][2] = t23; U[3][3] = u3 | v3 << 8;
			MID(M[0], a, b) MID(M[1], a, d) MID(M[2], b, g) MID(M[3], d, g)
			wPoint(&M[4], (u32)((a[0] + b[0] + d[0] + g[0]) >> 2 & 0xffff) | (u32)((a[1] + b[1] + d[1] + g[1]) >> 2) << 16, (u32)((a[2] + b[2] + d[2] + g[2]) >> 2));
			for (k = 0; k < 4; k++) { const WPt **s = S[k]; const u32 *t = U[k]; if ((s[0]->f | s[1]->f | s[2]->f | s[3]->f) & FMASK) continue;
				W4(q, 4) = col; W4(q, 8) = s[0]->xy; W4(q, 12) = t[0]; W4(q, 16) = s[1]->xy; W4(q, 20) = t[1]; W4(q, 24) = s[2]->xy; W4(q, 28) = t[2]; W4(q, 32) = s[3]->xy; W4(q, 36) = t[3]; LINK(q, qa, e, 0x9000000u) q += 40; qa += 40; } } }
	RG(2) = qa; }
/* figures: a shining layer from the direction of the corner's normal, and the skin with light */
static NOI void wNrmMake(WNrm *w, const u32 *v) { D[0] = v[0]; D[1] = (short)v[1]; D[6] = 0x808080; gte_0x0486012(); w->u = ((int)D[25] >> 7) + 32; w->v = ((int)D[26] >> 7) - 32; gte_0x108041b(); w->col = D[22] & 0xffffff; }
GI const WNrm *wNrm(const u32 *nt, u32 i) { WNrm *w = &s_wn[i & 127]; if (w->key != (s_wgen | i)) { w->key = s_wgen | i; wNrmMake(w, nt + i * 2); } return w; }
static void w201bc(Cpu *c) { const u8 *p = (const u8 *)P(RG(4)); const u32 *vt = (const u32 *)P(RG(5)), *nt = (const u32 *)P(RG(6)); u32 qa = RG(7), sp = RG(29), hi = (u32)L8(sp - 40 + 19) << 24, amb = L8(0x800dd07cu) | L8(0x800dd07du) << 8 | L8(0x800dd07eu) << 16 | 38u << 24; u8 *q = (u8 *)P(qa); int n = L32(sp + 16), sh = L32(sp + 20) & 31; u32 *ot = OTB(L32(sp + 24));
	for (; n > 0; n--, p += 28) { TRI3(18, 22, 26) const WNrm *k; u32 *e;
		if ((f & FMASK) || wTurn(xa, xb, xd) <= 0) continue; e = ot + (wAvg(z, C[29]) >> sh);
		W4(q, 4) = amb; W4(q, 8) = xa; W4(q, 16) = xb; W4(q, 24) = xd; W4(q, 40) = xa; W4(q, 52) = xb; W4(q, 64) = xd; W4(q, 44) = W4(p, 4); W4(q, 56) = W4(p, 8); W2(q, 68) = W2(p, 12);
		k = wNrm(nt, W2(p, 16)); W4(q, 12) = k->u | k->v << 8 | 29229u << 16; W4(q, 36) = k->col | 52u << 24; k = wNrm(nt, W2(p, 20)); W4(q, 20) = k->u | k->v << 8 | 123u << 16; W4(q, 48) = k->col | hi; k = wNrm(nt, W2(p, 24)); q[28] = k->u; q[29] = k->v; W4(q, 60) = k->col | hi;
		W4(q, 0) = (*e & 0xffffff) | 0x7000000u; W4(q, 32) = (qa & 0xffffff) | 0x9000000u; *e = (qa + 32) & 0xffffff; q += 72; qa += 72; }
	RG(2) = qa; }
static void w20520(Cpu *c) { const u8 *p = (const u8 *)P(RG(4)); const u32 *vt = (const u32 *)P(RG(5)), *nt = (const u32 *)P(RG(6)); u32 qa = RG(7), sp = RG(29), hi = (u32)L8(sp - 48 + 19) << 24, amb = L8(0x800dd07cu) | L8(0x800dd07du) << 8 | L8(0x800dd07eu) << 16 | 46u << 24; u8 *q = (u8 *)P(qa); int n = L32(sp + 16), sh = L32(sp + 20) & 31; u32 *ot = OTB(L32(sp + 24));
	for (; n > 0; n--, p += 36) { TRI3(22, 26, 30) const WPt *g; const WNrm *k; u32 xg, *e;
		if ((f & FMASK) || wTurn(xa, xb, xd) <= 0) continue; g = wGet(vt, W2(p, 34)); if (g->f & FMASK) continue; xg = g->xy; e = ot + (wAvg(z + g->z, C[30]) >> sh);
		W4(q, 4) = amb; W4(q, 8) = xa; W4(q, 16) = xb; W4(q, 24) = xd; W4(q, 32) = xg; W4(q, 48) = xa; W4(q, 60) = xb; W4(q, 72) = xd; W4(q, 84) = xg; W4(q, 52) = W4(p, 4); W4(q, 64) = W4(p, 8); W2(q, 76) = W2(p, 12); W2(q, 88) = W2(p, 16);
		k = wNrm(nt, W2(p, 20)); W4(q, 12) = k->u | k->v << 8 | 29229u << 16; W4(q, 44) = k->col | 60u << 24; k = wNrm(nt, W2(p, 24)); W4(q, 20) = k->u | k->v << 8 | 123u << 16; W4(q, 56) = k->col | hi;
		k = wNrm(nt, W2(p, 28)); q[28] = k->u; q[29] = k->v; W4(q, 68) = k->col | hi; k = wNrm(nt, W2(p, 32)); q[36] = k->u; q[37] = k->v; W4(q, 80) = k->col | hi;
		W4(q, 0) = (*e & 0xffffff) | 0x9000000u; W4(q, 40) = (qa & 0xffffff) | 0xc000000u; *e = (qa + 40) & 0xffffff; q += 92; qa += 92; }
	RG(2) = qa; }
#ifdef PCTEST
extern int g_steps; static u8 cmpA[0x200000], cmpB[0x200000]; int g_checkW; static int s_cmpN, s_cmpBad, s_cmpOld;
static void both(Cpu *c, void (*w)(Cpu *), void (*f)(Cpu *), const char *nm) { extern void hle_log(const char *, ...); Cpu a = *c; GteRegs g = g_gte; int i; u32 end, sp = c->r[29] & 0x1fffff;
	__builtin_memcpy(cmpA, g_ram, sizeof cmpA); w(c); end = c->r[2] & 0x1fffff; __builtin_memcpy(cmpB, g_ram, sizeof cmpB); __builtin_memcpy(g_ram, cmpA, sizeof cmpA); g_gte = g; f(&a); s_cmpN++;
	if (a.r[2] != c->r[2]) { if (s_cmpBad++ < 20) hle_log("CHECKW %s: end %x, should be %x\n", (u32)nm, c->r[2], a.r[2]); }
	else for (i = 0x10000; i < 0x200000; i += 4) if (*(u32 *)(cmpB + i) != *(u32 *)(g_ram + i) && !(i >= (int)end && i < (int)end + 100) && !(i < (int)sp + 16 && i > (int)sp - 200)) { if (s_cmpBad++ < 20) hle_log("CHECKW %s: at %x is %x, should be %x (list ends at %x)\n", (u32)nm, i, *(u32 *)(cmpB + i), *(u32 *)(g_ram + i), end); break; }
	if (s_cmpN % 2000 == 0) hle_log("CHECKW %d calls compared, %d wrong; %d went to the old way\n", s_cmpN, s_cmpBad, s_cmpOld); *c = a; }
#define ROUTE(a, w) HW(a) { if (!wPlain()) { s_cmpOld++; f_##a(c); return; } if (g_checkW && g_steps % g_checkW == 0) { both(c, w, f_##a, #a); return; } w(c); }
#else
#define ROUTE(a, w) HW(a) { if (!wPlain()) { f_##a(c); return; } w(c); }
#endif
ROUTE(800215c4, w215c4) ROUTE(80021958, w21958) ROUTE(8001dad4, w1dad4) ROUTE(800201bc, w201bc) ROUTE(80020520, w20520)
