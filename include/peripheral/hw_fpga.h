#ifndef HW_FPGA_H
#define HW_FPGA_H

#include <stdint.h>
#include <stdbool.h>

/**
 * Low-level access to the DE10-Standard LW bridge and simple peripherals.
 * This uses the addresses already defined in address_map_arm.h
 * (LEDR_BASE, HEX3_HEX0_BASE, HEX5_HEX4_BASE, JP1_BASE, etc.).
 */

// Map /dev/mem → lightweight HPS-to-FPGA bridge.
bool     hwfpga_open(void);
void     hwfpga_close(void);

// Simple helpers for LEDs / switches / keys (optional but handy).
void     hwfpga_write_leds(uint32_t mask);
uint32_t hwfpga_read_switches(void);
uint32_t hwfpga_read_keys(void);

// Old HEX writer using the HEX PIOs (optional / debug)
void     hwfpga_hex_write_number(uint32_t value);

// NEW: write a decimal value (0..999999) as 6 packed BCD digits into JP1[23:0],
// which in your design drives GPIO[23:0] → bcd_7segment → HEX0..HEX5.
void     hwfpga_write_bcd_gpio(uint32_t value);

#endif /* HW_FPGA_H */
