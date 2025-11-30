#ifndef REGS_H
#define REGS_H

// Lightweight HPS-to-FPGA bridge base (typical for DE10-Standard)
// We'll confirm and adjust later once the Platform Designer system is built.
#define LW_BRIDGE_BASE   0xFF200000u

// Temporary placeholder for our custom component base.
// After we build the Qsys/Platform Designer system, we'll replace this with the
// exact base address assigned in the Address Map (.sopcinfo).
#define REACT_BASE       (LW_BRIDGE_BASE + 0x0010000u)

// 32-bit register offsets (bytes) — keep aligned to 4.
#define REG_CTRL         0x00u  // [W] bit0 start, bit1 clear, bit2 enable_prng
#define REG_STATUS       0x04u  // [R] bit0 armed, bit1 cue_on, bit2 result_ready, bit3 false_start
#define REG_RESULT_MS    0x08u  // [R] reaction time (ms)
#define REG_DELAY_MS     0x0Cu  // [R/W] fallback cue delay
#define REG_SEED         0x10u  // [W] PRNG seed (non-zero)
#define REG_DEBOUNCE_US  0x14u  // [W] debounce time in microseconds

#endif // REGS_H
