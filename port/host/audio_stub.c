#include "engine.h"
void aud_init(int r) {} void aud_mix(int16_t *o, int n) {} int aud_play(const char *n, float v, int l, float s, float r) { return 0; } void aud_stop(int h) {} void aud_pause(int h, int p) {} void aud_vol(int h, float v) {} void aud_rate(int h, float r) {} int aud_state(int h) { return 0; } float aud_pos(int h) { return 0; }
float aud_len(const char *n) { return 1; } void aud_loop(int h, float a) {}
