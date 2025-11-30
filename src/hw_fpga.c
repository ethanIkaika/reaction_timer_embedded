#define _GNU_SOURCE
#include "peripheral/hw_fpga.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

/* -----------------------------------------------------------
 * Internal state: /dev/mem fd and mapped LW bridge pointer
 * --------------------------------------------------------- */
static int                 g_fd = -1;
static volatile uint8_t   *g_lw = NULL;

static inline volatile uint32_t* reg32(unsigned int ofs) {
    return (volatile uint32_t*)(g_lw + ofs);
}

/* -----------------------------------------------------------
 * Open/close
 * --------------------------------------------------------- */
bool hwfpga_open(void) {
    if (g_lw) return true;                 /* already open */

    g_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (g_fd < 0) {
        perror("open(/dev/mem)");
        return false;
    }

    void *map = mmap(NULL, LW_BRIDGE_SPAN,
                     PROT_READ | PROT_WRITE, MAP_SHARED,
                     g_fd, (off_t)LW_BRIDGE_BASE);
    if (map == MAP_FAILED) {
        perror("mmap(LW_BRIDGE)");
        close(g_fd);
        g_fd = -1;
        return false;
    }

    g_lw = (volatile uint8_t*)map;
    return true;
}

void hwfpga_close(void) {
    if (g_lw) {
        munmap((void*)g_lw, LW_BRIDGE_SPAN);
        g_lw = NULL;
    }
    if (g_fd >= 0) {
        close(g_fd);
        g_fd = -1;
    }
}

/* -----------------------------------------------------------
 * Basic I/O
 * --------------------------------------------------------- */
void hwfpga_write_leds(uint32_t value) {
    if (!g_lw) return;
    *reg32(OFS_LEDR) = value & 0x3FFu;       /* only 10 bits valid */
}

uint32_t hwfpga_read_switches(void) {
    if (!g_lw) return 0;
    return (*reg32(OFS_SW)) & 0x3FFu;
}

uint32_t hwfpga_read_keys(void) {
    if (!g_lw) return 0;
    return (*reg32(OFS_KEY)) & 0x0Fu;
}

/* -----------------------------------------------------------
 * 7-segment helpers
 * --------------------------------------------------------- */
/* bit layout: a b c d e f g dp  (dp always 0 here) */
static const uint8_t LUT_7SEG[16] = {
    /*0*/ 0x3F, /*1*/ 0x06, /*2*/ 0x5B, /*3*/ 0x4F,
    /*4*/ 0x66, /*5*/ 0x6D, /*6*/ 0x7D, /*7*/ 0x07,
    /*8*/ 0x7F, /*9*/ 0x6F, /*A*/ 0x77, /*b*/ 0x7C,
    /*C*/ 0x39, /*d*/ 0x5E, /*E*/ 0x79, /*F*/ 0x71
};

uint8_t hwfpga_hex_encode_digit(int d) {
    if (d < 0 || d > 15) return 0x00;
    return LUT_7SEG[d];
}

/* digits[0] -> HEX0 ... digits[5] -> HEX5 */
void hwfpga_hex_write6_bytes(const uint8_t digits[6]) {
    if (!g_lw) return;

    /* Pack HEX3..HEX0 into one 32-bit word (byte order: d0..d3) */
    uint32_t w0 =  ((uint32_t)digits[0])
                 | ((uint32_t)digits[1] << 8)
                 | ((uint32_t)digits[2] << 16)
                 | ((uint32_t)digits[3] << 24);

    /* Pack HEX5..HEX4 into low half of the next word (byte order: d4,d5) */
    uint32_t w1 =  ((uint32_t)digits[4])
                 | ((uint32_t)digits[5] << 8);

    *reg32(OFS_HEX30) = w0;
    *reg32(OFS_HEX54) = w1;
}

/* Show a (signed) integer across 6 digits.
 *  - Negative numbers get a dash
 *  - Overflow -> all dashes
 */
void hwfpga_hex_write_number(int value) {
    uint8_t d[6] = {0};
    int negative = (value < 0);
    unsigned int mag = negative ? (unsigned int)(-value) : (unsigned int)value;

    if (mag == 0) {
        d[0] = hwfpga_hex_encode_digit(0);
    } else {
        int i = 0;
        while (mag && i < 6) {
            d[i++] = hwfpga_hex_encode_digit(mag % 10);
            mag /= 10;
        }
        if (negative && i < 6) {
            d[i++] = 0x40;  /* dash (g segment only) */
        }
        if (mag != 0) {     /* overflow -> show dashes */
            for (int k = 0; k < 6; ++k) d[k] = 0x40;
        }
    }

    hwfpga_hex_write6_bytes(d);
}
