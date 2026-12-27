#include "engine.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARGB(r, g, b, a) ((uint32_t)(a) << 24 | (uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))
static inline int cl8(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (int)(v + .5f); }
// ---------------------------------------------------------------- textures
struct Tex { int ref, w, h, ncol; const PakEnt *e; uint32_t *pal; uint8_t *idx; uint32_t *rgba; unsigned used, ver, id; Tex *next, *prev; };
static Tex texs = {.next = &texs, .prev = &texs};
static pthread_mutex_t tmx = PTHREAD_MUTEX_INITIALIZER;
static unsigned frameno, texid; int gfx_tex_budget = 10 << 20; size_t gfx_tex_bytes; float gfx_raster_ms;
static Tex *tnew(void) { Tex *t = calloc(1, sizeof *t); t->ref = 1; t->id = ++texid; t->next = texs.next; t->prev = &texs; t->next->prev = t; texs.next = t; return t; }
Tex *tex_open(const char *n) {
  const PakEnt *e = pak_find(n); uint16_t h[4]; if (!e || e->type != 2 || !pak_read(e, 0, h, 8)) return 0;
  pthread_mutex_lock(&tmx); Tex *t = tnew(); t->e = e; t->w = h[0]; t->h = h[1]; t->ncol = h[2]; pthread_mutex_unlock(&tmx); return t;
}
Tex *tex_blank(int w, int h) { pthread_mutex_lock(&tmx); Tex *t = tnew(); t->w = MAX(w, 1); t->h = MAX(h, 1); t->rgba = calloc(t->w * t->h, 4); pthread_mutex_unlock(&tmx); return t; }
void tex_size(Tex *t, int *w, int *h) { *w = t->w; *h = t->h; }
static void tex_unload(Tex *t) { if (t->idx) { gfx_tex_bytes -= t->w * t->h + t->ncol * 4; free(t->idx); free(t->pal); t->idx = 0; t->pal = 0; } }
static void unref(Tex *t) { if (__atomic_sub_fetch(&t->ref, 1, __ATOMIC_ACQ_REL)) return; tex_unload(t); free(t->rgba); t->prev->next = t->next; t->next->prev = t->prev; free(t); }
void tex_free(Tex *t) { pthread_mutex_lock(&tmx); unref(t); pthread_mutex_unlock(&tmx); }
static int tex_load(Tex *t) { // tmx held
  t->used = frameno; if (t->idx || t->rgba) return 1; if (!t->e) return 0;
  uint8_t *z = malloc(t->e->csize); if (!z) return 0;
  if (!pak_read(t->e, 0, z, t->e->csize)) { free(z); return 0; }
  t->pal = malloc(t->ncol * 4 + 4); t->idx = malloc(t->w * t->h + 1);
  if (!t->pal || !t->idx || lz4_dec(z + 8 + t->ncol * 4, t->e->csize - 8 - t->ncol * 4, t->idx, t->w * t->h) != t->w * t->h) { free(z); free(t->pal); free(t->idx); t->pal = 0; t->idx = 0; return 0; }
  for (int i = 0; i < t->ncol; i++) { uint8_t *p = z + 8 + i * 4; t->pal[i] = ARGB(p[0], p[1], p[2], p[3]); }
  free(z); gfx_tex_bytes += t->w * t->h + t->ncol * 4; return 1;
}
static void tex_evict(void) { // least recently drawn first, never one drawn this frame
  while (gfx_tex_bytes > (size_t)gfx_tex_budget) { Tex *b = 0; for (Tex *t = texs.next; t != &texs; t = t->next) if (t->idx && t->used != frameno && (!b || t->used < b->used)) b = t; if (!b) return; tex_unload(b); }
}
void tex_get(Tex *t, int x, int y, int w, int h, uint8_t *o) {
  pthread_mutex_lock(&tmx); memset(o, 0, w * h * 4);
  if (tex_load(t)) for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int u = x + i, v = y + j; if (u < 0 || v < 0 || u >= t->w || v >= t->h) continue;
    uint32_t c = t->rgba ? t->rgba[v * t->w + u] : t->pal[t->idx[v * t->w + u]]; uint8_t *p = o + (j * w + i) * 4; p[0] = c >> 16; p[1] = c >> 8; p[2] = c; p[3] = c >> 24; }
  pthread_mutex_unlock(&tmx);
}
void tex_put(Tex *t, int x, int y, int w, int h, const uint8_t *s) {
  gfx_wait(); pthread_mutex_lock(&tmx); t->ver++;
  if (t->rgba) for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int u = x + i, v = y + j; if (u < 0 || v < 0 || u >= t->w || v >= t->h) continue; const uint8_t *p = s + (j * w + i) * 4; t->rgba[v * t->w + u] = ARGB(p[0], p[1], p[2], p[3]); }
  pthread_mutex_unlock(&tmx);
}
// ---------------------------------------------------------------- fonts
typedef struct { uint8_t *data; stbtt_fontinfo i; } Font; static Font fonts[8]; static int nfont;
typedef struct Gl { struct Gl *next; uint32_t key; float px; short w, h, ox, oy; uint8_t a[]; } Gl;
static Gl *gtab[256]; static size_t gbytes; static pthread_mutex_t fmx = PTHREAD_MUTEX_INITIALIZER;
int font_load(const char *n) { const PakEnt *e = pak_find(n); if (!e || nfont == 8) return -1; Font *f = &fonts[nfont]; f->data = pak_load(e); if (!f->data || !stbtt_InitFont(&f->i, f->data, 0)) return -1; return nfont++; }
static int u8(const char **s, const char *e) { const uint8_t *p = (const uint8_t *)*s; int c = *p++, n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; if (n) c &= 0x3F >> n; while (n-- && (const char *)p < e) c = c << 6 | (*p++ & 63); *s = (const char *)p; return c; }
static int pick(int *f, int cp) { int g = stbtt_FindGlyphIndex(&fonts[*f].i, cp); if (g || cp < 33) return g; for (int k = 0; k < nfont; k++) if ((g = stbtt_FindGlyphIndex(&fonts[k].i, cp))) { *f = k; return g; } return 0; }
static float adv(int f, float px, int g) { int a, l; stbtt_GetGlyphHMetrics(&fonts[f].i, g, &a, &l); return a * stbtt_ScaleForMappingEmToPixels(&fonts[f].i, px); }
float font_measure(int f, float px, const char *s, int n) { float w = 0; const char *e = s + n; if (f < 0 || f >= nfont) return n * px * .5f; while (s < e) { int c = u8(&s, e), k = f, g = pick(&k, c); w += adv(k, px, g); } return w; }
void font_bbox(int f, float px, const char *s, float *as, float *de) {
  *as = *de = 0; const char *e = s + strlen(s); if (f < 0 || f >= nfont) { *as = px * .8f; *de = px * .2f; return; }
  while (s < e) { int c = u8(&s, e), k = f, g = pick(&k, c), a, b, x, y; float z = stbtt_ScaleForMappingEmToPixels(&fonts[k].i, px); if (stbtt_GetGlyphBox(&fonts[k].i, g, &a, &b, &x, &y)) { *as = MAX(*as, y * z); *de = MAX(*de, -b * z); } }
}
static Gl *glyph(int f, float px, int cp) {
  uint32_t key = (uint32_t)f << 24 | cp, h = (key * 2654435761u ^ (uint32_t)(px * 4) * 40503u) >> 7 & 255; for (Gl *g = gtab[h]; g; g = g->next) if (g->key == key && g->px == px) return g;
  int k = f, gi = pick(&k, cp), x0, y0, x1, y1; float z = stbtt_ScaleForMappingEmToPixels(&fonts[k].i, px); stbtt_GetGlyphBitmapBox(&fonts[k].i, gi, z, z, &x0, &y0, &x1, &y1);
  int w = MAX(0, x1 - x0), hh = MAX(0, y1 - y0); Gl *g = malloc(sizeof *g + w * hh); g->key = key; g->px = px; g->w = w; g->h = hh; g->ox = x0; g->oy = y0;
  if (w && hh) stbtt_MakeGlyphBitmap(&fonts[k].i, g->a, w, hh, w, z, z, gi);
  g->next = gtab[h]; gtab[h] = g; gbytes += sizeof *g + w * hh; return g;
}
struct Txt { int ref, font, nr, slen; float px; unsigned id; Run *r; char *s; }; static unsigned txtid;
Txt *txt_new(int f, float px, const char *s, int sl, const Run *r, int nr) { Txt *t = malloc(sizeof *t + nr * sizeof(Run) + sl + 1); t->ref = 1; t->font = f; t->px = px; t->nr = nr; t->slen = sl; t->id = ++txtid; t->r = (Run *)(t + 1); t->s = (char *)(t->r + nr); memcpy(t->r, r, nr * sizeof(Run)); memcpy(t->s, s, sl); t->s[sl] = 0; return t; }
static void tunref(Txt *t) { if (!__atomic_sub_fetch(&t->ref, 1, __ATOMIC_ACQ_REL)) free(t); }
void txt_free(Txt *t) { tunref(t); }
// ---------------------------------------------------------------- command recording
enum { C_QUAD, C_RECT, C_TRI, C_TEXT, C_CLIP, C_MASK, C_INV };
typedef struct { int op, blend, fx, texid, ver; float alpha, m[6], src[4]; uint32_t col; int clip[4]; void *p; } Cmd;
typedef struct { Cmd *c; int n, cap; Fx *fx; int nfx, capfx; Env env; uint32_t clear; uint64_t hash; } List;
static List L[2]; static int cur; static uint32_t *fb[2]; static int fbi; static uint8_t *maskb; static int maskOn;
static pthread_t th; static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER; static List *job; static int started;
static Cmd *push(int op) { List *l = &L[cur]; if (l->n == l->cap) l->c = realloc(l->c, (l->cap = l->cap ? l->cap * 2 : 256) * sizeof(Cmd)); Cmd *c = &l->c[l->n++]; memset(c, 0, sizeof *c); c->op = op; c->fx = -1; return c; }
static void *worker(void *);
void gfx_begin(uint32_t clear) {
  if (!started) { for (int i = 0; i < 2; i++) fb[i] = aligned_alloc(64, FBW * FBH * 4), memset(fb[i], 0, FBW * FBH * 4); maskb = malloc(FBW * FBH); started = 1; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256 << 10); pthread_create(&th, &a, worker, 0); }
  L[cur].n = L[cur].nfx = 0; L[cur].clear = clear;
}
void gfx_env(const Env *e) { L[cur].env = *e; }
void gfx_clip(int x, int y, int w, int h) { Cmd *c = push(C_CLIP); c->clip[0] = x; c->clip[1] = y; c->clip[2] = w; c->clip[3] = h; }
static void tq(Cmd *c, Tex *t, const float s[4], const float m[6]) { c->p = t; c->texid = t->id; c->ver = t->ver; memcpy(c->src, s, 16); memcpy(c->m, m, 24); __atomic_add_fetch(&t->ref, 1, __ATOMIC_RELAXED); }
void gfx_quad(Tex *t, const float s[4], const float m[6], float al, int bl, const Fx *fx, int reuse) {
  // off-screen quads are dropped here, before they cost anything
  float x[4], y[4]; for (int i = 0; i < 4; i++) { float u = i & 1 ? s[2] : 0, v = i & 2 ? s[3] : 0; x[i] = m[0] * u + m[2] * v + m[4]; y[i] = m[1] * u + m[3] * v + m[5]; }
  float a = MIN(MIN(x[0], x[1]), MIN(x[2], x[3])), b = MAX(MAX(x[0], x[1]), MAX(x[2], x[3])), c0 = MIN(MIN(y[0], y[1]), MIN(y[2], y[3])), d = MAX(MAX(y[0], y[1]), MAX(y[2], y[3]));
  if (b <= 0 || d <= 0 || a >= FBW || c0 >= FBH || al < .004f) return;
  Cmd *c = push(C_QUAD); tq(c, t, s, m); c->alpha = al; c->blend = bl;
  if (fx && fx->on) { List *l = &L[cur]; if (!reuse || !l->nfx) { if (l->nfx == l->capfx) l->fx = realloc(l->fx, (l->capfx = l->capfx ? l->capfx * 2 : 32) * sizeof(Fx)); l->fx[l->nfx++] = *fx; } c->fx = l->nfx - 1; }
}
void gfx_mask(Tex *t, const float s[4], const float m[6]) { Cmd *c = push(C_MASK); if (t) tq(c, t, s, m); }
void gfx_rect(const float r[4], const float m[6], uint32_t rgb, float al, int bl) { if (al < .004f) return; Cmd *c = push(C_RECT); memcpy(c->src, r, 16); memcpy(c->m, m, 24); c->col = rgb; c->alpha = al; c->blend = bl; }
void gfx_tri(const float p[6], uint32_t rgb, float al) { Cmd *c = push(C_TRI); memcpy(c->m, p, 24); c->col = rgb; c->alpha = al; }
void gfx_text(Txt *t, const float m[6], float al, uint32_t tint) { if (al < .004f || !t->nr) return; Cmd *c = push(C_TEXT); c->p = t; c->texid = t->id; memcpy(c->m, m, 24); c->alpha = al; c->col = tint; __atomic_add_fetch(&t->ref, 1, __ATOMIC_RELAXED); }
void gfx_invert(void) { push(C_INV); }
static uint64_t hsh(uint64_t h, const void *p, size_t n) { const uint32_t *w = p; for (n /= 4; n--;) h = (h ^ *w++) * 0x9E3779B97F4A7C15ull, h ^= h >> 29; return h; }
static void drop(List *l) { pthread_mutex_lock(&tmx); for (int i = 0; i < l->n; i++) { Cmd *c = &l->c[i]; if (!c->p) continue; if (c->op == C_TEXT) tunref(c->p); else unref(c->p); } pthread_mutex_unlock(&tmx); l->n = 0; }
int gfx_end(void) {
  static uint64_t last; List *l = &L[cur]; uint64_t h = hsh(l->clear + 7, l->c, l->n * sizeof(Cmd)); h = hsh(h, l->fx, l->nfx * sizeof(Fx)); if (l->nfx) h = hsh(h, &l->env, sizeof(Env));
  if (h == last) { drop(l); return 0; } last = h; gfx_wait();
  pthread_mutex_lock(&mx); job = l; cur ^= 1; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mx); return 1;
}
void gfx_wait(void) { pthread_mutex_lock(&mx); while (job) pthread_cond_wait(&cv, &mx); pthread_mutex_unlock(&mx); }
uint32_t *gfx_front(void) { gfx_wait(); return fb[fbi ^ 1]; }
// ---------------------------------------------------------------- palette effects (the game's fragment shaders, applied to palette entries)
static float ov(float b, float s) { return b < .5f ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s); }
static float h2(float a, float b, float h) { if (h < 0) h += 1; else if (h > 1) h -= 1; return 6 * h < 1 ? a + (b - a) * 6 * h : 2 * h < 1 ? b : 3 * h < 2 ? a + (b - a) * (2 / 3.f - h) * 6 : a; }
static void hsl(const float c[3], float o[3]) { float mn = MIN(MIN(c[0], c[1]), c[2]), mxv = MAX(MAX(c[0], c[1]), c[2]), d = mxv - mn; o[2] = (mxv + mn) / 2; if (d == 0) { o[0] = o[1] = 0; return; } o[1] = o[2] < .5f ? d / (mxv + mn) : d / (2 - mxv - mn);
  float r = ((mxv - c[0]) / 6 + d / 2) / d, g = ((mxv - c[1]) / 6 + d / 2) / d, b = ((mxv - c[2]) / 6 + d / 2) / d; float h = c[0] == mxv ? b - g : c[1] == mxv ? 1 / 3.f + r - b : 2 / 3.f + g - r; o[0] = h < 0 ? h + 1 : h > 1 ? h - 1 : h; }
static void hue(float c[3], const float s[3]) { float a[3], b[3]; hsl(c, a); hsl(s, b); if (a[1] == 0) { c[0] = c[1] = c[2] = a[2]; return; } float q = a[2] < .5f ? a[2] * (1 + a[1]) : a[2] + a[1] - a[1] * a[2], p = 2 * a[2] - q; c[0] = h2(p, q, b[0] + 1 / 3.f); c[1] = h2(p, q, b[0]); c[2] = h2(p, q, b[0] - 1 / 3.f); }
static void hsv(float h, float s, float v, float o[3]) { h -= floorf(h); for (int i = 0; i < 3; i++) { float k = h + (i == 0 ? 1.f : i == 1 ? 2 / 3.f : 1 / 3.f); k = fabsf((k - floorf(k)) * 6 - 3) - 1; k = k < 0 ? 0 : k > 1 ? 1 : k; o[i] = v * (1 + (k - 1) * s); } }
static uint32_t fxcol(uint32_t px, const Fx *f, const Env *e, int terrain) {
  int a = px >> 24; if (!a) return 0; uint32_t rgb = px & 0xFFFFFF;
  for (int i = 0; i < f->nvar; i++) if (f->varFrom[i] == rgb) { rgb = f->varTo[i]; break; }
  float t[3] = {(rgb >> 16) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f}, c[3];
  for (int i = 0; i < f->nfus; i++) if (f->fusFrom[i] == rgb) { float g = (t[0] + t[1] + t[2]) / 3, s[3] = {(f->fusTo[i] >> 16) / 255.f, (f->fusTo[i] >> 8 & 255) / 255.f, (f->fusTo[i] & 255) / 255.f}; for (int k = 0; k < 3; k++) t[k] = g <= .5f ? 2 * g * s[k] : 1 - 2 * (1 - g) * (1 - s[k]); break; }
  float ti[3] = {(f->tint >> 16 & 255) / 255.f, (f->tint >> 8 & 255) / 255.f, (f->tint & 255) / 255.f}; for (int k = 0; k < 3; k++) c[k] = t[k] * ti[k];
  if (f->tera) { const float *q = f->teraColor; float o[3] = {c[0], c[1], c[2]}, p[3], l = .35f + .4f * (c[0] * .3f + c[1] * .59f + c[2] * .11f); hue(o, q); hsv((l - 86 / 255.f) * 4 + f->teraTime * 255, l, l, p);
    for (int k = 0; k < 3; k++) { c[k] += (o[k] - c[k]) * .625f; c[k] = ov(c[k], (p[k] + q[k]) / 2); } float mxv = MAX(MAX(q[0], q[1]), q[2]), mn = MIN(MIN(q[0], q[1]), q[2]), s = mxv > 0 ? (mxv - mn) / mxv : 0; if (mn < 1) for (int k = 0; k < 3; k++) c[k] += (q[k] - c[k]) * (1 - s) / 2; }
  if (f->fill) for (int k = 0; k < 3; k++) c[k] = ti[k];
  float lu = c[0] * .299f + c[1] * .587f + c[2] * .114f; for (int k = 0; k < 3; k++) { c[k] += (lu - c[k]) * f->tone[3]; c[k] += f->tone[k] / 255; c[k] = c[k] < 0 ? 0 : c[k] > 1 ? 1 : c[k]; }
  if (f->timeTint) for (int k = 0; k < 3; k++) c[k] = ov(e->day[k], c[k]);
  if (terrain) hue(c, e->terrain);
  return ARGB(cl8(c[0] * 255), cl8(c[1] * 255), cl8(c[2] * 255), a);
}
typedef struct { uint64_t key; int cls; uint32_t c[256]; } Lut; static Lut *luts; // cls: 0 opaque, 1 on/off, 2 blended
static Lut *lut(Tex *t, const Fx *f, const Env *e, int al, int terrain) {
  if (!luts) luts = calloc(64, sizeof *luts); uint64_t k = t->id * 0x9E3779B97F4A7C15ull ^ (uint64_t)al << 20 ^ terrain; if (f) { k = hsh(k, f, sizeof *f); k = hsh(k, e, sizeof *e); } k |= 1;
  Lut *l = &luts[(k >> 40) & 63]; if (l->key == k) return l; l->key = k; int seen = 0;
  for (int i = 0; i < t->ncol; i++) { uint32_t c = f ? fxcol(t->pal[i], f, e, terrain) : t->pal[i]; int a = (c >> 24) * al / 255; seen |= a == 0 ? 1 : a >= 254 ? 2 : 4; if (a >= 254) a = 255;
    l->c[i] = a == 0 ? 0 : a == 255 ? c | 0xFF000000u : ARGB((c >> 16 & 255) * a / 255, (c >> 8 & 255) * a / 255, (c & 255) * a / 255, a); }
  l->cls = seen & 4 ? 2 : seen & 1 ? 1 : 0; return l;
}
// ---------------------------------------------------------------- rasteriser
static int cx0, cy0, cx1, cy1;
static void span(uint32_t *d, const uint32_t *s, const uint8_t *m, int n, int cls, int bl) { // s: premultiplied
  if (m) { for (int i = 0; i < n; i++) if (m[i] && s[i]) { int a = 255 - (s[i] >> 24); uint32_t q = d[i], rb = q & 0xFF00FF, g = q & 0xFF00; rb = ((rb * a + 0x800080) >> 8) & 0xFF00FF; g = ((g * a + 0x8000) >> 8) & 0xFF00; d[i] = s[i] + rb + g; } return; }
  if (bl == 1) { for (int i = 0; i < n; i++) { uint32_t q = d[i], p = s[i]; int r = (q >> 16 & 255) + (p >> 16 & 255), g = (q >> 8 & 255) + (p >> 8 & 255), b = (q & 255) + (p & 255); d[i] = ARGB(MIN(r, 255), MIN(g, 255), MIN(b, 255), 255); } return; }
  if (bl == 2) { for (int i = 0; i < n; i++) { uint32_t q = d[i], p = s[i]; int ia = 255 - (p >> 24); d[i] = ARGB((q >> 16 & 255) * ((p >> 16 & 255) + ia) / 255, (q >> 8 & 255) * ((p >> 8 & 255) + ia) / 255, (q & 255) * ((p & 255) + ia) / 255, 255); } return; }
  if (bl == 3) { for (int i = 0; i < n; i++) { uint32_t q = d[i], p = s[i]; int r = q >> 16 & 255, g = q >> 8 & 255, b = q & 255, R = p >> 16 & 255, G = p >> 8 & 255, B = p & 255; d[i] = ARGB(r + R - r * R / 255, g + G - g * G / 255, b + B - b * B / 255, 255); } return; }
  if (bl == 11) { for (int i = 0; i < n; i++) if (s[i]) { uint32_t q = d[i], p = s[i]; d[i] = ARGB(abs((int)(q >> 16 & 255) - (int)(p >> 16 & 255)), abs((int)(q >> 8 & 255) - (int)(p >> 8 & 255)), abs((int)(q & 255) - (int)(p & 255)), 255); } return; }
  if (cls == 0) { memcpy(d, s, n * 4); return; }
  if (cls == 1) { for (int i = 0; i < n; i++) d[i] = s[i] ? s[i] : d[i]; return; }
  for (int i = 0; i < n; i++) { uint32_t p = s[i], q = d[i], a = 255 - (p >> 24), rb = q & 0xFF00FF, g = q & 0xFF00; rb = ((rb * a + 0x800080) >> 8) & 0xFF00FF; g = ((g * a + 0x8000) >> 8) & 0xFF00; d[i] = p + rb + g; }
}
static void quad(const Cmd *c, List *l, uint32_t *o, int tomask) {
  Tex *t = c->p; pthread_mutex_lock(&tmx); int ok = tex_load(t); pthread_mutex_unlock(&tmx); if (!ok) return;
  static uint32_t line[FBW]; static short xs[FBW]; const float *m = c->m, *s = c->src; int al = cl8(c->alpha * 255);
  const Fx *f = c->fx >= 0 ? &l->fx[c->fx] : 0; Lut *A = 0, *B = 0; int cut = 1 << 30;
  if (!t->rgba) { A = lut(t, f, &l->env, al, 0); if (f && f->terrainRatio > 0 && l->env.terrain[0] + l->env.terrain[1] + l->env.terrain[2] > 0) { static Lut keep; keep = *A; A = &keep; B = lut(t, f, &l->env, al, 1); cut = (int)(t->h * (1 - f->terrainRatio)); } }
  int sx = (int)s[0], sy = (int)s[1], sw = MAX(1, (int)(s[2] + .5f)), sh = MAX(1, (int)(s[3] + .5f)); int axis = fabsf(m[1]) < 1e-4f && fabsf(m[2]) < 1e-4f;
  float X[4], Y[4]; for (int i = 0; i < 4; i++) { float u = i & 1 ? s[2] : 0, v = i & 2 ? s[3] : 0; X[i] = m[0] * u + m[2] * v + m[4]; Y[i] = m[1] * u + m[3] * v + m[5]; }
  float fx0 = MIN(MIN(X[0], X[1]), MIN(X[2], X[3])), fx1 = MAX(MAX(X[0], X[1]), MAX(X[2], X[3])), fy0 = MIN(MIN(Y[0], Y[1]), MIN(Y[2], Y[3])), fy1 = MAX(MAX(Y[0], Y[1]), MAX(Y[2], Y[3]));
  int x0 = MAX(cx0, (int)ceilf(fx0 - .5f)), x1 = MIN(cx1, (int)ceilf(fx1 - .5f)), y0 = MAX(cy0, (int)ceilf(fy0 - .5f)), y1 = MIN(cy1, (int)ceilf(fy1 - .5f)); if (x0 >= x1 || y0 >= y1) return;
  float det = m[0] * m[3] - m[1] * m[2]; if (fabsf(det) < 1e-9f) return; float ia = m[3] / det, ib = -m[1] / det, ic = -m[2] / det, id = m[0] / det; int n = x1 - x0;
  if (axis) for (int i = 0; i < n; i++) { int u = (int)floorf((x0 + i + .5f - m[4]) * ia); xs[i] = (short)(MAX(0, MIN(sw - 1, u)) + sx); }
  for (int i = 0; axis && i < n; i++) if (xs[i] < 0 || xs[i] >= t->w) xs[i] = MAX(0, MIN(t->w - 1, xs[i]));
  int pv = -1;
  for (int y = y0; y < y1; y++) {
    uint8_t *mk = tomask ? maskb + y * FBW + x0 : 0; const uint32_t *lc = 0; int cls = 2;
    if (axis) {
      int v = (int)floorf((y + .5f - m[5]) * id); v = MAX(0, MIN(sh - 1, v)) + sy; if (v < 0 || v >= t->h) continue;
      if (t->rgba) { if (v != pv) { const uint32_t *r = t->rgba + v * t->w; for (int i = 0; i < n; i++) { uint32_t p = r[xs[i]]; int a = (p >> 24) * al / 255; if (f && f->tint != 0xFFFFFF) p = (p & 0xFF000000u) | (fxcol(p, f, &l->env, 0) & 0xFFFFFF); line[i] = a ? ARGB((p >> 16 & 255) * a / 255, (p >> 8 & 255) * a / 255, (p & 255) * a / 255, a) : 0; } } }
      else { Lut *q = v >= cut ? B : A; lc = q->c; cls = q->cls; if (v != pv) { const uint8_t *r = t->idx + v * t->w; int i = 0; for (; i + 4 <= n; i += 4) { line[i] = lc[r[xs[i]]]; line[i + 1] = lc[r[xs[i + 1]]]; line[i + 2] = lc[r[xs[i + 2]]]; line[i + 3] = lc[r[xs[i + 3]]]; } for (; i < n; i++) line[i] = lc[r[xs[i]]]; } }
      pv = v;
    } else {
      float u = (x0 + .5f - m[4]) * ia + (y + .5f - m[5]) * ic, v = (x0 + .5f - m[4]) * ib + (y + .5f - m[5]) * id;
      for (int i = 0; i < n; i++, u += ia, v += ib) { line[i] = 0; if (u < 0 || v < 0 || u >= sw || v >= sh) continue; int a = sx + (int)u, b = sy + (int)v; if (a < 0 || b < 0 || a >= t->w || b >= t->h) continue;
        if (t->rgba) { uint32_t p = t->rgba[b * t->w + a]; int q = (p >> 24) * al / 255; line[i] = q ? ARGB((p >> 16 & 255) * q / 255, (p >> 8 & 255) * q / 255, (p & 255) * q / 255, q) : 0; } else line[i] = (b >= cut ? B : A)->c[t->idx[b * t->w + a]]; }
    }
    if (mk) { for (int i = 0; i < n; i++) mk[i] = line[i] >> 24 > 127; continue; }
    span(o + y * FBW + x0, line, maskOn ? maskb + y * FBW + x0 : 0, n, cls, c->blend);
  }
}
static void fillrect(uint32_t *o, int x0, int y0, int x1, int y1, uint32_t rgb, float al, int bl) {
  static uint32_t line[FBW]; int a = cl8(al * 255); x0 = MAX(x0, cx0); y0 = MAX(y0, cy0); x1 = MIN(x1, cx1); y1 = MIN(y1, cy1); if (x0 >= x1 || y0 >= y1 || !a) return;
  uint32_t p = ARGB((rgb >> 16 & 255) * a / 255, (rgb >> 8 & 255) * a / 255, (rgb & 255) * a / 255, a); for (int i = 0; i < x1 - x0; i++) line[i] = p; for (int y = y0; y < y1; y++) span(o + y * FBW + x0, line, maskOn ? maskb + y * FBW + x0 : 0, x1 - x0, a == 255 ? 0 : 2, bl);
}
static void tri(uint32_t *o, const float *p, uint32_t rgb, float al) {
  float y0 = MIN(MIN(p[1], p[3]), p[5]), y1 = MAX(MAX(p[1], p[3]), p[5]);
  for (int y = MAX(cy0, (int)ceilf(y0 - .5f)); y < cy1 && y + .5f < y1; y++) { float yc = y + .5f, a = 1e9f, b = -1e9f; for (int i = 0; i < 3; i++) { const float *s = p + i * 2, *e = p + (i + 1) % 3 * 2; if ((s[1] <= yc) == (e[1] <= yc)) continue; float x = s[0] + (yc - s[1]) * (e[0] - s[0]) / (e[1] - s[1]); a = MIN(a, x); b = MAX(b, x); } if (a < b) fillrect(o, (int)ceilf(a - .5f), y, (int)ceilf(b - .5f), y + 1, rgb, al, 0); }
}
static void blit(uint32_t *o, const Gl *g, int x, int y, uint32_t rgb, int al) {
  x += g->ox; y += g->oy; int i0 = MAX(0, cx0 - x), i1 = MIN(g->w, cx1 - x); uint32_t rb = rgb & 0xFF00FF, gg = rgb & 0xFF00;
  for (int j = MAX(0, cy0 - y); j < g->h && y + j < cy1; j++) { uint32_t *d = o + (y + j) * FBW + x; const uint8_t *s = g->a + j * g->w; for (int i = i0; i < i1; i++) { int a = s[i]; if (!a) continue; a = a * al >> 8; a += a >> 7; uint32_t q = d[i]; d[i] = a >= 256 ? rgb | 0xFF000000u : 0xFF000000u | (((rb * a + (q & 0xFF00FF) * (256 - a)) >> 8) & 0xFF00FF) | (((gg * a + (q & 0xFF00) * (256 - a)) >> 8) & 0xFF00); } }
}
static uint32_t mul(uint32_t c, uint32_t t) { return t == 0xFFFFFF ? c & 0xFFFFFF : ARGB((c >> 16 & 255) * (t >> 16 & 255) / 255, (c >> 8 & 255) * (t >> 8 & 255) / 255, (c & 255) * (t & 255) / 255, 0); }
static void text(uint32_t *o, const Cmd *c) {
  Txt *t = c->p; const float *m = c->m; float k = sqrtf(m[2] * m[2] + m[3] * m[3]), kx = sqrtf(m[0] * m[0] + m[1] * m[1]); float px = roundf(t->px * k * 4) / 4; int al = cl8(c->alpha * 255) + 1; if (px < 3 || t->font < 0) return;
  if (gbytes > 768 << 10) { for (int i = 0; i < 256; i++) for (Gl *g = gtab[i], *n; g; g = n) n = g->next, free(g); memset(gtab, 0, sizeof gtab); gbytes = 0; }
  for (int r = 0; r < t->nr; r++) { const Run *R = &t->r[r]; int sh = R->shadow >> 24 && (R->sx || R->sy), st = R->stroke > 0;
    for (int pass = sh ? 0 : st ? 1 : 2; pass < 3; pass++) { if (pass == 1 && !st) continue; const char *s = t->s + R->off, *e = s + R->len; float x = R->x;
      int dx = pass ? 0 : (int)ceilf(R->sx * kx - .4f), dy = pass ? 0 : (int)ceilf(R->sy * k - .4f); uint32_t col = mul(pass == 0 ? R->shadow : pass == 1 ? R->strokeColor : R->color, c->col);
      while (s < e) { int cp = u8(&s, e), f = t->font, gi = pick(&f, cp); float ad = adv(f, t->px, gi); if (cp > 32) { Gl *g = glyph(t->font, px, cp); int X = (int)floorf(m[0] * x + m[2] * R->y + m[4] + .5f) + dx, Y = (int)floorf(m[1] * x + m[3] * R->y + m[5] + .5f) + dy;
          if (pass == 1) { int w = MAX(1, (int)(R->stroke * k / 2 + .5f)); for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (i || j) blit(o, g, X + i * w, Y + j * w, col, al); } else blit(o, g, X, Y, col, al); } x += ad; } } }
}
static void clipto(const int *q) { if (q[2] < 0) { cx0 = cy0 = 0; cx1 = FBW; cy1 = FBH; } else { cx0 = MAX(0, q[0]); cy0 = MAX(0, q[1]); cx1 = MIN(FBW, q[0] + q[2]); cy1 = MIN(FBH, q[1] + q[3]); } }
static void raster(List *l, uint32_t *o) {
  static const int none[4] = {0, 0, -1, -1}; clipto(none); maskOn = 0; frameno++; for (int i = 0; i < FBW * FBH; i++) o[i] = l->clear | 0xFF000000u;
  for (int i = 0; i < l->n; i++) { Cmd *c = &l->c[i]; switch (c->op) {
    case C_CLIP: clipto(c->clip); break; case C_QUAD: quad(c, l, o, 0); break;
    case C_MASK: maskOn = 0; if (c->p) { memset(maskb, 0, FBW * FBH); quad(c, l, o, 1); maskOn = 1; } break;
    case C_RECT: { const float *m = c->m, *r = c->src; if (fabsf(m[1]) < 1e-4f && fabsf(m[2]) < 1e-4f) { float a = m[0] * r[0] + m[4], b = m[0] * (r[0] + r[2]) + m[4], p = m[3] * r[1] + m[5], q = m[3] * (r[1] + r[3]) + m[5]; fillrect(o, (int)ceilf(MIN(a, b) - .5f), (int)ceilf(MIN(p, q) - .5f), (int)ceilf(MAX(a, b) - .5f), (int)ceilf(MAX(p, q) - .5f), c->col, c->alpha, c->blend); }
        else { float P[8]; for (int k = 0; k < 4; k++) { float u = r[0] + (k == 1 || k == 2 ? r[2] : 0), v = r[1] + (k >= 2 ? r[3] : 0); P[k * 2] = m[0] * u + m[2] * v + m[4]; P[k * 2 + 1] = m[1] * u + m[3] * v + m[5]; } float A[6] = {P[0], P[1], P[2], P[3], P[4], P[5]}, B[6] = {P[0], P[1], P[4], P[5], P[6], P[7]}; tri(o, A, c->col, c->alpha); tri(o, B, c->col, c->alpha); } break; }
    case C_TRI: tri(o, c->m, c->col, c->alpha); break; case C_TEXT: text(o, c); break; case C_INV: for (int k = 0; k < FBW * FBH; k++) o[k] ^= 0xFFFFFF; break; } }
}
static void *worker(void *u) {
  for (;;) { pthread_mutex_lock(&mx); while (!job) pthread_cond_wait(&cv, &mx); List *l = job; pthread_mutex_unlock(&mx);
    double t = now_ms(); raster(l, fb[fbi]); gfx_raster_ms = now_ms() - t; plat_present(fb[fbi]); drop(l); pthread_mutex_lock(&tmx); tex_evict(); pthread_mutex_unlock(&tmx);
    pthread_mutex_lock(&mx); fbi ^= 1; job = 0; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mx); }
  return 0;
}
