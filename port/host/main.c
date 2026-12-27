// QuickJS host for the PokeRogue port.
#include "engine.h"
#include "quickjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <malloc.h>
#include <pthread.h>
#include <sys/stat.h>
static JSRuntime *rt; static JSContext *ctx; static char dir[512] = ".", savedir[600]; static int quit;
double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
#define FN(n) static JSValue n(JSContext *c, JSValueConst self, int ac, JSValueConst *a)
#define UND JS_UNDEFINED
static double D(JSContext *c, JSValueConst v) { double d = 0; if (JS_VALUE_GET_TAG(v) == JS_TAG_INT) return JS_VALUE_GET_INT(v); JS_ToFloat64(c, &d, v); return d; }
static int I(JSContext *c, JSValueConst v) { int32_t i = 0; JS_ToInt32(c, &i, v); return i; }
static uint32_t U(JSContext *c, JSValueConst v) { return (uint32_t)(int64_t)D(c, v); }
static char *slurp(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); char *b = l < 0 ? 0 : malloc(l + 1); if (b && fread(b, 1, l, f) != (size_t)l) { free(b); b = 0; } fclose(f); if (b) b[l] = 0, *n = l; return b; }
static void excep(const char *w) { JSValue e = JS_GetException(ctx); const char *s = JS_ToCString(ctx, e); printf("EXC (%s) %s\n", w, s ? s : "?"); JS_FreeCString(ctx, s); JSValue k = JS_GetPropertyStr(ctx, e, "stack"); s = JS_ToCString(ctx, k); printf("%s\n", s ? s : ""); JS_FreeCString(ctx, s); JS_FreeValue(ctx, k); JS_FreeValue(ctx, e); fflush(stdout); }
static void rej(JSContext *c, JSValueConst p, JSValueConst r, bool h, void *o) { if (h) return; JS_Throw(c, JS_DupValue(c, r)); excep("unhandled rejection"); }
static void rss(long *r, long *sw) { char l[128]; *r = *sw = 0; FILE *f = fopen("/proc/self/status", "r"); while (f && fgets(l, 128, f)) { sscanf(l, "VmRSS: %ld", r); sscanf(l, "VmSwap: %ld", sw); } if (f) fclose(f); }
FN(n_mem) { const char *s = JS_ToCString(c, a[0]); if (ac > 1 && JS_ToBool(c, a[1])) JS_RunGC(rt); JSMemoryUsage u; JS_ComputeMemoryUsage(rt, &u); long r, w; rss(&r, &w); 
#if __GLIBC_PREREQ(2, 33)
  struct mallinfo2 m = mallinfo2();
#else
  struct mallinfo m = mallinfo();
#endif
 
  printf("[mem] %-30s JS %.1f MB (objs %lld, props %.1f, shapes %.1f, strs %.1f, code %.1f) tex %.1f heap %.1f rss %ld swap %ld KB\n", s, u.malloc_size / 1048576., (long long)u.obj_count, u.prop_size / 1048576., u.shape_size / 1048576., u.str_size / 1048576., (u.js_func_size + u.js_func_code_size) / 1048576., gfx_tex_bytes / 1048576., (m.uordblks + m.hblkhd) / 1048576., r, w); fflush(stdout); JS_FreeCString(c, s); return UND; }
FN(n_log) { for (int i = 0; i < ac; i++) { const char *s = JS_ToCString(c, a[i]); printf("%s%s", i ? " " : "", s ? s : "?"); JS_FreeCString(c, s); } puts(""); fflush(stdout); return UND; }
FN(n_now) { return JS_NewFloat64(c, now_ms()); }
// Collections run where they are least noticed: the game asks at quiet moments (n_gc), the frame loop steps in when garbage piles up.
static size_t gclive; static int gcn; static double gcms, gcworst;
static void collect(void) { double t = now_ms(); JS_RunGC(rt); gclive = JS_GetMallocSize(rt); JS_SetGCThreshold(rt, gclive + (24 << 20)); t = now_ms() - t; gcms += t; if (t > gcworst) gcworst = t; gcn++; }
static void gcwhen(size_t mb) { if (JS_GetMallocSize(rt) > gclive + (mb << 20)) collect(); }
FN(n_gc) { gcwhen(ac ? I(c, a[0]) : 0); return UND; }
#ifdef CENSUS
void qjs_census(JSRuntime *); FN(n_census) { qjs_census(rt); return UND; }
#endif
static void save_shot(const char *p) { uint32_t *b = gfx_front(); if (!b) { puts("no frame yet"); return; } FILE *f = fopen(p, "wb"); if (!f) return; uint8_t h[54] = {'B', 'M'}; *(uint32_t *)(h + 10) = 54; *(uint32_t *)(h + 14) = 40; *(int32_t *)(h + 18) = FBW; *(int32_t *)(h + 22) = -FBH; h[26] = 1; h[28] = 32; fwrite(h, 1, 54, f); fwrite(b, 4, FBW * FBH, f); fclose(f); }
FN(n_shot) { const char *p = JS_ToCString(c, a[0]); save_shot(p); JS_FreeCString(c, p); return UND; }
FN(n_quit) { int k = 1; if (ac > 0) JS_ToInt32(c, &k, a[0]); quit = k == 2 || k == 3 ? k : 1; return UND; }
FN(n_text) { const char *s = JS_ToCString(c, a[0]); const PakEnt *e = pak_find(s); JS_FreeCString(c, s); if (!e) return JS_NULL; uint8_t *b = pak_load(e); if (!b) return JS_NULL; JSValue v = JS_NewStringLen(c, (char *)b, e->rsize); free(b); return v; }
FN(n_json) { const char *s = JS_ToCString(c, a[0]); const PakEnt *e = pak_find(s); if (!e) { JS_FreeCString(c, s); return UND; } uint8_t *b = pak_load(e); if (!b) { JS_FreeCString(c, s); return UND; } JSValue v = JS_ParseJSON(c, (char *)b, e->rsize, s); free(b); JS_FreeCString(c, s); return v; }
FN(n_has) { const char *s = JS_ToCString(c, a[0]); int r = !!pak_find(s); JS_FreeCString(c, s); return JS_NewBool(c, r); }
static void spath(char *o, const char *k) { int n = sprintf(o, "%s/", savedir); for (; *k && n < 900; k++) if ((*k | 32) >= 'a' && (*k | 32) <= 'z' || *k >= '0' && *k <= '9' || *k == '-' || *k == '_') o[n++] = *k; else n += sprintf(o + n, "%%%02X", (uint8_t)*k); strcpy(o + n, ".sav"); }
// saves are written by a thread of their own, in order: the card may take hundreds of ms. Whoever reads, deletes or quits waits for it first
typedef struct Sav { struct Sav *next; char *d; size_t n; char p[1024]; } Sav;
static Sav *shead, *stail; static int sbusy, sfail, sthread; static pthread_mutex_t smx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t scv = PTHREAD_COND_INITIALIZER;
static int save_file(const char *p, const char *d, size_t n) { // the previous save stays as .bak
  char t[1040], o[1040]; sprintf(t, "%s.new", p); sprintf(o, "%s.bak", p); FILE *f = fopen(t, "wb"); int ok = f && fwrite(d, 1, n, f) == n; if (f) { if (fflush(f) || fsync(fileno(f))) ok = 0; if (fclose(f)) ok = 0; }
  if (!ok) { unlink(t); printf("SAVE FAILED %s\n", p); return 0; } unlink(o); rename(p, o); rename(t, p); return 1;
}
static void *save_loop(void *u) { pthread_mutex_lock(&smx); for (;;) { while (!shead) pthread_cond_wait(&scv, &smx); Sav *q = shead; if (!(shead = q->next)) stail = 0; sbusy = 1; pthread_mutex_unlock(&smx); int ok = save_file(q->p, q->d, q->n); free(q->d); free(q); pthread_mutex_lock(&smx); sbusy = 0; if (!ok) sfail = 1; pthread_cond_broadcast(&scv); } return 0; }
static void save_wait(void) { pthread_mutex_lock(&smx); while (shead || sbusy) pthread_cond_wait(&scv, &smx); pthread_mutex_unlock(&smx); }
FN(n_sget) { char p[1024]; const char *k = JS_ToCString(c, a[0]); spath(p, k); JS_FreeCString(c, k); save_wait(); size_t n; char *b = slurp(p, &n); if (!b) { strcat(p, ".bak"); b = slurp(p, &n); } if (!b) return JS_NULL; JSValue v = JS_NewStringLen(c, b, n); free(b); return v; }
FN(n_sset) { Sav *q = calloc(1, sizeof *q); const char *k = JS_ToCString(c, a[0]); spath(q->p, k); JS_FreeCString(c, k); const char *s = JS_ToCStringLen(c, &q->n, a[1]); q->d = malloc(q->n + 1); if (q->d) memcpy(q->d, s, q->n); JS_FreeCString(c, s); if (!q->d) { free(q); return JS_ThrowOutOfMemory(c); }
  if (!sthread) { pthread_t h; sthread = !pthread_create(&h, 0, save_loop, 0); } if (!sthread) { sfail |= !save_file(q->p, q->d, q->n); free(q->d); free(q); }
  pthread_mutex_lock(&smx); if (sthread) { if (stail) stail->next = q; else shead = q; stail = q; pthread_cond_broadcast(&scv); } int bad = sfail; sfail = 0; pthread_mutex_unlock(&smx); return bad ? JS_ThrowInternalError(c, "could not write the save file") : UND; }
FN(n_sdel) { char p[1024]; const char *k = JS_ToCString(c, a[0]); spath(p, k); JS_FreeCString(c, k); save_wait(); unlink(p); strcat(p, ".bak"); unlink(p); return UND; }
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
// btoa(encodeURIComponent(s)), the game's save format
FN(n_senc) { size_t n, m = 0, k = 0; const char *s = JS_ToCStringLen(c, &n, a[0]); if (!s) return JS_EXCEPTION; uint8_t *b = malloc(n * 3 + 3); char *o = b ? malloc(n * 4 + 8) : 0; if (!o) { free(b); JS_FreeCString(c, s); return JS_ThrowOutOfMemory(c); }
  for (size_t i = 0; i < n; i++) { uint8_t q = s[i]; if ((q | 32) >= 'a' && (q | 32) <= 'z' || q >= '0' && q <= '9' || (q && strchr("-_.!~*'()", q))) b[m++] = q; else { b[m++] = '%'; b[m++] = "0123456789ABCDEF"[q >> 4]; b[m++] = "0123456789ABCDEF"[q & 15]; } } JS_FreeCString(c, s); b[m] = b[m + 1] = 0;
  for (size_t i = 0; i < m; i += 3) { uint32_t v = b[i] << 16 | b[i + 1] << 8 | b[i + 2]; o[k++] = B64[v >> 18]; o[k++] = B64[v >> 12 & 63]; o[k++] = i + 1 < m ? B64[v >> 6 & 63] : '='; o[k++] = i + 2 < m ? B64[v & 63] : '='; } JSValue v = JS_NewStringLen(c, o, k); free(b); free(o); return v; }
FN(n_btoa) { size_t n; const char *s = JS_ToCStringLen(c, &n, a[0]); uint8_t *b = malloc(n + 3); size_t m = 0; for (size_t i = 0; i < n; i++) { uint8_t q = s[i]; if (q >= 0xC0 && i + 1 < n) q = (q & 3) << 6 | (s[++i] & 63); b[m++] = q; } JS_FreeCString(c, s); b[m] = b[m + 1] = 0; char *o = malloc(m / 3 * 4 + 8); size_t k = 0; for (size_t i = 0; i < m; i += 3) { uint32_t v = b[i] << 16 | b[i + 1] << 8 | b[i + 2]; o[k++] = B64[v >> 18]; o[k++] = B64[v >> 12 & 63]; o[k++] = i + 1 < m ? B64[v >> 6 & 63] : '='; o[k++] = i + 2 < m ? B64[v & 63] : '='; } JSValue v = JS_NewStringLen(c, o, k); free(b); free(o); return v; }
FN(n_atob) { size_t n; const char *s = JS_ToCStringLen(c, &n, a[0]); char *o = malloc(n * 2 + 1); size_t k = 0; uint32_t v = 0; int bits = 0, bad = 0; for (size_t i = 0; i < n; i++) { const char *q = s[i] ? strchr(B64, s[i]) : 0; if (!q) { if (s[i] == '=' || s[i] <= 32) continue; bad = 1; break; } v = v << 6 | (q - B64); if ((bits += 6) >= 8) { bits -= 8; int b = v >> bits & 255; if (b < 128) o[k++] = b; else o[k++] = 0xC0 | b >> 6, o[k++] = 0x80 | (b & 63); } } JS_FreeCString(c, s); JSValue r = bad ? JS_ThrowTypeError(c, "atob: invalid character") : JS_NewStringLen(c, o, k); free(o); return r; }
// ---- native objects
static JSClassID kTex, kAtl, kTxt; typedef struct { int n; uint8_t *b; } Atl;
static void f_tex(JSRuntime *r, JSValueConst v) { Tex *t = JS_GetOpaque(v, kTex); if (t) tex_free(t); }
static void f_atl(JSRuntime *r, JSValueConst v) { Atl *t = JS_GetOpaque(v, kAtl); if (t) free(t->b), free(t); }
static void f_txt(JSRuntime *r, JSValueConst v) { Txt *t = JS_GetOpaque(v, kTxt); if (t) txt_free(t); }
static JSValue wrap(JSContext *c, JSClassID k, void *p) { JSValue v = JS_NewObjectClass(c, k); JS_SetOpaque(v, p); return v; }
static JSValue mktex(JSContext *c, Tex *t) { if (!t) return JS_NULL; int w, h; tex_size(t, &w, &h); JSValue v = wrap(c, kTex, t); JS_SetPropertyStr(c, v, "width", JS_NewInt32(c, w)); JS_SetPropertyStr(c, v, "height", JS_NewInt32(c, h)); return v; }
FN(n_tex) { const char *s = JS_ToCString(c, a[0]); Tex *t = tex_open(s); JS_FreeCString(c, s); return mktex(c, t); }
FN(n_blank) { return mktex(c, tex_blank(I(c, a[0]), I(c, a[1]))); }
FN(n_get) { Tex *t = JS_GetOpaque(a[0], kTex); int w = I(c, a[3]), h = I(c, a[4]); if (!t || w <= 0 || h <= 0 || w > 4096 || h > 4096) return JS_NULL; uint8_t *b = malloc(w * h * 4); tex_get(t, I(c, a[1]), I(c, a[2]), w, h, b); JSValue v = JS_NewArrayBufferCopy(c, b, w * h * 4); free(b); return v; }
FN(n_put) { Tex *t = JS_GetOpaque(a[0], kTex); size_t n; uint8_t *b = JS_GetArrayBuffer(c, &n, a[5]); int w = I(c, a[3]), h = I(c, a[4]); if (t && b && w > 0 && h > 0 && n >= (size_t)w * h * 4) tex_put(t, I(c, a[1]), I(c, a[2]), w, h, b); return UND; }
FN(n_atlas) { const char *s = JS_ToCString(c, a[0]); const PakEnt *e = pak_find(s); JS_FreeCString(c, s); if (!e || e->type != 3) return JS_NULL; Atl *t = malloc(sizeof *t); t->b = pak_load(e); if (!t->b) { free(t); return JS_NULL; } t->n = *(uint32_t *)t->b; JSValue v = wrap(c, kAtl, t); JS_SetPropertyStr(c, v, "count", JS_NewInt32(c, t->n)); return v; }
FN(n_afind) { // (atlas, name|index, Float64Array(8)) -> index or -1
  Atl *t = JS_GetOpaque(a[0], kAtl); if (!t) return JS_NewInt32(c, -1); int k = -1; if (JS_IsNumber(a[1])) k = I(c, a[1]); else { const char *s = JS_ToCString(c, a[1]), *q = (char *)t->b + 4 + t->n * 16; for (int i = 0; i < t->n; i++) { if (!strcmp(q, s)) { k = i; break; } q += strlen(q) + 1; } JS_FreeCString(c, s); }
  if (k >= 0 && k < t->n && ac > 2 && JS_IsObject(a[2])) { size_t n; size_t of = 0, bl = 0, el = 0; JSValue ab = JS_GetTypedArrayBuffer(c, a[2], &of, &bl, &el); double *d = JS_IsException(ab) ? 0 : (double *)(JS_GetArrayBuffer(c, &n, ab) + of); JS_FreeValue(c, ab); if (d && bl >= 64) { int16_t *r = (int16_t *)(t->b + 4) + k * 8; for (int i = 0; i < 8; i++) d[i] = r[i]; } } return JS_NewInt32(c, k); }
FN(n_aname) { Atl *t = JS_GetOpaque(a[0], kAtl); int k = I(c, a[1]); if (!t || k < 0 || k >= t->n) return JS_NULL; char *q = (char *)t->b + 4 + t->n * 16; while (k--) q += strlen(q) + 1; return JS_NewString(c, q); }
// ---- drawing
static Fx fx; static int fxSame;
FN(g_begin) { gfx_begin(I(c, a[0])); fxSame = 0; return UND; }
FN(g_end) { return JS_NewBool(c, gfx_end()); }
FN(g_env) { Env e; for (int i = 0; i < 3; i++) e.day[i] = D(c, a[i]), e.terrain[i] = D(c, a[3 + i]); gfx_env(&e); return UND; }
FN(g_clip) { if (!ac) gfx_clip(0, 0, -1, -1); else gfx_clip(I(c, a[0]), I(c, a[1]), I(c, a[2]), I(c, a[3])); return UND; }
#define SM float s[4], m[6]; for (int i = 0; i < 4; i++) s[i] = D(c, a[1 + i]); for (int i = 0; i < 6; i++) m[i] = D(c, a[5 + i]);
FN(g_quad) { Tex *t = JS_GetOpaque(a[0], kTex); if (!t) return UND; SM int useFx = I(c, a[13]); gfx_quad(t, s, m, D(c, a[11]), I(c, a[12]), useFx ? &fx : 0, fxSame); if (useFx) fxSame = 1; return UND; }
FN(g_mask) { Tex *t = ac ? JS_GetOpaque(a[0], kTex) : 0; if (!t) { gfx_mask(0, 0, 0); return UND; } SM gfx_mask(t, s, m); return UND; }
FN(g_rect) { float s[4], m[6]; for (int i = 0; i < 4; i++) s[i] = D(c, a[i]); for (int i = 0; i < 6; i++) m[i] = D(c, a[4 + i]); gfx_rect(s, m, U(c, a[10]), D(c, a[11]), I(c, a[12])); return UND; }
FN(g_tri) { float p[6]; for (int i = 0; i < 6; i++) p[i] = D(c, a[i]); gfx_tri(p, U(c, a[6]), D(c, a[7])); return UND; }
FN(g_text) { Txt *t = JS_GetOpaque(a[0], kTxt); if (!t) return UND; float m[6]; for (int i = 0; i < 6; i++) m[i] = D(c, a[1 + i]); gfx_text(t, m, D(c, a[7]), U(c, a[8])); return UND; }
FN(g_invert) { gfx_invert(); return UND; }
FN(g_fx) { // tint, fill, timeTint, terrainRatio
  memset(&fx, 0, sizeof fx); fxSame = 0; fx.on = 1; fx.tint = U(c, a[0]) & 0xFFFFFF; fx.fill = I(c, a[1]); fx.timeTint = I(c, a[2]); fx.terrainRatio = D(c, a[3]); return UND; }
static int f4(JSContext *c, JSValueConst v, float *o, int n) { if (!JS_IsObject(v)) return 0; for (int i = 0; i < n; i++) { JSValue e = JS_GetPropertyUint32(c, v, i); o[i] = D(c, e); JS_FreeValue(c, e); } return 1; }
static void *tarr(JSContext *c, JSValueConst v, size_t *len) { size_t of = 0, el = 0, n; *len = 0; JSValue ab = JS_GetTypedArrayBuffer(c, v, &of, len, &el); if (JS_IsException(ab)) { JS_FreeValue(c, JS_GetException(c)); return 0; } uint8_t *p = JS_GetArrayBuffer(c, &n, ab); JS_FreeValue(c, ab); return p ? p + of : 0; }
static int pal(JSContext *c, JSValueConst from, JSValueConst to, uint32_t *f, uint32_t *t, int isint) {
  size_t n, m; float *x = tarr(c, from, &n); void *y = tarr(c, to, &m); if (!x || !y || n < 512 || m < 512) return 0; int k = 0;
#define B8(v) ((uint32_t)((v) * 255 + .5f) & 255)
  for (; k < 32 && x[k * 4 + 3] != 0; k++) { f[k] = B8(x[k * 4]) << 16 | B8(x[k * 4 + 1]) << 8 | B8(x[k * 4 + 2]); if (isint) { int32_t *q = (int32_t *)y + k * 4; t[k] = (q[0] & 255) << 16 | (q[1] & 255) << 8 | (q[2] & 255); } else { float *q = (float *)y + k * 4; t[k] = B8(q[0]) << 16 | B8(q[1]) << 8 | B8(q[2]); } } return k; }
FN(g_fx2) { // tone, teraColor(0..1), teraTime, variant from/to, fusion from/to
  f4(c, a[0], fx.tone, 4); f4(c, a[1], fx.teraColor, 3); fx.tera = fx.teraColor[0] > 0 && fx.teraColor[1] > 0 && fx.teraColor[2] > 0; fx.teraTime = fx.tera ? D(c, a[2]) : 0; if (JS_IsObject(a[3])) fx.nvar = pal(c, a[3], a[4], fx.varFrom, fx.varTo, 0); if (JS_IsObject(a[5])) fx.nfus = pal(c, a[5], a[6], fx.fusFrom, fx.fusTo, 1); return UND; }
FN(n_measure) { size_t n; const char *s = JS_ToCStringLen(c, &n, a[2]); double w = font_measure(I(c, a[0]), D(c, a[1]), s, n); JS_FreeCString(c, s); return JS_NewFloat64(c, w); }
FN(n_bbox) { const char *s = JS_ToCString(c, a[2]); float x, y; font_bbox(I(c, a[0]), D(c, a[1]), s, &x, &y); JS_FreeCString(c, s); JSValue r = JS_NewArray(c); JS_SetPropertyUint32(c, r, 0, JS_NewFloat64(c, x)); JS_SetPropertyUint32(c, r, 1, JS_NewFloat64(c, y)); return r; }
FN(n_mktext) { // font, px, [str, x, y, color, shadow, sx, sy, stroke, strokeColor]*
  int nr = (ac - 2) / 9; if (nr <= 0) return JS_NULL; if (nr > 200) nr = 200; Run *r = calloc(nr, sizeof *r); char *b = 0; int bl = 0;
  for (int i = 0; i < nr; i++) { JSValueConst *q = a + 2 + i * 9; size_t n; const char *s = JS_ToCStringLen(c, &n, q[0]); b = realloc(b, bl + n + 1); memcpy(b + bl, s, n); r[i] = (Run){D(c, q[1]), D(c, q[2]), U(c, q[3]), U(c, q[4]), D(c, q[5]), D(c, q[6]), D(c, q[7]), U(c, q[8]), bl, (int)n}; bl += n; JS_FreeCString(c, s); }
  Txt *t = txt_new(I(c, a[0]), D(c, a[1]), b ? b : "", bl, r, nr); free(b); free(r); return wrap(c, kTxt, t); }
// ---- sound
FN(a_play) { const char *s = JS_ToCString(c, a[0]); int h = aud_play(s, D(c, a[1]), JS_ToBool(c, a[2]), D(c, a[3]), D(c, a[4])); JS_FreeCString(c, s); return JS_NewInt32(c, h); }
FN(a_stop) { aud_stop(I(c, a[0])); return UND; } FN(a_pause) { aud_pause(I(c, a[0]), I(c, a[1])); return UND; } FN(a_vol) { aud_vol(I(c, a[0]), D(c, a[1])); return UND; } FN(a_rate) { aud_rate(I(c, a[0]), D(c, a[1])); return UND; }
FN(a_state) { return JS_NewInt32(c, aud_state(I(c, a[0]))); } FN(a_pos) { return JS_NewFloat64(c, aud_pos(I(c, a[0]))); } FN(a_loop) { aud_loop(I(c, a[0]), D(c, a[1])); return UND; }
FN(a_len) { const char *s = JS_ToCString(c, a[0]); double d = aud_len(s); JS_FreeCString(c, s); return JS_NewFloat64(c, d); }
static const JSCFunctionListEntry N[] = {
#define F(n, f, k) JS_CFUNC_DEF(n, k, f)
  F("mem", n_mem, 2), F("log", n_log, 1), F("now", n_now, 0), F("gc", n_gc, 0), F("quit", n_quit, 1), F("shot", n_shot, 1),
#ifdef CENSUS
  F("census", n_census, 0),
#endif
  F("text", n_text, 1), F("json", n_json, 1), F("has", n_has, 1), F("saveGet", n_sget, 1), F("saveSet", n_sset, 2), F("saveDel", n_sdel, 1), F("btoa", n_btoa, 1), F("saveEnc", n_senc, 1), F("atob", n_atob, 1),
  F("tex", n_tex, 1), F("texBlank", n_blank, 2), F("texGet", n_get, 5), F("texPut", n_put, 6), F("atlas", n_atlas, 1), F("atlasFind", n_afind, 3), F("atlasName", n_aname, 2),
  F("begin", g_begin, 1), F("end", g_end, 0), F("env", g_env, 6), F("clip", g_clip, 4), F("quad", g_quad, 14), F("mask", g_mask, 11), F("rect", g_rect, 13), F("tri", g_tri, 8), F("drawText", g_text, 9), F("invert", g_invert, 0), F("fx", g_fx, 4), F("fx2", g_fx2, 7), F("measure", n_measure, 3), F("bbox", n_bbox, 3), F("mkText", n_mktext, 2),
  F("sndPlay", a_play, 5), F("sndStop", a_stop, 1), F("sndPause", a_pause, 2), F("sndVol", a_vol, 2), F("sndRate", a_rate, 2), F("sndState", a_state, 1), F("sndPos", a_pos, 1), F("sndLoop", a_loop, 2), F("sndLen", a_len, 1) };
static void jobs(void) { JSContext *x; int k; while ((k = JS_ExecutePendingJob(rt, &x)) != 0) if (k < 0) excep("job"); }
// PKR_PROF=<file>: "ms stack" lines sampled every 3 ms, and one "FRAME ms" line per frame (build/prof.py reads it)
static FILE *prof; static double proft;
static int on_prof(JSRuntime *r, void *o) { double t = now_ms(); if (t - proft >= 3) { static char b[16384]; JS_SampleStack(ctx, b, sizeof b); fprintf(prof, "%.1f %s\n", t - proft, b); proft = now_ms(); } return 0; }
int main(int ac, char **av) {
  setvbuf(stdout, 0, _IOLBF, 0); mallopt(M_MMAP_THRESHOLD, 128 << 10); mallopt(M_TRIM_THRESHOLD, 512 << 10); mallopt(M_ARENA_MAX, 2);
  const char *code = "game.qbc", *compile = 0; char p[700]; for (int i = 1; i < ac; i++) { if (!strcmp(av[i], "--dir")) snprintf(dir, sizeof dir, "%s", av[++i]); else if (!strcmp(av[i], "--compile")) compile = av[++i]; else code = av[i]; }
  rt = JS_NewRuntime(); JS_SetMaxStackSize(rt, 6 << 20); JS_SetGCThreshold(rt, 16 << 20); ctx = JS_NewContext(rt); JS_SetHostPromiseRejectionTracker(rt, rej, 0); if (getenv("PKR_PROF") && (prof = fopen(getenv("PKR_PROF"), "w"))) { proft = now_ms(); JS_SetInterruptHandler(rt, on_prof, 0); } size_t n; char *b; JSValue m;
  if (compile) { b = slurp(code, &n); if (!b) return puts("no source"), 1; m = JS_Eval(ctx, b, n, "game", JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY); if (JS_IsException(m)) { excep("compile"); return 1; } size_t l; uint8_t *o = JS_WriteObject(ctx, &l, m, JS_WRITE_OBJ_BYTECODE | JS_WRITE_OBJ_STRIP_SOURCE | (getenv("STRIP") ? JS_WRITE_OBJ_STRIP_DEBUG : 0)); FILE *f = fopen(compile, "wb"); int ok = f && o && fwrite(o, 1, l, f) == l; if (f) fclose(f); printf("bytecode %.1f MB\n", l / 1048576.); return !ok; }
  snprintf(p, sizeof p, "%s/assets.pak", dir); if (!pak_open(p)) { printf("cannot open %s\n", p); return 1; } snprintf(savedir, sizeof savedir, "%s/save", dir); mkdir(savedir, 0755);
  font_load("fonts/pokemon-emerald-pro.ttf"); font_load("fonts/pkmnems.ttf"); if (!plat_init()) return 1;
  JSClassDef d1 = {"NTex", .finalizer = f_tex}, d2 = {"NAtlas", .finalizer = f_atl}, d3 = {"NText", .finalizer = f_txt}; JS_NewClassID(rt, &kTex); JS_NewClassID(rt, &kAtl); JS_NewClassID(rt, &kTxt); JS_NewClass(rt, kTex, &d1); JS_NewClass(rt, kAtl, &d2); JS_NewClass(rt, kTxt, &d3);
  JSValue g = JS_GetGlobalObject(ctx), nat = JS_NewObject(ctx); JS_SetClassProto(ctx, kTex, JS_NewObject(ctx)); JS_SetClassProto(ctx, kAtl, JS_NewObject(ctx)); JS_SetClassProto(ctx, kTxt, JS_NewObject(ctx)); JS_SetPropertyFunctionList(ctx, nat, N, sizeof N / sizeof *N); JS_SetPropertyStr(ctx, g, "N", nat); if (getenv("PKR_RESUME")) JS_SetPropertyStr(ctx, g, "__RESUME", JS_TRUE); const char *ev = getenv("PKR_TEST"); if (ev) JS_SetPropertyStr(ctx, g, "__TEST", JS_NewString(ctx, ev));
  { int f = 0; const char *t = "Loading PokéRogue...", *q = "The first screen takes a little while."; Run a = {0, 0, 0xF8F8F8, 0xFF6B5A73, 2, 2, 0, 0, 0, (int)strlen(t)}, b2 = {0, 0, 0xA0A0B0, 0, 0, 0, 0, 0, 0, (int)strlen(q)}; float m1[6] = {1, 0, 0, 1, (FBW - font_measure(f, 48, t, strlen(t))) / 2, 170}, m2[6] = {1, 0, 0, 1, (FBW - font_measure(f, 32, q, strlen(q))) / 2, 210};
    for (int i = 0; i < 2; i++) { gfx_begin(i ? 0x201828 : 0x201829); Txt *x = txt_new(f, 48, t, strlen(t), &a, 1), *y = txt_new(f, 32, q, strlen(q), &b2, 1); gfx_text(x, m1, 1, 0xFFFFFF); gfx_text(y, m2, 1, 0xFFFFFF); gfx_end(); gfx_wait(); txt_free(x); txt_free(y); } if (getenv("PKR_TEST") && getenv("PKR_SPLASH")) save_shot("splash.bmp"); }
  snprintf(p, sizeof p, "%s/%s", *code == '/' ? "" : dir, code); double t = now_ms(); b = slurp(p, &n); if (!b) return printf("cannot open %s\n", p), 1; m = strstr(p, ".qbc") ? JS_ReadObject(ctx, (uint8_t *)b, n, JS_READ_OBJ_BYTECODE) : JS_Eval(ctx, b, n, "game", JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY); free(b); malloc_trim(0); if (JS_IsException(m)) { excep("load"); return 1; }
  printf("code loaded in %.0f ms\n", now_ms() - t); JS_ResolveModule(ctx, m); JSValue r = JS_EvalFunction(ctx, m); if (JS_IsException(r)) excep("start"); jobs();
  double last = now_ms(), stat = last, busy = 0, worst = 0; int frames = 0, drawn = 0, total = 0; const char *fv = getenv("PKR_FAST"); double step = fv ? atof(fv) : 0, vt = last; int perf = getenv("PKR_PERF") != 0;
  while (!quit) {
    double t0 = now_ms(); vt = step ? vt + step : t0; int k, dn; while (plat_poll(&k, &dn)) { if (k < 0) { quit = -k; break; } // -2: to the Game Switcher
      JSValue f = JS_GetPropertyStr(ctx, g, "__key"); if (JS_IsFunction(ctx, f)) { JSValue q[2] = {JS_NewInt32(ctx, k), JS_NewBool(ctx, dn)}, v = JS_Call(ctx, f, UND, 2, q); if (JS_IsException(v)) excep("key"); JS_FreeValue(ctx, v); } JS_FreeValue(ctx, f); }
    JSValue f = JS_GetPropertyStr(ctx, g, "__frame"); if (JS_IsFunction(ctx, f)) { JSValue q = JS_NewFloat64(ctx, vt), v = JS_Call(ctx, f, UND, 1, &q); if (JS_IsException(v)) excep("frame"); else drawn += JS_ToBool(ctx, v); JS_FreeValue(ctx, v); } JS_FreeValue(ctx, f); jobs();
    if (step && total++ == 300) { JSValue gm = JS_GetPropertyStr(ctx, g, "__game"); if (JS_IsUndefined(gm)) { puts("boot failed"); quit = 1; } JS_FreeValue(ctx, gm); }
    gcwhen(12); double e = now_ms() - t0; if (prof) { fprintf(prof, "FRAME %.0f\n", e); proft = now_ms(); } busy += e; if (e > worst) worst = e; frames++;
    if (perf && now_ms() - stat > 5000) { long rs, sw; rss(&rs, &sw); JSMemoryUsage *u = 0; (void)u; printf("GC %d, %.0f ms each, worst %.0f | ", gcn, gcn ? gcms / gcn : 0, gcworst); gcn = gcms = gcworst = 0; printf("PERF fps %.1f drawn %d | js avg %.1f worst %.1f | raster %.1f ms | tex %.1f MB rss %ld swap %ld KB\n", frames * 1000. / (now_ms() - stat), drawn, busy / frames, worst, gfx_raster_ms, gfx_tex_bytes / 1048576., rs, sw); stat = now_ms(); frames = drawn = 0; busy = worst = 0; }
    if (!step) { double want = last + 1000. / 30, nw = now_ms(); if (nw < want) { usleep((want - nw) * 1000); last = want; } else last = nw; }
  }
  save_wait(); if (quit == 2) onion_switcher(gfx_front(), FBW, FBH); gfx_wait(); plat_quit(); if (quit == 3) { puts("restarting"); unsetenv("PKR_RESUME"); fflush(stdout); execv("/proc/self/exe", av); perror("restart"); } fflush(stdout); _exit(0);
}
