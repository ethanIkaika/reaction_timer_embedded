#define _GNU_SOURCE

#include "peripheral/hw_fpga.h"
#include "address_map_arm.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>

// ---------------------------------------------------------------------
// Internal state: /dev/mem file descriptor and LW bridge mapping
// ---------------------------------------------------------------------

static int               g_fd   = -1;
static volatile uint8_t *g_lw   = NULL;

static volatile uint32_t *g_ledr    = NULL;
static volatile uint32_t *g_hex30   = NULL;
static volatile uint32_t *g_hex54   = NULL;
static volatile uint32_t *g_sw      = NULL;
static volatile uint32_t *g_key     = NULL;
static volatile uint32_t *g_jp1_data = NULL;
static volatile uint32_t *g_jp1_dir  = NULL;

// helper: map 32-bit register at LW offset
static inline volatile uint32_t *reg32(uint32_t ofs)
{
    return (volatile uint32_t *)(g_lw + ofs);
}

// ---------------------------------------------------------------------
// Open / close LW bridge
// ---------------------------------------------------------------------

bool hwfpga_open(void)
{
    if (g_lw) {
        // already open
        return true;
    }

    g_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (g_fd < 0) {
        perror("open(/dev/mem)");
        return false;
    }

    void *map = mmap(NULL,
                     LW_BRIDGE_SPAN,
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED,
                     g_fd,
                     LW_BRIDGE_BASE);
    if (map == MAP_FAILED) {
        perror("mmap LW bridge");
        close(g_fd);
        g_fd = -1;
        return false;
    }

    g_lw        = (volatile uint8_t *)map;
    g_ledr      = reg32(LEDR_BASE);
    g_hex30     = reg32(HEX3_HEX0_BASE);
    g_hex54     = reg32(HEX5_HEX4_BASE);
    g_sw        = reg32(SW_BASE);
    g_key       = reg32(KEY_BASE);
    g_jp1_data  = reg32(JP1_BASE);       // data register
    g_jp1_dir   = reg32(JP1_BASE + 4);   // direction register

    // Match calculator project: set lower 24 bits of JP1 as outputs
    if (g_jp1_dir) {
        *g_jp1_dir = 0x00FFFFFFu;
    }

    return true;
}

void hwfpga_close(void)
{
    if (g_lw) {
        munmap((void *)g_lw, LW_BRIDGE_SPAN);
        g_lw = NULL;
    }
    if (g_fd >= 0) {
        close(g_fd);
        g_fd = -1;
    }

    g_ledr = g_hex30 = g_hex54 = g_sw = g_key = g_jp1_data = g_jp1_dir = NULL;
}

// ---------------------------------------------------------------------
// Basic helpers (LEDs, switches, keys, old HEX writer)
// ---------------------------------------------------------------------

void hwfpga_write_leds(uint32_t mask)
{
    if (!g_ledr) return;
    *g_ledr = mask;
}

uint32_t hwfpga_read_switches(void)
{
    if (!g_sw) return 0;
    return *g_sw;
}

uint32_t hwfpga_read_keys(void)
{
    if (!g_key) return 0;
    return *g_key;
}

// Legacy hex writer using HEX PIOs directly (optional debug)
void hwfpga_hex_write_number(uint32_t value)
{
    if (!g_hex30 || !g_hex54) return;

    *g_hex30 = value & 0x0000FFFFu;
    *g_hex54 = (value >> 16) & 0x0000FFFFu;
}

// ---------------------------------------------------------------------
// NEW: write decimal value as 6 BCD digits into JP1[23:0]
//
// mapping (your Verilog):
//   GPIO[3:0]   → HEX0 via decoder1
//   GPIO[7:4]   → HEX1 via decoder2
//   GPIO[11:8]  → HEX2 via decoder3
//   GPIO[15:12] → HEX3 via decoder4
//   GPIO[19:16] → HEX4 via decoder5
//   GPIO[23:20] → HEX5 via decoder6
//
// packed = d0 | (d1<<4) | (d2<<8) | (d3<<12) | (d4<<16) | (d5<<20)
// ---------------------------------------------------------------------
void hwfpga_write_bcd_gpio(uint32_t value)
{
    if (!g_jp1_data) return;

    if (value > 999999u)
        value = 999999u;

    uint32_t v      = value;
    uint32_t packed = 0;
    uint32_t shift  = 0;

    for (int i = 0; i < 6; ++i) {
        uint32_t digit = v % 10u;
        v /= 10u;
        packed |= (digit & 0xFu) << shift;
        shift  += 4;
    }

    *g_jp1_data = packed;

    // Optional: mirror some bits to LEDs so you can see activity
    if (g_ledr) {
        *g_ledr = packed & 0x3FFu;
    }
}
