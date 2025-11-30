#ifndef HW_FPGA_H
#define HW_FPGA_H

#include <stdint.h>
#include <stdbool.h>

/* -----------------------------------------------------------
 * Lightweight HPS->FPGA bridge window (Cyclone V)
 * These addresses match the common DE10-Standard “University”
 * Platform Designer system. If your design differs, only
 * tweak the OFS_* values below.
 * --------------------------------------------------------- */
#define LW_BRIDGE_BASE   0xFF200000UL
#define LW_BRIDGE_SPAN   0x00005000UL  /* 20 KB is plenty */

/* ---------------- Peripheral offsets (within LW window) --- */
#define OFS_LEDR         0x00000000  /* LEDR[9:0] (W)       */
#define OFS_HEX30        0x00000020  /* HEX3..HEX0 (W)      */
#define OFS_HEX54        0x00000030  /* HEX5..HEX4 (W)      */
#define OFS_SW           0x00000040  /* SW[9:0] (R)         */
#define OFS_KEY          0x00000050  /* KEY[3:0] level (R)  */

#ifdef __cplusplus
extern "C" {
#endif

/* Open/close /dev/mem mapping of the LW bridge */
bool     hwfpga_open(void);
void     hwfpga_close(void);

/* Basic I/O */
void     hwfpga_write_leds(uint32_t value);   /* LEDR[9:0] */
uint32_t hwfpga_read_switches(void);          /* SW[9:0]   */
uint32_t hwfpga_read_keys(void);              /* KEY[3:0]  */

/* 7-segment helpers */
uint8_t  hwfpga_hex_encode_digit(int d);      /* 0..15 -> seg pattern (abcdefg + dp=0) */

/* NEW API: write 6 digits as raw bytes.
 * digits[0] -> HEX0, ..., digits[5] -> HEX5
 */
void     hwfpga_hex_write6_bytes(const uint8_t digits[6]);

/* Convenience: show a signed integer on the 6 HEX digits.
 * Negative -> adds a dash; overflow -> all dashes.
 */
void     hwfpga_hex_write_number(int value);

#ifdef __cplusplus
}
#endif

#endif /* HW_FPGA_H */
