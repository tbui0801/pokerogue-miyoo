#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
static void crash(int n) { void *b[40]; int k = backtrace(b, 40); char t[] = "CRASH\n"; write(1, t, 6); backtrace_symbols_fd(b, k, 1); _exit(99); }
__attribute__((constructor)) static void crash_init(void) { static char st[65536]; stack_t a = {.ss_sp = st, .ss_size = sizeof st}; sigaltstack(&a, 0); struct sigaction s = {.sa_handler = crash, .sa_flags = SA_ONSTACK}; sigaction(SIGSEGV, &s, 0); sigaction(SIGABRT, &s, 0); sigaction(SIGBUS, &s, 0); void *b[2]; backtrace(b, 2); }
// Headless platform: input comes from the test script in JS (N.shot saves pictures through PKR_SHOT)
#include "engine.h"
#include <stdio.h>
int plat_init(void) { return 1; } void plat_present(const uint32_t *f) {} int plat_poll(int *k, int *d) { int16_t b[1470 * 2]; aud_mix(b, 1470); return 0; } /* the mixer keeps up with virtual time */ void plat_quit(void) {}
