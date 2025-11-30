#ifndef HW_H
#define HW_H

#include <stdint.h>
#include <stdbool.h>

// Hardware-neutral status flags (digital/bitwise)
enum {
  HWF_ARMED        = 1u << 0,
  HWF_CUE_ON       = 1u << 1,
  HWF_RESULT_READY = 1u << 2,
  HWF_FALSE_START  = 1u << 3
};

typedef struct {
  uint32_t flags;       // bitwise OR of HWF_*
  uint32_t result_ms;   // measured reaction time
} hw_status_t;

typedef struct {
  uint32_t debounce_us;
  uint32_t min_delay_ms;
  uint32_t max_delay_ms;
  uint32_t seed;
} hw_cfg_t;

// Initialize HAL (sim: set RNG; hw: map /dev/mem later)
bool hw_init(const hw_cfg_t *cfg);

// One complete “trial” in blocking style (sim now; hw later)
hw_status_t hw_run_trial(void);

// Optional utility: classify ms into bands (bit logic, used by LEDs later)
uint32_t hw_speed_band(uint32_t ms);

#endif

