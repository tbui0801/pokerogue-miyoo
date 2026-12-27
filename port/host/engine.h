#pragma once
#include <stdint.h>
#include <stddef.h>
#define FBW 640
#define FBH 360
// --- pak.c
typedef struct { uint64_t hash; uint32_t off, csize, rsize, type; } PakEnt;
int pak_open(const char *path);
const PakEnt *pak_find(const char *name);           // "images/x.png"; query strings and "./" are stripped
int pak_read(const PakEnt *e, uint32_t at, void *dst, uint32_t n);
uint8_t *pak_load(const PakEnt *e);                 // malloc'd, decompressed (types 1, 3), NUL-terminated
int lz4_dec(const uint8_t *s, int sn, uint8_t *d, int dn);
// --- gfx.c: drawing is recorded by the JS thread and rasterised on the render thread
typedef struct Tex Tex; typedef struct Txt Txt;
Tex *tex_open(const char *name);                    // header only; pixels are loaded when first drawn
Tex *tex_blank(int w, int h);                       // RGBA texture made by the game
void tex_size(Tex *t, int *w, int *h);
void tex_free(Tex *t);
void tex_get(Tex *t, int x, int y, int w, int h, uint8_t *rgba);
void tex_put(Tex *t, int x, int y, int w, int h, const uint8_t *rgba);
typedef struct { float day[3], terrain[3]; } Env;
typedef struct {                                    // palette effects, see fx_lut()
  uint8_t on, fill, timeTint, tera; uint32_t tint; float tone[4], teraColor[3], terrainRatio, teraTime;
  uint8_t nvar, nfus; uint32_t varFrom[32], varTo[32], fusFrom[32], fusTo[32];
} Fx;
void gfx_begin(uint32_t clear);
void gfx_env(const Env *e);
void gfx_clip(int x, int y, int w, int h);          // screen pixels; w<0: none
void gfx_quad(Tex *t, const float src[4], const float m[6], float alpha, int blend, const Fx *fx, int fxid);
void gfx_mask(Tex *t, const float src[4], const float m[6]); // following quads only draw where this one is opaque; t=0: off
void gfx_rect(const float r[4], const float m[6], uint32_t rgb, float alpha, int blend);
void gfx_tri(const float p[6], uint32_t rgb, float alpha);
void gfx_text(Txt *t, const float m[6], float alpha, uint32_t tint);
void gfx_invert(void);
int gfx_end(void);                                  // hands the frame over; 0 when nothing changed
void gfx_wait(void);
int onion_has_switcher(void);
void onion_switcher(const uint32_t *px, int w, int h);
uint32_t *gfx_front(void);
extern int gfx_tex_budget; extern size_t gfx_tex_bytes; extern float gfx_raster_ms;
// text
int font_load(const char *pakname);
float font_measure(int f, float px, const char *s, int n);
void font_bbox(int f, float px, const char *s, float *asc, float *desc);
typedef struct { float x, y; uint32_t color, shadow; float sx, sy, stroke; uint32_t strokeColor; int off, len; } Run;
Txt *txt_new(int font, float px, const char *s, int slen, const Run *r, int nr);
void txt_free(Txt *t);
// --- audio.c
void aud_init(int rate); void aud_mix(int16_t *out, int frames);
int aud_play(const char *name, float vol, int loop, float seek, float rate); // handle or 0
void aud_stop(int h); void aud_pause(int h, int p); void aud_vol(int h, float v); void aud_rate(int h, float r);
int aud_state(int h);                               // 0 finished, 1 playing
float aud_pos(int h); float aud_len(const char *name);
void aud_loop(int h, float at);
// --- platform
int plat_init(void); void plat_present(const uint32_t *fb); int plat_poll(int *key, int *down); void plat_quit(void);
double now_ms(void);
