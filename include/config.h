#ifndef CONFIG_H
#define CONFIG_H

// Tunables shared by sim & hardware builds
#define DEFAULT_DEBOUNCE_US   10000U   // 10 ms
#define DEFAULT_MIN_DELAY_MS  1000U
#define DEFAULT_MAX_DELAY_MS  3000U
#define MAX_TRIALS            10

// A small “grade band” mapping (bitwise flags to LED masks later)
#define FAST_MS               200U
#define OK_MS                 300U

#endif
