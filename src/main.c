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
#include "hw_fpga.h"   // Make sure Makefile has: -Iinclude -Iinclude/peripheral -Ilib

static void usage(const char *prog) {
  printf("Usage: %s [--trials N] [--debounce_us X] [--seed S] [--min M] [--max K]\n", prog);
}

/* ----------------------------------------------------------------------------
 * Helper that shows one trial result on the board (if available).
 *  - HEX0..HEX5 show the reaction time in ms (0..999999) via JP1 → GPIO → bcd_7segment
 *  - LEDs show the band:
 *         FAST -> LED0 (mask 0x001)
 *         OK   -> LED1 (mask 0x002)
 *         SLOW -> LED2 (mask 0x004)
 * If the FPGA layer is not available (desktop), this does nothing.
 * -------------------------------------------------------------------------- */
static void fpga_show_result_if_ready(int32_t result_ms, uint32_t band, int fpga_ok) {
  if (!fpga_ok) return;                // No FPGA map (desktop or not root) -> skip

  // Show the numeric value on 7-seg via JP1 BCD writer.
  // This will clamp to 0..999999 internally.
  if (result_ms >= 0) {
    hwfpga_write_bcd_gpio((uint32_t)result_ms);
  } else {
    // For false starts, just clear or show 0.
    hwfpga_write_bcd_gpio(0);
  }

  // Map band to a simple LED pattern.
  uint32_t leds = 0;
  if      (band == 0x1) leds = 0x001;  // FAST -> LED0
  else if (band == 0x2) leds = 0x002;  // OK   -> LED1
  else                  leds = 0x004;  // SLOW or false start -> LED2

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
    .seed         = 0                     // 0 -> use default seeding inside hw layer
  };

  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--trials") && i+1 < argc)            trials = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--debounce_us") && i+1 < argc)  cfg.debounce_us = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--seed") && i+1 < argc)         cfg.seed = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--min") && i+1 < argc)          cfg.min_delay_ms = (uint32_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--max") && i+1 < argc)          cfg.max_delay_ms = (uint32_t)atoi(argv[++i]);
    else { usage(argv[0]); return 1; }
  }
  if (trials > MAX_TRIALS) trials = MAX_TRIALS;

  // Cosmetic banner
  util_banner();

  // ---------------------------------------------------------
  // 2) Initialize the hardware/sim layer (provided by hw.c)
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
    // Clear LEDs / HEX at start
    hwfpga_write_leds(0);
    hwfpga_write_bcd_gpio(0);
  } else {
    // Not fatal—likely running on desktop or missing root privileges.
    // fprintf(stderr, "(FPGA bridge not available; running in simulation-only mode)\n");
  }

  // ---------------------------------------------------------
  // 4) Run trials and feed results into the logic layer
  // ---------------------------------------------------------
  session_stats_t stats;
  logic_init(&stats);

  for (uint32_t t = 0; t < trials; ++t) {
    printf("\n== Trial %u/%u ==\n", t+1, trials);
    puts("(Get ready... cursor will pause, then CUE appears)");

    hw_status_t st = hw_run_trial();

    if (st.flags & HWF_FALSE_START) {
      // Record as -1 in stats
      logic_record_trial(&stats, -1);

      // Show "false start" visually: LED2 on, HEX cleared
      fpga_show_result_if_ready(-1, 0x4 /*SLOW bucket*/, fpga_ok);
      puts("False start detected.");
    }
    else if (st.flags & HWF_RESULT_READY) {
      logic_record_trial(&stats, (int32_t)st.result_ms);

      // Compute speed band and label
      uint32_t band = hw_speed_band(st.result_ms);
      const char* label = (band==0x1) ? "FAST" : (band==0x2) ? "OK" : "SLOW";
      printf("Band: %s (mask 0x%X)\n", label, band);

      // Show result & band on board
      fpga_show_result_if_ready((int32_t)st.result_ms, band, fpga_ok);
    }
    else {
      puts("No result—unexpected state in simulation.");
    }
  }

  // ---------------------------------------------------------
  // 5) After last trial: use physical keys to decide
  //    On hardware:
  //      KEY3 -> show summary
  //      KEY2 -> quit without summary
  // ---------------------------------------------------------
#if defined(HW_BUILD)
  printf("\nAll %u trials completed.\n", trials);
  printf("[HPS] Press KEY3 to show the summary, or KEY2 to quit without summary.\n");
  fflush(stdout);

  const uint32_t KEY2_MASK = (1u << 2);
  const uint32_t KEY3_MASK = (1u << 3);

  // Make sure keys are released first (avoid a leftover press)
  for (;;) {
    uint32_t keys = hwfpga_read_keys();
    if ((keys & (KEY2_MASK | KEY3_MASK)) == 0) {
      break;
    }
  }

  int show_summary = 0;

  // Now wait until either KEY2 or KEY3 is pressed
  for (;;) {
    uint32_t keys = hwfpga_read_keys();
    if (keys & KEY3_MASK) {
      show_summary = 1;   // KEY3 -> show summary
      break;
    }
    if (keys & KEY2_MASK) {
      show_summary = 0;   // KEY2 -> quit without summary
      break;
    }
  }

  // Optional: wait for release before continuing
  for (;;) {
    uint32_t keys = hwfpga_read_keys();
    if ((keys & (KEY2_MASK | KEY3_MASK)) == 0) {
      break;
    }
  }

  if (show_summary) {
    printf("\n--- Session Summary ---\n");
    logic_print_summary(&stats);
  } else {
    puts("\nSummary skipped (KEY2 pressed). Exiting.");
  }

#else
  // Simulation / desktop fallback: keep the old text behavior
  printf("\nAll %u trials completed.\n", trials);
  printf("Press 's' then Enter to see the summary, or just press Enter to quit: ");
  fflush(stdout);

  int c;
  int show_summary = 0;

  while ((c = getchar()) != EOF) {
    if (c == 's' || c == 'S') {
      show_summary = 1;
      break;
    }
    if (c == '\n' || c == '\r') {
      break;
    }
  }

  if (show_summary) {
    printf("\n--- Session Summary ---\n");
    logic_print_summary(&stats);
  } else {
    puts("\nSummary skipped. Exiting.");
  }
#endif

  // ---------------------------------------------------------
  // 6) Cleanup
  // ---------------------------------------------------------
  if (fpga_ok) {
    hwfpga_write_leds(0);
    hwfpga_write_bcd_gpio(0);
    hwfpga_close();
  }

  puts("\nDone.");
  return 0;
}