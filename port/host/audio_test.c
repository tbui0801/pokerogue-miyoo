// audio_test <pak> <track> <loop point>: plays the last seconds, loops, and compares what follows with a straight decode from the loop point
#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>
static int fill(int h, int16_t *o, int n) { int g = 0; while (g < n) { int16_t b[512]; usleep(300); aud_mix(b, 256); for (int i = 0; i < 512 && g < n; i++) o[g++] = b[i]; } return g; }
int main(int c, char **v) {
  if (!pak_open(v[1])) return 1; const char *t = v[2]; float at = atof(v[3]), len = aud_len(t); printf("%s: %.2f s\n", t, len); int N = 44100 * 4 * 2, h = aud_play(t, 1, 1, 0, 1), n = 0, bad = 0; if (!h) return puts("no voice"), 1; int16_t *a = malloc(N * 2), *r = malloc(N * 2), b[1024];
  double e = 0; long tot = 0; while (aud_state(h)) { usleep(250); aud_mix(b, 512); for (int i = 0; i < 1024; i++) e += b[i] * (double)b[i]; tot += 1024; if (++n > 200000) return puts("never ends"), 1; } printf("played %.2f s before the end was seen, rms %.0f\n", tot / 88200., sqrt(e / tot));
  aud_loop(h, at); fill(h, a, N); printf("position after loop %.2f\n", aud_pos(h)); aud_stop(h); h = aud_play(t, 1, 1, at, 1); usleep(400000); fill(h, r, N); // find r inside a: the ring's tail comes first
  double best = -1; int bo = 0; for (int o = 0; o < 40000 * 2; o += 2) { double s = 0, x = 0, y = 0; for (int i = 20000; i < 28000; i += 3) { double p = a[(o + i)], q = r[i]; s += p * q; x += p * p; y += q * q; } s /= sqrt(x * y) + 1; if (s > best) best = s, bo = o; }
  int step = 0; for (int i = 2; i < bo + 4000; i++) { int d = abs(a[i] - a[i - 2]); if (d > step) step = d; } int run = 0, gap = 0; for (int i = 0; i < N; i++) { run = a[i] == 0 ? run + 1 : 0; if (run > gap) gap = run; }
  printf("loop joins after %.3f s of tail, match %.4f, longest silence %.1f ms, largest step %d\n", bo / 88200., best, gap / 88.2, step); return !(best > .98); }
