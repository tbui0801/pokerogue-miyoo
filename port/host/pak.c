#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
static int fd = -1; static const PakEnt *ent; static uint32_t cnt;
int pak_open(const char *p) {
  fd = open(p, O_RDONLY | O_CLOEXEC); if (fd < 0) return 0; uint32_t h[4]; if (pread(fd, h, 16, 0) != 16 || memcmp(h, "PKR1", 4)) return 0;
  cnt = h[1]; char *m = mmap(0, 16 + cnt * 24, PROT_READ, MAP_SHARED, fd, 0); if (m == MAP_FAILED) return 0; ent = (const PakEnt *)(m + 16); return 1;
}
const PakEnt *pak_find(const char *s) {
  uint64_t h = 0xcbf29ce484222325ull; if (!strncmp(s, "./", 2)) s += 2; while (*s == '/') s++;
  for (; *s && *s != '?'; s++) { if (*s == '/' && s[1] == '/') continue; h = (h ^ (uint8_t)*s) * 0x100000001b3ull; }
  uint32_t a = 0, b = cnt; while (a < b) { uint32_t m = (a + b) / 2; if (ent[m].hash < h) a = m + 1; else b = m; }
  return a < cnt && ent[a].hash == h ? &ent[a] : 0;
}
int pak_read(const PakEnt *e, uint32_t at, void *d, uint32_t n) { return pread(fd, d, n, (off_t)e->off + at) == (ssize_t)n; }
int lz4_dec(const uint8_t *s, int sn, uint8_t *d, int dn) {
  const uint8_t *se = s + sn; uint8_t *o = d, *oe = d + dn;
  while (s < se) {
    int t = *s++, l = t >> 4, b; if (l == 15) do { if (s >= se) return -1; l += b = *s++; } while (b == 255);
    if (l > se - s || l > oe - o) return -1; memcpy(o, s, l); o += l; s += l; if (s >= se) break;
    if (se - s < 2) return -1; int f = s[0] | s[1] << 8; s += 2; if (!f || f > o - d) return -1;
    l = (t & 15) + 4; if (l == 19) do { if (s >= se) return -1; l += b = *s++; } while (b == 255);
    if (l > oe - o) return -1; const uint8_t *r = o - f; if (f >= l) { memcpy(o, r, l); o += l; } else while (l--) *o++ = *r++;
  }
  return o - d;
}
uint8_t *pak_load(const PakEnt *e) {
  uint8_t *o = malloc(e->rsize + 1); if (!o) return 0; o[e->rsize] = 0;
  if (e->type != 1 && e->type != 3) { if (!pak_read(e, 0, o, e->rsize)) { free(o); return 0; } return o; }
  uint8_t *z = malloc(e->csize); if (!z || !pak_read(e, 0, z, e->csize) || lz4_dec(z, e->csize, o, e->rsize) != (int)e->rsize) { free(z); free(o); return 0; }
  free(z); return o;
}
