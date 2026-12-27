// Onion OS: hands over to its Game Switcher. Formats follow Onion's src/common/system/{state,screenshot}.h and runtime.sh
#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#define SD "/mnt/SDCARD"
int onion_has_switcher(void) { return !access(SD "/.tmp_update/bin/gameSwitcher", X_OK); }
// FNV1A_Pippip_Yurii: names the switcher's picture after the rom path (longer than 8 characters here)
static uint32_t name_hash(const char *s, size_t n) {
  uint64_t h = 14695981039346656037ULL, a; size_t c = ((n - 1) >> 4) + 1, nd = n - (c << 3);
  for (; c--; s += 8) { memcpy(&a, s, 8); h = (h ^ a) * 591798841u; memcpy(&a, s + nd, 8); h = (h ^ a) * 591798841u; }
  uint32_t r = (uint32_t)(h ^ (h >> 32)); return r ^ (r >> 16);
}
static uint32_t crct[256];
static void be(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void chunk(FILE *f, const char *t, const uint8_t *d, uint32_t n) {
  uint8_t b[4]; be(b, n); fwrite(b, 1, 4, f); fwrite(t, 1, 4, f); if (n) fwrite(d, 1, n, f); uint32_t c = ~0u;
  for (int i = 0; i < 4; i++) c = crct[(c ^ (uint8_t)t[i]) & 255] ^ (c >> 8); for (uint32_t i = 0; i < n; i++) c = crct[(c ^ d[i]) & 255] ^ (c >> 8);
  be(b, ~c); fwrite(b, 1, 4, f);
}
static int png(const char *path, const uint32_t *px, int w, int h) { // uncompressed RGB: quick to write, 900 KB
  for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crct[i] = c; }
  uint32_t row = 1 + w * 3, A = 1, B = 0; uint8_t *z = malloc(2 + h * (5 + row) + 4), *p = z; if (!z) return 0; *p++ = 0x78; *p++ = 1;
  for (int y = 0; y < h; y++) { *p++ = y == h - 1; *p++ = row; *p++ = row >> 8; *p++ = ~row; *p++ = ~row >> 8; uint8_t *r = p; *p++ = 0;
    for (int x = 0; x < w; x++) { uint32_t c = *px++; *p++ = c >> 16; *p++ = c >> 8; *p++ = c; } for (; r < p; r++) { A = (A + *r) % 65521; B = (B + A) % 65521; } }
  be(p, B << 16 | A); p += 4; FILE *f = fopen(path, "wb"); if (!f) { free(z); return 0; }
  uint8_t i[13] = {0}; be(i, w); be(i + 4, h); i[8] = 8; i[9] = 2; fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); chunk(f, "IHDR", i, 13); chunk(f, "IDAT", z, p - z); chunk(f, "IEND", 0, 0);
  int ok = !fflush(f) && !fsync(fileno(f)); fclose(f); free(z); return ok;
}
void onion_switcher(const uint32_t *px, int w, int h) { // called while quitting: Onion opens the switcher once this program ends
  FILE *f = fopen(SD "/Roms/recentlist-hidden.json", "r"); if (!f) f = fopen(SD "/Roms/recentlist.json", "r"); char l[4096], *s = 0, *e = 0;
  while (f && fgets(l, sizeof l, f)) if (strstr(l, "/PokeRogue.port\"") && (s = strstr(l, "\"rompath\":\"")) && (e = strchr(s += 11, '"'))) break; else s = 0;
  if (f) fclose(f);
  if (s && e) { char *c = memchr(s, ':', e - s); if (c) s = c + 1; char p[256]; mkdir(SD "/Saves/CurrentProfile/romScreens", 0755); snprintf(p, sizeof p, SD "/Saves/CurrentProfile/romScreens/%u.png", name_hash(s, e - s)); if (px && !png(p, px, w, h)) printf("no switcher picture: %s\n", p); }
  else puts("not in the recent games list");
  if ((f = fopen(SD "/.tmp_update/.runGameSwitcher", "w"))) { fsync(fileno(f)); fclose(f); puts("opening the Game Switcher"); }
}
