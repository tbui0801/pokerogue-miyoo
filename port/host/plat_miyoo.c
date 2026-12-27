// Miyoo Mini family: SDL 1.2 for the panel (mounted upside down), buttons and OSS sound.
#include "engine.h"
#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <execinfo.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <arm_neon.h>
static SDL_Surface *scr; static int rot = 1, ox, oy; static volatile sig_atomic_t term; static double menuAt; static int menuUsed, evfd = -1;
static void crash(int n) { void *b[40]; int k = backtrace(b, 40); if (write(2, "CRASH\n", 6)) {} backtrace_symbols_fd(b, k, 2); _exit(99); }
static void onterm(int n) { term = 1; }
static void audio(void *u, Uint8 *o, int n) { aud_mix((int16_t *)o, n / 4); }
int plat_init(void) {
  evfd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  signal(SIGSEGV, crash); signal(SIGBUS, crash); signal(SIGABRT, crash); signal(SIGTERM, onterm); signal(SIGINT, onterm); void *b[2]; backtrace(b, 2); const char *e = getenv("PKR_ROTATE"); if (e) rot = atoi(e);
  if (SDL_Init(SDL_INIT_VIDEO)) { printf("SDL_Init: %s\n", SDL_GetError()); return 0; } int w = 640, h = 480, fd = open("/dev/fb0", O_RDONLY); struct fb_var_screeninfo v; if (fd >= 0) { if (!ioctl(fd, FBIOGET_VSCREENINFO, &v) && v.xres >= 640 && v.xres <= 2048 && v.yres >= 480 && v.yres <= 2048) w = v.xres, h = v.yres; close(fd); }
  scr = SDL_SetVideoMode(w, h, 32, SDL_HWSURFACE | SDL_DOUBLEBUF); if (!scr) scr = SDL_SetVideoMode(640, 480, 32, SDL_HWSURFACE | SDL_DOUBLEBUF); if (!scr) { printf("SDL_SetVideoMode: %s\n", SDL_GetError()); return 0; }
  printf("panel %dx%d, %d bpp, R%d G%d B%d, pitch %d, flags %x\n", scr->w, scr->h, scr->format->BitsPerPixel, scr->format->Rshift, scr->format->Gshift, scr->format->Bshift, scr->pitch, (unsigned)scr->flags); ox = (scr->w - FBW) / 2; oy = (scr->h - FBH) / 2;
  SDL_ShowCursor(0); for (int i = 0; i < 3; i++) { SDL_FillRect(scr, 0, SDL_MapRGB(scr->format, 0, 0, 0)); SDL_Flip(scr); }
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { SDL_AudioSpec a = {.freq = 44100, .format = AUDIO_S16SYS, .channels = 2, .samples = 2048, .callback = audio}, g; if (SDL_OpenAudio(&a, &g)) printf("SDL_OpenAudio: %s\n", SDL_GetError()); else { printf("sound %d Hz, %d ch, %d samples\n", g.freq, g.channels, g.samples); aud_init(g.freq); SDL_PauseAudio(0); } } else printf("no sound: %s\n", SDL_GetError());
  return 1;
}
void plat_present(const uint32_t *fb) { // drawing thread
  if (SDL_MUSTLOCK(scr)) SDL_LockSurface(scr); uint32x4_t al = vdupq_n_u32(0xFF000000u);
  for (int y = 0; y < FBH; y++) { const uint32_t *s = fb + y * FBW; int py = oy + y; uint32_t *d = (uint32_t *)((uint8_t *)scr->pixels + (rot ? scr->h - 1 - py : py) * scr->pitch) + (rot ? scr->w - ox - FBW : ox);
    if (rot) for (int x = 0; x < FBW; x += 8) { __builtin_prefetch(s + x + 32); uint32x4_t a = vrev64q_u32(vld1q_u32(s + x)), b = vrev64q_u32(vld1q_u32(s + x + 4)); a = vorrq_u32(vextq_u32(a, a, 2), al); b = vorrq_u32(vextq_u32(b, b, 2), al); vst1q_u32(d + FBW - 4 - x, a); vst1q_u32(d + FBW - 8 - x, b); }
    else for (int x = 0; x < FBW; x += 4) vst1q_u32(d + x, vorrq_u32(vld1q_u32(s + x), al)); }
  if (SDL_MUSTLOCK(scr)) SDL_UnlockSurface(scr); SDL_Flip(scr);
}
// button (SDL key) -> the game's own keyboard default for what that button does on a gamepad
static const short MAP[][2] = {{SDLK_UP, 38}, {SDLK_DOWN, 40}, {SDLK_LEFT, 37}, {SDLK_RIGHT, 39}, {SDLK_SPACE, 32 /* A: action */}, {SDLK_LCTRL, 8 /* B: cancel */}, {SDLK_LSHIFT, 86 /* X: tera */}, {SDLK_LALT, 78 /* Y: nature */}, {SDLK_RETURN, 27 /* Start: menu */}, {SDLK_RCTRL, 67 /* Select: stats */}, {SDLK_e, 70 /* L1: form */}, {SDLK_t, 82 /* R1: shiny */}, {SDLK_TAB, 71 /* L2: gender */}, {SDLK_BACKSPACE, 69 /* R2: ability */}};
// MENU+volume (brightness) and MENU+POWER (screenshot) belong to Onion and SDL does not report them: see them here, so they are not taken for a tap
static void combos(void) { struct input_event v; while (evfd >= 0 && read(evfd, &v, sizeof v) == sizeof v) if (v.type == EV_KEY && v.value && v.code != KEY_ESC && menuAt) menuUsed = 1; }
int plat_poll(int *key, int *down) { // MENU tapped: Game Switcher. MENU held for a second: quit. MENU+R1/L1: game speed. MENU+Start: submit
  SDL_Event e; combos(); if (term) { term = 0; *key = -1; return 1; } if (menuAt && !menuUsed && now_ms() - menuAt > 1000) { menuAt = 0; *key = -1; return 1; }
  while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) { *key = -1; return 1; } if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue; int k = e.key.keysym.sym, d = e.type == SDL_KEYDOWN;
    if (k == SDLK_ESCAPE) { if (d) { menuAt = now_ms(); menuUsed = 0; continue; } combos(); int tap = menuAt && !menuUsed && now_ms() - menuAt < 600; menuAt = 0; if (tap && onion_has_switcher()) { *key = -2; return 1; } continue; }
    if (d && menuAt) menuUsed = 1;
    static int alt[3]; int c = k == SDLK_t ? 33 : k == SDLK_e ? 34 : k == SDLK_RETURN ? 13 : 0, i = k == SDLK_t ? 0 : k == SDLK_e ? 1 : 2; if (c && ((d && menuAt) || (!d && alt[i]))) { alt[i] = d; menuUsed = 1; *key = c; *down = d; return 1; }
    for (unsigned j = 0; j < sizeof MAP / sizeof *MAP; j++) if (MAP[j][0] == k) { *key = MAP[j][1]; *down = d; return 1; } }
  return 0;
}
void plat_quit(void) { SDL_CloseAudio(); SDL_Quit(); }
