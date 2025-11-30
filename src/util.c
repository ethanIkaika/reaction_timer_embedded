// Enable POSIX features for nanosleep() and clock_gettime()
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "util.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>

uint32_t util_rand_range(uint32_t a, uint32_t b) {
  if (b < a) { uint32_t t = a; a = b; b = t; }
  uint64_t span = (uint64_t)b - (uint64_t)a + 1u;
  return (uint32_t)(a + (rand() % span));
}

void util_sleep_ms(uint32_t ms) {
#if defined(_WIN32)
  Sleep(ms);
#else
  struct timespec ts;
  ts.tv_sec = ms / 1000u;
  ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
  nanosleep(&ts, NULL);
#endif
}

uint64_t util_now_ms(void) {
#if defined(_WIN32)
  return (uint64_t)clock() * 1000ull / CLOCKS_PER_SEC;
#else
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
#endif
}

void util_banner(void) {
  puts("== Reaction Timer (Simulation Mode) ==");
  puts("Press Enter when you see the CUE message...");
  puts("----------------------------------------");
}
