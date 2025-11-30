#ifndef UTIL_H
#define UTIL_H

#include <stdint.h>
#include <stdbool.h>

uint32_t util_rand_range(uint32_t min_inclusive, uint32_t max_inclusive);
void     util_sleep_ms(uint32_t ms);
uint64_t util_now_ms(void);  // monotonic-ish clock in ms
void     util_banner(void);

#endif
