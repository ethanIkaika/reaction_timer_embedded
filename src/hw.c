#include "hw.h"
#include "util.h"
#include "config.h"
#include "logic.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#ifdef HW_BUILD
// Low-level FPGA access (JP1, LEDs, keys, etc.)
#include "peripheral/hw_fpga.h"
#endif

// ---------------------------------------------------------------------
// Shared config / state
// ---------------------------------------------------------------------

static hw_cfg_t g_cfg;

// Speed bands for LEDs (same as before)
uint32_t hw_speed_band(uint32_t ms) {
    if (ms <= FAST_MS) return 0x1u;   // LED0 = FAST
    if (ms <= OK_MS)   return 0x2u;   // LED1 = OK
    return 0x4u;                      // LED2 = SLOW
}

#ifdef HW_BUILD
// Show a reaction time (ms) on HEX0..HEX5 via JP1 → GPIO → bcd_7segment
static void hw_show_result_on_hex(uint32_t ms)
{
    // value is clamped to 0..999999 inside hwfpga_write_bcd_gpio
    hwfpga_write_bcd_gpio(ms);
}
#endif

bool hw_init(const hw_cfg_t *cfg) {
    g_cfg = *cfg;

#if defined(SIMULATION)
    // Simulation: seed RNG and we're done
    if (g_cfg.seed)
        srand(g_cfg.seed);
    else
        srand(1234u);
    return true;
#else
    // Hardware build: open /dev/mem and seed RNG
    if (g_cfg.seed)
        srand(g_cfg.seed);
    else
        srand(1234u);

    if (!hwfpga_open()) {
        fprintf(stderr, "hw_init: failed to open FPGA bridge (/dev/mem).\n");
        return false;
    }

    // Clear LEDs and HEX at startup
    hwfpga_write_leds(0);
    // Clear JP1-driven 7-segment displays
    hwfpga_write_bcd_gpio(0);

    return true;
#endif
}

// ---------------------------------------------------------------------
// Helpers for hardware buttons
// ---------------------------------------------------------------------

#if !defined(SIMULATION)

// NOTE: In your top-level Verilog you did:
//   .pushbuttons_export (~KEY[3:0])
// So inside the FPGA/HPS, a '1' bit means "button is PRESSED".
#define KEY_REACT_MASK (1u << 0)  // KEY0 -> reaction
#define KEY_START_MASK (1u << 3)  // KEY3 -> start/arm

// Simple debounced wait for a specific key press (rising edge in PIO)
static void wait_for_key_press_mask(uint32_t mask, uint32_t debounce_us)
{
    // Wait until button is released (safety)
    while (hwfpga_read_keys() & mask) {
        // already pressed, wait until user lets go
    }

    // Now wait for press
    for (;;) {
        uint32_t keys = hwfpga_read_keys();
        if (keys & mask) {
            // Basic debounce: wait a bit and re-check
            if (debounce_us) {
                util_sleep_ms(debounce_us / 1000u);
            }
            if (hwfpga_read_keys() & mask) {
                break;  // confirmed press
            }
        }
    }

    // Optional: wait for release so we only see one press
    while (hwfpga_read_keys() & mask) {
        // wait for user to let go
    }
}

#endif  // !SIMULATION

// ---------------------------------------------------------------------
// Run one trial
// ---------------------------------------------------------------------

hw_status_t hw_run_trial(void)
{
    hw_status_t st = {0};
    st.flags = 0;
    st.result_ms = 0;

#if defined(SIMULATION)

    // ---------------- SIMULATION MODE (keyboard / Enter) ----------------
    puts("[SIM] Press Enter to arm the trial...");
    int ch;
    do {
        ch = getchar();
    } while (ch != '\n' && ch != '\r');

    // Random delay before cue
    uint32_t delay_ms = util_rand_range(g_cfg.min_delay_ms, g_cfg.max_delay_ms);
    printf("[SIM] Armed. Waiting for random delay (%u..%u ms)...\n",
           g_cfg.min_delay_ms, g_cfg.max_delay_ms);
    util_sleep_ms(delay_ms);

    puts(">>> CUE! (press Enter) <<<");
    uint64_t t0 = util_now_ms();

    // Reaction: wait for Enter again
    do {
        ch = getchar();
    } while (ch != '\n' && ch != '\r');

    uint64_t t1 = util_now_ms();
    st.flags |= HWF_RESULT_READY;
    st.result_ms = (uint32_t)(t1 - t0);

    return st;

#else
    // ---------------- HARDWARE MODE (KEY3 start, KEY0 react) ----------------

    printf("[HPS] Press KEY3 to start the trial.\n");
    fflush(stdout);

    // 1) User presses KEY3 when ready
    wait_for_key_press_mask(KEY_START_MASK, g_cfg.debounce_us);

    // 2) Random delay before cue
    uint32_t delay_ms = util_rand_range(g_cfg.min_delay_ms, g_cfg.max_delay_ms);
    printf("[HPS] Armed. Waiting for random delay (%u..%u ms)...\n",
           g_cfg.min_delay_ms, g_cfg.max_delay_ms);
    fflush(stdout);

    uint64_t start_wait = util_now_ms();
    uint64_t end_wait   = start_wait + delay_ms;

    bool false_start = false;

    // During the random wait, if the user presses KEY0, treat as false start
    while (util_now_ms() < end_wait) {
        if (hwfpga_read_keys() & KEY_REACT_MASK) {
            false_start = true;
            break;
        }
    }

    if (false_start) {
        printf("[HPS] FALSE START (KEY0 pressed before cue).\n");
        fflush(stdout);
        st.flags |= HWF_FALSE_START;
        st.result_ms = 0;
        // Small visual indicator on LEDs
        hwfpga_write_leds(0x200u); // some pattern
        util_sleep_ms(500);
        hwfpga_write_leds(0);

#ifdef HW_BUILD
        // Clear the displays on false start
        hwfpga_write_bcd_gpio(0);
#endif
        return st;
    }

    // 3) CUE: turn on LED0 and start timer
    printf(">>> CUE! Press KEY0 now! <<<\n");
    fflush(stdout);
    hwfpga_write_leds(0x001u);   // LED0 ON as the cue

    uint64_t t0 = util_now_ms();

    // 4) Wait for KEY0 press for reaction
    wait_for_key_press_mask(KEY_REACT_MASK, g_cfg.debounce_us);
    uint64_t t1 = util_now_ms();

    hwfpga_write_leds(0);        // turn LEDs off after reaction

    st.flags |= HWF_RESULT_READY;
    st.result_ms = (uint32_t)(t1 - t0);

#ifdef HW_BUILD
    // NEW: show the measured reaction time on HEX0..HEX5
    hw_show_result_on_hex(st.result_ms);
#endif

    return st;
#endif
}
