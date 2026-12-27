// Mixer: ADPCM effects and cries decoded as they play; music streamed from the pak by its own thread.
#include "engine.h"
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3.h"
#define NV 20
#define RN 16384                                     // music ring: 0.37 s of stereo frames
#define TABSTEP 32                                   // one file offset kept per 32 mp3 frames (0.84 s)
typedef struct {
  const PakEnt *e; uint32_t start, off; uint8_t buf[16384]; int bl, bp; mp3dec_t dec; int16_t ring[RN * 2]; unsigned rd, wr;
  int eof, skip; uint32_t frame; uint32_t *tab; int ntab, captab; double segT, segT0; unsigned segW; // time at ring position segW, and before it
} Mus;
typedef struct { int gen, kind, paused, loop; float vol, cur, rate; uint8_t *d; uint32_t n, i; int pred, ix; float sr, fr; int s0, s1, end; Mus *m; } Voice;
static Voice V[NV]; static int gen, outrate = 44100; static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER, dmx = PTHREAD_MUTEX_INITIALIZER; static pthread_t th; static int thOn;
static const int16_t ST[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static int adnext(Voice *v) {
  if (v->i >= v->n) { v->end = 1; return 0; } int c = v->d[8 + (v->i >> 1)] >> (v->i & 1 ? 4 : 0) & 15; v->i++; int st = ST[v->ix], x = st >> 3; if (c & 4) x += st; if (c & 2) x += st >> 1; if (c & 1) x += st >> 2;
  v->pred += c & 8 ? -x : x; if (v->pred > 32767) v->pred = 32767; if (v->pred < -32768) v->pred = -32768; v->ix += IX[c & 7]; if (v->ix < 0) v->ix = 0; if (v->ix > 88) v->ix = 88; return v->pred;
}
// ---- music
static void mseek(Mus *m, double t) { // dmx held, or m not shared yet. Exact for any part already played; before that, by walking the frames
  uint32_t want = t > 0 ? (uint32_t)(t * 44100 / 1152) : 0, k = want / TABSTEP; if ((int)k >= m->ntab) k = m->ntab ? m->ntab - 1 : 0;
  m->frame = k * TABSTEP; m->off = m->ntab ? m->tab[k] : m->start; m->skip = want - m->frame; m->bl = m->bp = 0; mp3dec_init(&m->dec);
  m->segT0 += (double)(m->wr - m->segW) / 44100; m->segT = t; m->segW = m->wr; __atomic_store_n(&m->eof, 0, __ATOMIC_RELEASE);
}
static int mdecode(Mus *m) { // one frame into the ring; 0: nothing to do
  if (m->eof || RN - (m->wr - __atomic_load_n(&m->rd, __ATOMIC_ACQUIRE)) < 1152) return 0;
  if (m->bl - m->bp < 4096) { memmove(m->buf, m->buf + m->bp, m->bl - m->bp); m->bl -= m->bp; m->bp = 0; uint32_t n = sizeof m->buf - m->bl, left = m->off < m->e->csize ? m->e->csize - m->off : 0; if (n > left) n = left; if (n && pak_read(m->e, m->off, m->buf + m->bl, n)) { m->bl += n; m->off += n; } }
  int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME]; mp3dec_frame_info_t fi; uint32_t at = m->off - (m->bl - m->bp);
  int quiet = m->skip > 2, n = mp3dec_decode_frame(&m->dec, m->buf + m->bp, m->bl - m->bp, quiet ? 0 : pcm, &fi); if (!fi.frame_bytes) { m->eof = 1; return 0; } m->bp += fi.frame_bytes; if (!n) return 1;
  if (m->frame % TABSTEP == 0 && (int)(m->frame / TABSTEP) == m->ntab) { if (m->ntab == m->captab) m->tab = realloc(m->tab, (m->captab += 256) * 4); m->tab[m->ntab++] = at + fi.frame_offset; }
  m->frame++; if (m->skip > 0) { m->skip--; return 1; }
  for (int i = 0; i < n; i++) { unsigned w = (m->wr + i) & (RN - 1); m->ring[w * 2] = pcm[i * fi.channels]; m->ring[w * 2 + 1] = pcm[i * fi.channels + fi.channels - 1]; } __atomic_store_n(&m->wr, m->wr + n, __ATOMIC_RELEASE); return 1;
}
static void *music(void *a) { for (;;) { int any = 0; for (int i = 0; i < NV; i++) { pthread_mutex_lock(&dmx); if (V[i].kind == 2) any |= mdecode(V[i].m); pthread_mutex_unlock(&dmx); } if (!any) usleep(15000); } return 0; }
void aud_init(int r) { outrate = r; }
// ---- voices. Lock order: dmx, then mx
static Voice *get(int h) { Voice *v = &V[h & 31]; return h && (h & 31) < NV && v->kind && v->gen == h >> 5 ? v : 0; }
static void drop(Voice *v) { if (v->kind == 1) free(v->d); if (v->kind == 2) { free(v->m->tab); free(v->m); } v->kind = 0; v->d = 0; v->m = 0; }
int aud_play(const char *name, float vol, int loop, float seek, float rate) {
  const PakEnt *e = pak_find(name); if (!e) return 0; Voice n = {.kind = e->type == 4 ? 1 : 2, .loop = loop, .vol = vol, .cur = vol, .rate = rate};
  if (n.kind == 1) { n.d = malloc(e->rsize > e->csize ? e->rsize : e->csize); if (!n.d || !pak_read(e, 0, n.d, e->csize)) { free(n.d); return 0; } n.n = ((uint32_t *)n.d)[0]; if (n.n > (e->csize - 8) * 2) n.n = (e->csize - 8) * 2; n.sr = ((uint32_t *)n.d)[1]; uint32_t to = seek > 0 ? seek * n.sr : 0; while (n.i < to && !n.end) adnext(&n); n.s0 = adnext(&n); n.s1 = adnext(&n); }
  else { n.m = calloc(1, sizeof(Mus)); if (!n.m) return 0; uint8_t h[10]; n.m->e = e; if (pak_read(e, 0, h, 10) && !memcmp(h, "ID3", 3)) n.m->start = 10 + (h[6] << 21 | h[7] << 14 | h[8] << 7 | h[9]); mseek(n.m, seek); if (!thOn) { thOn = 1; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_create(&th, &a, music, 0); } }
  pthread_mutex_lock(&dmx); pthread_mutex_lock(&mx); int s = -1; for (int i = 0; i < NV; i++) if (!V[i].kind) { s = i; break; } if (s < 0) for (int i = 0; i < NV; i++) if (V[i].kind == 1 && (s < 0 || V[i].gen < V[s].gen)) s = i;
  int r = 0; if (s >= 0) { drop(&V[s]); n.gen = ++gen; V[s] = n; r = n.gen << 5 | s; } else drop(&n); pthread_mutex_unlock(&mx); pthread_mutex_unlock(&dmx); return r;
}
#define WITH(h, body) pthread_mutex_lock(&dmx); pthread_mutex_lock(&mx); Voice *v = get(h); if (v) { body; } pthread_mutex_unlock(&mx); pthread_mutex_unlock(&dmx)
void aud_stop(int h) { WITH(h, drop(v)); } void aud_pause(int h, int p) { WITH(h, v->paused = p); } void aud_vol(int h, float x) { WITH(h, v->vol = x); } void aud_rate(int h, float r) { WITH(h, v->rate = r); }
// a looping voice reports "finished" once its source has run out, while the ring still plays: aud_loop then carries on without a gap
int aud_state(int h) { int r = 0; WITH(h, if (v->kind == 1) r = !v->end; else { int e = __atomic_load_n(&v->m->eof, __ATOMIC_ACQUIRE); r = !(e && (v->loop || v->m->rd == v->m->wr)); }); return r; }
void aud_loop(int h, float at) { WITH(h, if (v->kind == 2) mseek(v->m, at); else { v->i = v->pred = v->ix = v->end = 0; }); }
float aud_pos(int h) { float r = 0; WITH(h, if (v->kind == 1) r = v->i / v->sr; else { Mus *m = v->m; int d = (int)(m->rd - m->segW); r = d >= 0 ? m->segT + d / 44100. : 0; }); return r; }
float aud_len(const char *name) {
  const PakEnt *e = pak_find(name); if (!e) return 0; uint8_t h[256]; if (!pak_read(e, 0, h, 12)) return 0; if (e->type == 4) return *(uint32_t *)h / (float)((uint32_t *)h)[1];
  uint32_t s = 0; if (!memcmp(h, "ID3", 3)) s = 10 + (h[6] << 21 | h[7] << 14 | h[8] << 7 | h[9]); if (s + 256 > e->csize || !pak_read(e, s, h, 256)) return 0; for (int i = 4; i < 60; i++) if ((!memcmp(h + i, "Xing", 4) || !memcmp(h + i, "Info", 4)) && h[i + 7] & 1) return (h[i + 8] << 24 | h[i + 9] << 16 | h[i + 10] << 8 | h[i + 11]) * 1152 / 44100.f; return (e->csize - s) / 16000.f;
}
void aud_mix(int16_t *out, int n) {
  static int acc[4096 * 2]; if (n > 4096) n = 4096; memset(acc, 0, n * 8); pthread_mutex_lock(&mx);
  for (int k = 0; k < NV; k++) { Voice *v = &V[k]; if (!v->kind || v->paused) continue; float dv = (v->vol - v->cur) / n; // volume glides over the block: no clicks
    if (v->kind == 1) { float st = v->sr * v->rate / outrate; for (int i = 0; i < n && !v->end; i++) { v->cur += dv; int s = (int)((v->s0 + (v->s1 - v->s0) * v->fr) * v->cur); acc[i * 2] += s; acc[i * 2 + 1] += s; v->fr += st; while (v->fr >= 1) { v->fr -= 1; v->s0 = v->s1; v->s1 = adnext(v); } } }
    else { Mus *m = v->m; unsigned av = __atomic_load_n(&m->wr, __ATOMIC_ACQUIRE) - m->rd; int c = av < (unsigned)n ? (int)av : n, g; for (int i = 0; i < c; i++) { v->cur += dv; g = (int)(v->cur * 4096); unsigned r = (m->rd + i) & (RN - 1); acc[i * 2] += m->ring[r * 2] * g >> 12; acc[i * 2 + 1] += m->ring[r * 2 + 1] * g >> 12; } __atomic_store_n(&m->rd, m->rd + c, __ATOMIC_RELEASE); }
    v->cur = v->vol; }
  pthread_mutex_unlock(&mx); for (int i = 0; i < n * 2; i++) { int s = acc[i]; out[i] = s > 32767 ? 32767 : s < -32768 ? -32768 : s; }
}
