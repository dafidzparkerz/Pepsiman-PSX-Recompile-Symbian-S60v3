/* The console around the translated program: clock and picture interrupt, disc, pads, sound chip, drawing.  H(name): stands in for the function of that name
   in Sony's library, HA(address): for one without a name (tools/rec.py leaves them out). Arguments as on the console: r4-r7, then the stack; result in r2. */
#include <sys/types.h>
#include <libgte.h>
#include <libgpu.h>
#include "plat_api.h"
#include "rec.h"
#include "spad.h"
#include "state.h"
typedef unsigned long long u64; typedef long long s64;
void *memcpy(void *, const void *, __SIZE_TYPE__); void *memset(void *, int, __SIZE_TYPE__); int memcmp(const void *, const void *, __SIZE_TYPE__);
#define H(n) void h_##n(C *c)
#define HA(a) void h_##a(C *c)
#define HW(a) void h_##a(C *c)      /* the translated function stays as f_a */
#define A0 c->r[4]
#define A1 c->r[5]
#define A2 c->r[6]
#define A3 c->r[7]
#define ST(n) L32(c->r[29] + 4 * (n))
#define V0 c->r[2]
#define HP(a) ((a) ? (void *)P(a) : 0)
NOSAVE u8 g_ram[0x200000 + 4096] __attribute__((aligned(4096)));
#ifndef PHONE
u8 *memBad(u32 a, const char *f) { static int n; if (n++ < 60) hle_log("bad address %x in %s\n", a, (u32)f); return g_ram + (a & 0x1fffff); }
#endif
short GEnv[8]; NOSAVE char g_dir[256]; static C s_c;
#include <stdarg.h>
static int fmt(char *o, int cap, const char *f, const u32 *a) { int n = 0;
#define PUT(c) { if (n < cap - 1) o[n] = c; n++; }
	for (; *f; f++) { int w = 0, z = 0, i = 0, neg = 0; char t[16]; u32 v; if (*f != '%') { PUT(*f); continue; } f++; if (*f == '0') z = 1; while (*f >= '0' && *f <= '9') w = w * 10 + *f++ - '0'; while (*f == 'l') f++;
		if (!*f) break; if (*f == '%') { PUT('%'); continue; } if (*f == 'c') { PUT((char)*a++); continue; }
		if (*f == 's') { const char *s = (const char *)*a++; if (!s) s = "(null)"; while (*s) { PUT(*s); s++; } continue; }
		v = *a++; if (*f == 'd' && (int)v < 0) { neg = 1; v = -v; }
		if (*f == 'x' || *f == 'X') do t[i++] = "0123456789abcdef"[v & 15]; while (v >>= 4); else do t[i++] = '0' + v % 10; while (v /= 10);
		if (neg) t[i++] = '-'; for (; w > i; w--) PUT(z ? '0' : ' '); while (i) PUT(t[--i]); }
	o[n < cap ? n : cap - 1] = 0; return n; }
void hle_log(const char *f, ...) { char b[300]; va_list a; va_start(a, f); fmt(b, sizeof b, f, (const u32 *)a); plat_log(b); }
int hle_sprintf(char *o, const char *f, ...) { va_list a; int n; va_start(a, f); n = fmt(o, 1000, f, (const u32 *)a); return n; }
void BRK(u32 a) { static int n; if (n++ < 40) hle_log("stop instruction at %x (ra %x)\n", a, s_c.r[31]); }

/* ---- calls by address ---- */
extern const OvlEnt g_ovl[]; extern const int g_novl; extern const struct { int lba; const char *n; } g_lba[];
static int s_ov[2] = { -1, -1 };                                        /* the overlay at 0x800f0000 and at 0x800b0000 */
static struct { u32 a; Fn f; } s_dc[256];
static Fn find(const OvlEnt *o, u32 a) { int l = 0, h = *o->cnt - 1; while (l <= h) { int m = (l + h) >> 1; u32 x = o->t[m].a; if (x == a) return o->t[m].f; if (x < a) l = m + 1; else h = m - 1; } return 0; }
void DYN(C *c, u32 a) { u32 k = a >> 2 & 255; Fn f; if (s_dc[k].a == a) { s_dc[k].f(c); return; }
	f = a < 0x80080000u ? find(&g_ovl[0], a) : 0; if (!f && a >= 0x800f0000u && s_ov[0] >= 0) f = find(&g_ovl[s_ov[0]], a); if (!f && a >= 0x800b0000u && a < 0x800f0000u && s_ov[1] >= 0) f = find(&g_ovl[s_ov[1]], a);
	if (!f) { static int n; if (n++ < 60) hle_log("no function at %x (called near %x, overlay %s)\n", a, c->r[31], (u32)(s_ov[0] < 0 ? "none" : g_ovl[s_ov[0]].n)); V0 = 0; return; }
	s_dc[k].a = a; s_dc[k].f = f; f(c); }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static void ovl_loaded(int lba, u32 to) { int i, j, k = to == 0x800f0000u ? 0 : to == 0x800b0000u ? 1 : -1; if (k < 0) return; for (i = 0; g_lba[i].n; i++) if (g_lba[i].lba == lba) for (j = 1; j < g_novl; j++) if (same(g_ovl[j].n, g_lba[i].n) && g_ovl[j].base == to) { s_ov[k] = j; memset(s_dc, 0, sizeof s_dc); hle_log("overlay %s\n", (u32)g_ovl[j].n); return; } }
/* the program's own functions called from here, e.g. as an interrupt: with registers of their own, on the free part of the stack */
static u32 guest(u32 f, u32 a, u32 b) { static u32 sp; C x = s_c; u32 was = sp; x.r[29] = (sp ? sp : x.r[29]) - 512; sp = x.r[29]; x.r[4] = a; x.r[5] = b; x.r[31] = 0; DYN(&x, f); sp = was; return x.r[2]; }

#ifndef PHONE
u32 hle_guest(u32 f, u32 a, u32 b) { return guest(f, a, b); }
#endif

/* ---- clock and picture interrupt ---- */
#define VB_US 16718
static u64 s_next; static int s_vb, s_seen, in_irq, s_ssOn; static u32 s_vbCb; static void pad_put(void); static void pad_step(void); static NOSAVE int s_vbReal; static void cdda_poll(void); static int s_padOn;
static NOSAVE int s_stop; static NOSAVE u64 s_held; static NOSAVE s64 s_off;      /* the clock stands still while a state is saved or loaded, and goes on from the state's time */
static u64 now(void) { return s_stop ? s_held : plat_us() + s_off; }
u64 hle_now(void) { return now(); } void hle_setNow(u64 t) { s_held = t; } void hle_away(int begin) { if (begin) { s_held = now(); s_stop = 1; } else if (s_stop) { s_off = s_held - plat_us(); s_stop = 0; } }
static void wantState(void);
#define SEQ_FN 0x8007c194u                                              /* libsnd: address of SsSeqCalledTbyT */
static void vblank(void) { s_vb++; s_vbReal++; pad_put(); if (s_vbCb) guest(s_vbCb, 0, 0); if (s_ssOn) guest(L32(SEQ_FN), 0, 0); spu_sync(); }
void hle_poll(void) { u64 n; if (in_irq) return; if (plat_quit()) p_exit(0); in_irq = 1; n = now(); if (!s_next) s_next = n + VB_US; if (n > s_next + 30 * VB_US) s_next = n; while (n >= s_next) { vblank(); s_next += VB_US; } cdda_poll(); gpu_vblank(); in_irq = 0; }
void hle_wait(void) { u64 n; hle_poll(); if (in_irq) return; n = now(); if (n < s_next) plat_sleep_us((unsigned)(s_next - n)); hle_poll(); }
int VSync(int mode) { int t; if (mode < 0) { hle_poll(); return s_vb; } if (mode == 1) return (int)((now() / 64) & 0xffff); hle_poll(); if (in_irq) return 0;
	if (mode == 0) t = s_vb + 1; else { t = s_seen + mode; if (t < s_vb - 3) t = s_vb; } while (s_vb < t) hle_wait(); s_seen = mode ? t : s_vb; return 0; }
/* A step of the game that comes too late is not drawn: the game keeps its speed. Never two in a row. Only what follows the main loop's VSync(2) */
NOSAVED int g_optSkip = 1; int g_steps, g_skipped; static int s_fresh, s_skNow; extern int s_skipDraw, s_noShow;
/* Whether a picture is left out is decided before its list is built: then the objects need not be brought to the screen at all, which is most of the work of such a step. s_build: how long the game lately took from one DrawOTag to the wait for the next step */
static NOSAVE int s_hollow, s_build; static NOSAVE u64 s_drawnAt; int g_tHollow;
static void plan(void) { s64 late; s_drawnAt = now(); if (g_tHollow) { s_hollow = !s_skNow; return; } if (!g_optSkip || s_skNow) { s_hollow = 0; return; } late = (s64)(s_drawnAt + s_build - s_next) - (s64)(s_seen + 2 - s_vb) * VB_US; s_hollow = late >= 0; }
void f_800653c4(C *);
void world_object(void); HW(800653c4) { if (!s_hollow) { world_object(); f_800653c4(c); } }                           /* GsSortObject4J: only writes the drawing list */
H(VSync) { if (A0 == 2 && s_drawnAt && !s_hollow) { int t = (int)(now() - s_drawnAt); if (t > 40000) t = 40000; s_build += (t - s_build) / 4; } s_drawnAt = 0; V0 = VSync(A0); s_fresh = A0 == 2; if (A0 == 0 || A0 == 2) { wantState(); if (!in_irq) pad_step(); } }
H(VSyncCallback) { V0 = s_vbCb; s_vbCb = A0; }
H(InterruptCallback) { hle_log("InterruptCallback %x %x\n", A0, A1); V0 = 0; }
H(ResetCallback) { V0 = 0; } H(StopCallback) { V0 = 0; } H(DMACallback) { V0 = 0; } H(SetIntrMask) { V0 = 0; }
HA(80047364) { s_ssOn = 1; V0 = 0; }                                     /* _SsStart: the music's step, once for each picture tick */
H(SsStart2) { s_ssOn = 1; V0 = 0; }
HA(8004fcd8) { V0 = 0; }                                                /* GetVideoMode: NTSC */
HA(8006c364) { V0 = 1; } HA(8006c374) { hle_poll(); }                   /* EnterCriticalSection, ExitCriticalSection */
H(FlushCache) { } H(ChangeClearPAD) { } H(ChangeClearRCnt) { V0 = 0; } H(ResetRCnt) { V0 = 1; } H(SetRCnt) { V0 = 1; } /* right after the variables were cleared. The picture reader notes its results through a pointer that the game never sets (address 0 on the console) */
H(InitHeap) { S32(0x800956d4u, 0x8000f000u); }
HA(800583b4) { }                                                        /* patches the BIOS for the geometry chip */
/* ---- small functions of the system ---- */
H(bzero) { if (A0 && (int)A1 > 0) { if (A0 - 0x80000000u + A1 > 0x200000u) hle_log("bzero %x %x\n", A0, A1); else memset(P(A0), 0, A1); } V0 = A0; }
H(memcpy) { if (A0) memcpy(P(A0), P(A1), A2); V0 = A0; }
static u32 s_seed = 1; H(rand) { s_seed = s_seed * 0x41C64E6Du + 0x3039; V0 = s_seed >> 16 & 0x7fff; }
H(strcmp) { const u8 *a = P(A0), *b = P(A1); while (*a && *a == *b) a++, b++; V0 = *a - *b; }
H(strncmp) { const u8 *a = P(A0), *b = P(A1); int n = A2; V0 = 0; for (; n > 0; n--, a++, b++) { if (*a != *b) { V0 = *a - *b; return; } if (!*a) return; } }
H(strcpy) { u8 *d = P(A0); const u8 *s = P(A1); while ((*d++ = *s++)) ; V0 = A0; }
H(printf) { char b[300]; u32 a[8]; int i, k = 0; const char *f = (const char *)P(A0); a[0] = A1; a[1] = A2; a[2] = A3; for (i = 3; i < 8; i++) a[i] = ST(i + 1); for (i = 0; f[i] && k < 8; i++) if (f[i] == '%') { i++; while ((f[i] >= '0' && f[i] <= '9') || f[i] == 'l') i++; if (!f[i]) break; if (f[i] == 's') a[k] = a[k] ? (u32)P(a[k]) : 0; if (f[i] != '%') k++; } fmt(b, sizeof b, f, a); plat_log("game: "); plat_log(b); V0 = 0; }
H(FntLoad) { } H(FntOpen) { V0 = 0; } H(FntPrint) { V0 = 0; }
/* ---- events, memory card ---- */
H(OpenEvent) { static int n; V0 = 0xf1000000u + n++; } H(CloseEvent) { V0 = 1; } H(EnableEvent) { V0 = 1; } H(DisableEvent) { V0 = 1; } H(TestEvent) { hle_poll(); V0 = 1; } H(WaitEvent) { V0 = 1; } H(DeliverEvent) { }
H(_bu_init) { } H(_card_info) { V0 = 1; } H(_card_load) { V0 = 1; } H(_card_clear) { V0 = 1; } H(_card_write) { V0 = 1; } H(_card_read) { V0 = 1; } H(_card_status) { V0 = 1; } H(_new_card) { }
HA(8006be04) { } HA(8006be70) { } HA(8006fd54) { }                       /* InitCARD, StartCARD, MemCardInit */
/* the card is a folder with a file for each saved game. Results: 0 good, 5 no such file, 6 it is there already, 1 no card (the phone's card cannot be written) */
static int s_mc, s_mcr; static void cardName(char *o, u32 n) { int k = 0; const char *p = (const char *)P(n); hle_sprintf(o, "%s/card", g_dir); p_mkdir(o); while (o[k]) k++; o[k++] = '/'; for (; *p && *p > 32 && k < 280; p++) o[k++] = (*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || *p == '-' ? *p : '_'; o[k] = 0; }
H(MemCardStart) { } H(MemCardExist) { s_mc = 1; s_mcr = 0; V0 = 1; } H(MemCardAccept) { s_mc = 2; s_mcr = 0; V0 = 1; } H(MemCardFormat) { V0 = 0; }
H(MemCardReadFile) { char n[300]; int f, z = ST(4); cardName(n, A1); f = p_open(n, 0); s_mc = 3; s_mcr = 5; if (f >= 0) { s_mcr = p_read(f, A3, P(A2), z) == z ? 0 : 2; p_close(f); } hle_log("card: read %s, %d bytes: %d\n", (u32)n, z, s_mcr); V0 = 1; }
H(MemCardWriteFile) { static NOSAVE u8 b[8192]; char n[300], t[310]; int f, i, k, z = ST(4), at = A3, have = 0, bad = 0; cardName(n, A1); hle_sprintf(t, "%s.tmp", n); s_mc = 4; s_mcr = 5;
	if (p_stat(n, &have) == 1) { f = p_open(t, 1); if (f < 0) bad = 1; else { int o = p_open(n, 0); for (i = 0; !bad && i < have; i += k) { k = have - i < 8192 ? have - i : 8192; bad = o < 0 || p_read(o, i, b, k) != k || p_write(f, i, b, k) != k; } if (o >= 0) p_close(o); if (!bad) bad = p_write(f, at, P(A2), z) != z; p_close(f); if (!bad) { p_remove(n); bad = p_rename(t, n) != 0; } else p_remove(t); } s_mcr = bad ? 2 : 0; }
	hle_log("card: write %s, %d bytes at %d: %d\n", (u32)n, z, at, s_mcr); V0 = 1; }
H(MemCardCreateFile) { static NOSAVE u8 b[8192]; char n[300]; int f, i, z; cardName(n, A1); if (p_stat(n, &z) == 1) V0 = 6; else { f = p_open(n, 1); V0 = f < 0 ? 1 : 0; for (i = 0; f >= 0 && i < (int)A2; i++) if (p_write(f, i * 8192, b, 8192) != 8192) V0 = 1; if (f >= 0) p_close(f); if (V0) p_remove(n); } hle_log("card: new %s, %d blocks: %d\n", (u32)n, A2, V0); }
H(MemCardSync) { hle_poll(); if (!s_mc) { V0 = -1; return; } if (A1) S32(A1, s_mc); if (A2) S32(A2, s_mcr); s_mc = 0; V0 = 1; }
H(open) { V0 = -1; } H(close) { V0 = -1; } H(read) { V0 = -1; } H(write) { V0 = -1; } H(lseek) { V0 = -1; } H(format) { V0 = 0; } H(erase) { V0 = 0; } H(firstfile) { V0 = 0; } H(nextfile) { V0 = 0; }
/* ---- pads ---- */
static u32 s_pad[2];
static NOSAVE u32 s_padNow; static NOSAVE int s_padEnd;
static void pad_put(void) { u32 b; if (!s_padOn || !s_pad[0]) return; b = ~(s_vbReal < s_padEnd ? s_padNow : plat_buttons()); S8(s_pad[0], 0); S8(s_pad[0] + 1, 0x41); S8(s_pad[0] + 2, b); S8(s_pad[0] + 3, b >> 8); if (s_pad[1]) S8(s_pad[1], 0xff); }
/* The game looks at the pad once a step, 33 ms or more apart. Called right before it: a key pressed and let go in between still counts for this step, one let go and pressed again is let go now and pressed in the next (as in the CTR port) */
static void pad_step(void) { static NOSAVE u8 h0[16], r0[16]; static NOSAVE u32 last, carry; const volatile unsigned char *n = plat_key_counts(); u32 hit = 0, rel = 0, b, again; int i;
	for (i = 0; n && i < 16; i++) { u8 h = n[i], r = n[16 + i]; if ((signed char)(h - h0[i]) > 0) hit |= 1u << i; if (r != r0[i]) rel |= 1u << i; h0[i] = h; r0[i] = r; }
	b = plat_buttons() | hit | carry; again = last & rel & hit; b &= ~again; carry = again; last = b; s_padNow = b; s_padEnd = s_vbReal + 6; pad_put(); }
H(PadInitDirect) { s_pad[0] = A0; s_pad[1] = A1; S8(A0, 0xff); S8(A1, 0xff); } H(PadStartCom) { s_padOn = 1; } H(PadStopCom) { s_padOn = 0; }
H(PadGetState) { V0 = A0 ? 0 : 6; } H(PadInfoMode) { V0 = A0 == 0 && A1 == 1 ? 4 : 0; } H(PadSetAct) { } H(PadSetActAlign) { V0 = 1; } H(PadSetMainMode) { V0 = 1; }

/* ---- disc ---- */
#define BCD(v) ((v) / 10 << 4 | (v) % 10)
#define UNB(v) (((v) >> 4) * 10 + ((v) & 15))
static NOSAVED int s_disc = -1; static int s_set; static NOSAVE int s_trkH[10]; static NOSAVE u8 s_sec[16][2352];
static int msf(u32 p) { return (UNB(L8(p)) * 60 + UNB(L8(p + 1))) * 75 + UNB(L8(p + 2)) - 150; }
static void setmsf(u32 p, int i) { i += 150; S8(p + 2, BCD(i % 75)); i /= 75; S8(p + 1, BCD(i % 60)); S8(p, BCD(i / 60)); }
static int discRead(int lba, u32 to, int n) { while (n > 0) { int k = n < 16 ? n : 16, i; if (p_read(s_disc, lba * 2352, s_sec, k * 2352) < k * 2352) { hle_log("disc: read error at %d\n", lba); return 0; } for (i = 0; i < k; i++) memcpy(P(to + i * 2048), s_sec[i] + 24, 2048); lba += k; to += k * 2048; n -= k; cdda_poll(); } return 1; }
static void ctl(C *c) { int k = A0 & 255; if (A1 && k == 2) s_set = msf(A1); if (A2) { S8(A2, 2); } V0 = 1; }
H(CdInit) { V0 = 1; } H(CdControl) { ctl(c); } H(CdControlF) { A2 = 0; ctl(c); } H(CdControlB) { ctl(c); } H(CdSync) { hle_poll(); if (A1) S8(A1, 2); V0 = 2; }
H(CdRead) { hle_log("read %d + %d -> %x\n", s_set, A0, A1); if (discRead(s_set, A1, A0)) ovl_loaded(s_set, A1); V0 = 1; } H(CdReadSync) { hle_poll(); if (A1) S8(A1, 2); V0 = 0; }
H(CdReadyCallback) { V0 = 0; } H(CdDataCallback) { V0 = 0; } H(CdSyncCallback) { V0 = 0; } H(CdFlush) { } H(CdStatus) { V0 = 2; } H(CdMode) { V0 = 0; }
/* the volume of the disc's sound; the game sets it to the same on both sides */
H(CdMix) { V0 = 1; }
/* CD music. Track n: a file of 2352 byte sectors with 150 sectors of silence first */
int cdda_room(void); void cdda_push(const short *, int); static struct { int on, track, at, end, skip; } s_cd;
/* read in the background: the game never waits for the card */
static NOSAVE int busy; static void cdda_poll(void) { static NOSAVE u8 b[8 * 2352]; static int n, no; if (busy) { int got; if (!p_read_ready()) return; got = p_read_wait(); busy = 0; if (s_cd.on && no == s_cd.skip) { if (got < n * 2352) { hle_log("music: read error\n"); s_cd.on = 0; return; } s_cd.at += n; cdda_push((short *)b, n * 588); } }
	if (!s_cd.on || cdda_room() < 588 * 8) return; n = s_cd.end - s_cd.at; if (n <= 0) { s_cd.at = 150; n = s_cd.end - 150; } if (n > 8) n = 8; no = s_cd.skip; busy = 1; p_read_start(s_trkH[s_cd.track], s_cd.at * 2352, b, n * 2352); }
/* play track a0, again from the start at its end */
HA(80017440) { int t = A0; hle_log("music: track %d\n", t); if (L8(0x800958c9u) == 1) { s_cd.on = 0; xa_stop(); } if (t < 2 || t > 8 || s_trkH[t] < 0) return; xa_start(8000); s_cd.skip++; s_cd.track = t; s_cd.at = 150; s_cd.end = p_size(s_trkH[t]) / 2352 - 20; s_cd.on = 1; g_spureg[0xd8] = g_spureg[0xd9] = 0x72 * 0x7fff / 127; g_spureg[0xd5] |= 1; S8(0x800958c9u, 1); }
HA(80017574) { if (L8(0x800958c9u)) { s_cd.on = 0; xa_stop(); S8(0x800958c9u, 0); } }
/* a file of the disc's first folder */
static int isoFind(const char *n, int *size) { static NOSAVE u8 d[2352]; int l, p, i, k; u32 at; if (*n == '\\') n++; if (p_read(s_disc, 16 * 2352, d, 2352) < 2352) return 0; at = d[24 + 158] | d[24 + 159] << 8 | d[24 + 160] << 16;
	for (k = 0; k < 2; k++) { if (p_read(s_disc, (at + k) * 2352, d, 2352) < 2352) return 0; for (p = 24; p < 24 + 2048 && (l = d[p]); p += l) { for (i = 0; i < d[p + 32] && n[i] == (char)d[p + 33 + i]; i++) ; if (i == d[p + 32] && !n[i]) { *size = d[p + 10] | d[p + 11] << 8 | d[p + 12] << 16 | d[p + 13] << 24; return d[p + 2] | d[p + 3] << 8 | d[p + 4] << 16; } } }
	return 0; }
/* a film: its name; its last picture is kept at 80095ad8 */
NOSAVED int g_optFilm = 1; int film_play(int h, int lba, int secs, int last);
HA(80041534) { int lba = 0, z = 0; const char *n = A0 && L8(A0) ? (const char *)P(A0) : ""; hle_log("film %s\n", (u32)n); SetDispMask(1); V0 = 0; 
#ifndef PHONE
	{ extern const char *g_filmTest; if (g_filmTest) { n = g_filmTest; S32(0x80095ad8u, 0); } }
#endif
	if (g_optFilm && *n) lba = isoFind(n, &z); if (!lba) return;
	{ RECT r = { 0, 0, 480, 480 }; s_cd.on = 0; if (busy) { p_read_wait(); busy = 0; } g_spureg[0xd8] = g_spureg[0xd9] = 0x72 * 0x7fff / 127; g_spureg[0xd5] |= 1; V0 = film_play(s_disc, lba, z >> 11, L32(0x80095ad8u)); ClearImage(&r, 0, 0, 0); SetDispMask(1); s_seen = s_vb; } }

/* ---- drawing ---- */
/* the library's own functions that build commands (SetDrawEnv) keep areas inside the picture memory: they need its size */
H(ResetGraph) { V0 = ResetGraph(A0); S16(0x800840b8u, 1024); S16(0x800840bau, 512); } H(SetGraphDebug) { V0 = 0; } H(DrawSyncCallback) { V0 = 0; } H(DrawSync) { V0 = DrawSync(A0); } H(SetDispMask) { SetDispMask(A0); }
H(ClearImage) { V0 = ClearImage(HP(A0), A1, A2, A3); } H(LoadImage) { V0 = LoadImage(HP(A0), HP(A1)); } H(StoreImage) { V0 = StoreImage(HP(A0), HP(A1)); } H(MoveImage) { V0 = MoveImage(HP(A0), A1, A2); }
extern int g_lowWorld; void gpu_low(int), gpu_lowList(void *);
#ifndef PHONE
extern int g_noDraw;
#else
int g_noDraw;                                                            /* tests: the pictures nobody looks at are not drawn */
#endif
H(DrawOTag) { int main = s_fresh; s_skipDraw = 0; if (s_fresh) { s_fresh = 0; g_steps++; s_skNow = s_hollow; g_skipped += s_skNow; } if (s_hollow) s_skipDraw = 1; s_hollow = 0; if (g_noDraw) { if (main) plan(); return; } if (g_lowWorld) { int b, way = s_ov[0] >= 0 && g_ovl[s_ov[0]].n[0] >= '2'; u32 end = 0; if (way) for (b = 0; b < 2; b++) if (A0 == L32(0x800a7328u + b * 20)) end = L32(0x800aceb8u + b * 20); gpu_low(end != 0); gpu_lowList(HP(end)); }      /* the figures have a list of their own, hung into the big one */
	DrawOTag(HP(A0)); s_skipDraw = 0; if (main) plan(); } H(DrawPrim) { DrawPrim(HP(A0)); } H(PutDrawEnv) { PutDrawEnv(HP(A0)); V0 = A0; } H(PutDispEnv) { s_noShow = s_skNow; PutDispEnv(HP(A0)); s_noShow = 0; V0 = A0; } H(GetDrawEnv) { GetDrawEnv(HP(A0)); V0 = A0; }
H(ClearOTagR) { int n = A1, i; u32 a = A0; if (n > 0x8000 || (a & 0x1fffff) + n * 4u > 0x200000u) { static int k; if (k++ < 20) hle_log("ClearOTagR %x %x from %x\n", a, n, c->r[31]); V0 = a; return; } w32 *o = (w32 *)P(a); o[0] = 0xffffff; for (i = 1; i < n; i++, a += 4) o[i] = a & 0xffffff; V0 = A0; }
/* ---- sound chip: what touches its registers directly. The rest of the library is the translated one ---- */
int SpuClearReverbWorkArea(int); int _spu_rev_startaddr[10]; extern u16 _spu_tsa; u32 SpuWrite(u8 *, u32); void SpuSetKey(int, u32); void SpuInit(void);
#define V_TSA 0x8007bd04u
#define V_IDLE 0x8007bd20u
H(_spu_init) { SpuInit(); S16(V_TSA, 0x200); S32(0x8007bd08u, 0); S32(0x8007bd0cu, 0); S32(0x8007bd10u, 2); S32(0x8007bd14u, 3); S32(0x8007bd18u, 8); S32(0x8007bd1cu, 7); S32(V_IDLE, 1); S32(0x8007bd24u, 0); S32(0x8007bd28u, 0); V0 = 0; }
H(SpuStart) { } H(_spu_Fw1ts) { }
H(_spu_t) { V0 = 0; if (A0 == 1) S32(0x8007bd3cu, 0); else if (A0 == 0) S32(0x8007bd3cu, 1); else if (A0 == 2) S16(V_TSA, A1 >> 3); else if (A0 == 3) { if (L32(0x8007bd3cu)) hle_log("sound memory read\n"); else { _spu_tsa = L16(V_TSA); snd_lock(); SpuWrite(P(A1), A2); snd_unlock(); } S32(V_IDLE, 1); if (L32(0x8007bd24u)) guest(L32(0x8007bd24u), 0, 0); } }
H(SpuIsTransferCompleted) { S32(V_IDLE, 1); V0 = 1; }
H(SpuSetKey) { SpuSetKey(A0, A1); }
H(SpuClearReverbWorkArea) { int i; for (i = 0; i < 10; i++) _spu_rev_startaddr[i] = L32(0x8007c15cu + 4 * i); V0 = SpuClearReverbWorkArea(A0); }

/* ---- start ---- */
/* disc: track 1 and its folder with track2.bin ..., or the names of all tracks with | between them */
static void openTracks(const char *disc, const char *dir) { static NOSAVE char p[300]; int i, k; const char *f = disc; for (i = 2; i < 10; i++) s_trkH[i] = -1; for (k = 0; *f && *f != '|'; ) p[k++] = *f++; p[k] = 0; s_disc = p_open(p, 0);
	if (*f) for (i = 2; *f == '|' && i < 10; i++) { f++; for (k = 0; *f && *f != '|' && k < 299; ) p[k++] = *f++; p[k] = 0; if (k) s_trkH[i] = p_open(p, 0); } else for (i = 2; i < 9; i++) { hle_sprintf(p, "%s/track%d.bin", dir, i); s_trkH[i] = p_open(p, 0); } }
/* for the phone's log: the overlay and the piece of music */
const char *hle_where(int k) { static char m[8]; if (!k) return s_ov[0] < 0 ? "none" : g_ovl[s_ov[0]].n; hle_sprintf(m, "%d", s_cd.on ? s_cd.track : 0); return m; }
/* The game has a stack of its own: so all it knows lies in variables, and a state can be saved and loaded from the thread's own stack while the game waits */
static u32 s_stack[0x20000 / 4] __attribute__((aligned(16))), s_gameSp; static int s_ended; static NOSAVE u32 s_mainSp; static NOSAVE int s_ask, s_keyWas; extern int g_optW, g_lowWorld; void gpu_low(int), popup_open(int);
void co_switch(u32 *from, u32 to);
#if defined(__arm__)
__asm__(".text\n.arm\n.align 2\n.global co_switch\n.type co_switch, %function\nco_switch:\n stmfd sp!, {r4-r11, lr}\n str sp, [r0]\n mov sp, r1\n ldmfd sp!, {r4-r11, pc}\n");
enum { COREGS = 8 };
#else
__asm__(".text\n.global co_switch\nco_switch:\n mov 4(%esp), %eax\n mov 8(%esp), %ecx\n push %ebp\n push %ebx\n push %esi\n push %edi\n mov %esp, (%eax)\n mov %ecx, %esp\n pop %edi\n pop %esi\n pop %ebx\n pop %ebp\n ret\n");
enum { COREGS = 4 };
#endif
static void game(void) { DYN(&s_c, 0x80042c58u); s_ended = 1; for (;;) co_switch(&s_gameSp, s_mainSp); }
static void wantState(void) { int b = plat_buttons() & PAD_STATE, hit = g_stateKey || (b && !s_keyWas); s_keyWas = b; g_stateKey = 0; if (!hit || in_irq || s_mc) return; s_ask = 1; co_switch(&s_gameSp, s_mainSp); }
void hle_idle(void) { if (busy) { p_read_wait(); busy = 0; } }
#ifdef PHONE
extern char st_c0[], st_c1[]; void hle_code(char **a, char **b) { *a = st_c0; *b = st_c1; }
#else
void hle_code(char **a, char **b) { *a = *b = 0; }
#endif
void hle_stack(unsigned *low, unsigned *top) { *low = (u32)s_stack; *top = *low + sizeof s_stack; }
static void sizes(void) { g_lowWorld = g_optW < 320; gpu_low(g_lowWorld); }                       /* the 3D picture smaller; the user's choice, not the state's */
static int place(void) { const char *n = s_ov[0] < 0 ? "0" : g_ovl[s_ov[0]].n; return *n >= 'A' ? *n - 'A' + 10 : *n - '0'; }
int gt_run(const char *disc, const char *dir, int x) { static NOSAVE u8 h[2352]; u32 a, n, i; C *c = &s_c; (void)x; for (i = 0; dir[i] && i < sizeof g_dir - 1; i++) g_dir[i] = dir[i]; g_dir[i] = 0;
	openTracks(disc, dir); if (s_disc < 0) { hle_log("no disc image\n"); return 1; }
	sizes();
	gte_start(); gpu_init(); spu_init(); p_read(s_disc, 24 * 2352, h, 2352); if (memcmp(h + 24, "PS-X EXE", 8)) { hle_log("not the disc SLPS-01762\n"); return 2; }
	a = *(w32 *)(h + 24 + 0x18); n = *(w32 *)(h + 24 + 0x1c); discRead(25, a, n >> 11); for (i = 0x8007bcecu; i < 0x8007e000u; i += 4) if (L32(i) >> 13 == 0x1f800000u >> 13) S32(i, 0x80000000u | (L32(i) & 0xffff));       /* addresses of chip registers: see rec.py */
	c->r[29] = 0x801fff00u; { u32 *t = s_stack + sizeof s_stack / 4 - 8 - COREGS - 1; s_stack[0] = 0x51ac4; t[COREGS] = (u32)game; s_gameSp = (u32)t; }
	while (!s_ended) { co_switch(&s_mainSp, s_gameSp); if (s_stack[0] != 0x51ac4) { hle_log("stack too small\n"); return 3; } if (s_ask) { s_ask = 0; popup_open(place()); s_keyWas = plat_buttons() & PAD_STATE; sizes(); } } return 0; }
