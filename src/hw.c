#include "hw.h"
#include "util.h"
#include "config.h"
#include "regs.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#if defined(_WIN32)
  #include <windows.h>
#else
  #include <unistd.h>
  #include <fcntl.h>
  #include <sys/mman.h>
#endif

// ---------------- Shared state ----------------
static hw_cfg_t G = {0};

#if defined(HW_BUILD)
// ---------- Real hardware backing (HPS /dev/mem) ----------
static int      g_fd = -1;
static void*    g_virt = NULL;
static size_t   g_span = 0x20000; // generous window; adjust if desired

static inline volatile uint32_t* hw_ptr(uint32_t off) {
  return (volatile uint32_t*)((uint8_t*)g_virt + off);
}

static inline void hw_write(uint32_t off, uint32_t v) {
  *hw_ptr(off) = v;
}

static inline uint32_t hw_read(uint32_t off) {
  return *hw_ptr(off);
}
#endif

// ----------------------------------------------------------
// Init
// ----------------------------------------------------------
bool hw_init(const hw_cfg_t *cfg) {
  G = *cfg;
  if (G.seed == 0) G.seed = 1;

#if defined(SIMULATION)
  srand((unsigned)G.seed);
  return true;

#elif defined(HW_BUILD)
  // Map the reaction IP region under the Lightweight bridge.
  // NOTE: We’ll validate REACT_BASE after we build the FPGA system.
  g_fd = open("/dev/mem", O_RDWR | O_SYNC);
  if (g_fd < 0) { perror("open(/dev/mem)"); return false; }

  g_virt = mmap(NULL, g_span, PROT_READ | PROT_WRITE, MAP_SHARED, g_fd, REACT_BASE);
  if (g_virt == MAP_FAILED) { perror("mmap"); g_virt = NULL; return false; }

  // One-time configuration of registers
  hw_write(REG_SEED,        G.seed | 1u);
  hw_write(REG_DEBOUNCE_US, G.debounce_us);
  hw_write(REG_DELAY_MS,    DEFAULT_MIN_DELAY_MS);  // fallback delay if PRNG disabled

  // Optional quick probe (not mandatory): read STATUS once
  (void)hw_read(REG_STATUS);
  return true;
#else
  // Neither SIMULATION nor HW_BUILD defined — nothing to do.
  return false;
#endif
}

// ----------------------------------------------------------
// Single trial
// ----------------------------------------------------------
hw_status_t hw_run_trial(void) {
  hw_status_t out = {0};

#if defined(SIMULATION)
  out.flags |= HWF_ARMED;
  printf("[SIM] Armed. Waiting for random delay (%u..%u ms)...\n",
         G.min_delay_ms, G.max_delay_ms);

  uint32_t delay = util_rand_range(G.min_delay_ms, G.max_delay_ms);
  util_sleep_ms(delay);

  out.flags |= HWF_CUE_ON;
  puts(">>> CUE! (press Enter) <<<");

  uint64_t t0 = util_now_ms();
  int c; while ((c = getchar()) != '\n' && c != EOF) { /* flush */ }
  uint64_t t1 = util_now_ms();

  // Rare simulated false start
  if (delay < (DEFAULT_MIN_DELAY_MS + 50) && (rand() % 10) == 0) {
    out.flags |= HWF_FALSE_START;
    puts("[SIM] False start detected.");
  } else {
    out.flags |= HWF_RESULT_READY;
    out.result_ms = (uint32_t)(t1 - t0);
    printf("[SIM] Reaction = %u ms\n", out.result_ms);
  }
  return out;

#elif defined(HW_BUILD)
  // Hardware sequence:
  // 1) CTRL: start | enable_prng
  // 2) Poll STATUS for RESULT_READY or FALSE_START
  // 3) Read RESULT_MS
  out.flags |= HWF_ARMED;
  hw_write(REG_SEED, G.seed | 1u); // (refresh allowed)
  hw_write(REG_CTRL, (1u<<0) | (1u<<2)); // start + enable_prng

  // brief user hint via console
  puts("[HW] Trial started. Wait for visual cue on board, then press KEY0...");

  // Simple polling loop
  for (;;) {
    uint32_t st = hw_read(REG_STATUS);

    if (st & (1u<<1)) out.flags |= HWF_CUE_ON; // cue_on (optional)

    if (st & (1u<<3)) {
      out.flags |= HWF_FALSE_START;
      puts("[HW] False start.");
      break;
    }
    if (st & (1u<<2)) {
      out.flags |= HWF_RESULT_READY;
      out.result_ms = hw_read(REG_RESULT_MS);
      printf("[HW] Reaction = %u ms\n", out.result_ms);
      break;
    }
    usleep(1000); // 1 ms poll
  }

  // Clear for next round (CTRL bit1 = clear)
  hw_write(REG_CTRL, (1u<<1) | (1u<<2)); // clear + keep PRNG enabled
  return out;

#else
  // No build mode
  return out;
#endif
}

// ----------------------------------------------------------
// Speed band (bit-logic example)
// ----------------------------------------------------------
uint32_t hw_speed_band(uint32_t ms) {
  if (ms <= FAST_MS) return 0x1u;
  if (ms <= OK_MS)   return 0x2u;
  return 0x4u;
}
