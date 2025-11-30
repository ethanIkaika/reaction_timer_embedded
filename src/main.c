#include "config.h"
#include "hw.h"
#include "logic.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Optional FPGA/HPS peripheral layer.
 * If this header/file is present and the code is running on the HPS with sudo,
 * we'll light LEDs and drive the 7-segment HEX displays. If we're on desktop,
 * hwfpga_open() will fail and we silently stay in sim-only mode.
 */
#include "hw_fpga.h"   // make sure your Makefile has: CFLAGS += -Iinclude -Iinclude/peripheral

static void usage(const char *prog) {
  printf("Usage: %s [--trials N] [--debounce_us X] [--seed S] [--min M] [--max K]\n", prog);
}

/* ----------------------------------------------------------------------------
 * Tiny helper that shows one trial result on the board (if available).
 *  - HEX shows the reaction time in ms (e.g., 292)
 *  - LEDs show the band:
 *         FAST -> LED0 on (mask 0x001)
 *         OK   -> LED1 on (mask 0x002)
 *         SLOW -> LED2 on (mask 0x004)
 * If the FPGA layer is not available (desktop), this does nothing.
 * -------------------------------------------------------------------------- */
static void fpga_show_result_if_ready(int32_t result_ms, uint32_t band, int fpga_ok) {
  if (!fpga_ok) return;                // No FPGA map (desktop or not root) -> skip

  // Show the numeric value on HEX (handles negatives & overflow internally)
  hwfpga_hex_write_number(result_ms);

  // Map band to a simple LED pattern.
  // Your logic returns 0x1 (FAST), 0x2 (OK), else SLOW. We'll light a single LED accordingly.
  uint32_t leds = 0;
  if      (band == 0x1) leds = 0x001;  // LED0
  else if (band == 0x2) leds = 0x002;  // LED1
  else                  leds = 0x004;  // LED2

  hwfpga_write_leds(leds);
}

int main(int argc, char **argv) {
  // -----------------------------
  // 1) Parse simple CLI arguments
  // -----------------------------
  uint32_t trials = 3;
  hw_cfg_t cfg = {
    .debounce_us  = DEFAULT_DEBOUNCE_US,  // debounce window for key press (us)
    .min_delay_ms = DEFAULT_MIN_DELAY_MS, // min random delay before cue (ms)
    .max_delay_ms = DEFAULT_MAX_DELAY_MS, // max random delay before cue (ms)
    .seed         = 0                     // 0 -> use time-based seed inside hw layer
  };

  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--trials") && i+1 < argc)        trials = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--debounce_us") && i+1 < argc) cfg.debounce_us = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--seed") && i+1 < argc)     cfg.seed = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--min") && i+1 < argc)      cfg.min_delay_ms = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--max") && i+1 < argc)      cfg.max_delay_ms = (uint32_t)atoi(argv[++i]);
    else { usage(argv[0]); return 1; }
  }
  if (trials > MAX_TRIALS) trials = MAX_TRIALS;

  // Banner with config info (purely cosmetic)
  util_banner();

  // ---------------------------------------------------------
  // 2) Initialize the hardware/sim layer (provided by hw.c)
  //    - On desktop: sets up a simulated key/cue flow.
  //    - On the HPS build: you can later replace this to poll real keys.
  // ---------------------------------------------------------
  if (!hw_init(&cfg)) {
    fprintf(stderr, "Failed to init hardware/sim layer.\n");
    return 1;
  }

  // ---------------------------------------------------------
  // 3) Try to open the optional FPGA peripheral map.
  //    - Succeeds only on the DE10-Standard HPS with `sudo`.
  //    - If it fails, we keep running in sim-only mode.
  // ---------------------------------------------------------
  int fpga_ok = 0;
  if (hwfpga_open()) {
    fpga_ok = 1;
    // Optional: clear LEDs/HEX at start
    hwfpga_write_leds(0);
    hwfpga_hex_write_number(0);
  } else {
    // Not fatal—likely running on desktop or missing root privileges.
    // fprintf(stderr, "(FPGA bridge not available; running in simulation-only mode)\n");
  }

  // ---------------------------------------------------------
  // 4) Run trials and feed results into the logic layer
  //    - hw_run_trial() blocks until a result or false start
  //    - logic_record_trial() updates running stats
  // ---------------------------------------------------------
  session_stats_t stats;
  logic_init(&stats);

  for (uint32_t t = 0; t < trials; ++t) {
    printf("\n== Trial %u/%u ==\n", t+1, trials);
    puts("(Get ready... cursor will pause, then CUE appears)");

    // Runs one reaction trial:
    //  - In sim: waits random delay, shows cue, measures key press with debounce.
    //  - In hardware: you can later swap hw_run_trial() internals to poll real KEYs.
    hw_status_t st = hw_run_trial();

    if (st.flags & HWF_FALSE_START) {
      // Pressed before cue -> record as -1 (you already use this sentinel)
      logic_record_trial(&stats, -1);

      // Show something on the board for feedback (e.g., dashes / LED2)
      fpga_show_result_if_ready(-1, 0x4 /*SLOW*/, fpga_ok);
      puts("False start detected.");
    }
    else if (st.flags & HWF_RESULT_READY) {
      // Valid reaction time in ms
      logic_record_trial(&stats, (int32_t)st.result_ms);

      // Compute your bitwise speed band and print a friendly label
      uint32_t band = hw_speed_band(st.result_ms);
      const char* label = (band==0x1) ? "FAST" : (band==0x2) ? "OK" : "SLOW";
      printf("Band: %s (mask 0x%X)\n", label, band);

      // Also reflect result on the physical board if available
      fpga_show_result_if_ready((int32_t)st.result_ms, band, fpga_ok);
    }
    else {
      // Shouldn't happen in the sim, but keep a guard
      puts("No result—unexpected state in simulation.");
    }
  }

  // ---------------------------------------------------------
  // 5) Print the session summary (min/avg/max, etc.)
  // ---------------------------------------------------------
  logic_print_summary(&stats);

  // ---------------------------------------------------------
  // 6) Cleanup
  // ---------------------------------------------------------
  if (fpga_ok) {
    // Optional end state: turn off LEDs or show best time on HEX
    hwfpga_write_leds(0);
    hwfpga_close();
  }

  puts("\nDone. (Later this same app will drive the FPGA/HPS registers.)");
  return 0;
}
