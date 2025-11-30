# reaction-timer / Makefile  (Option 1: always build with hw_fpga.c)

APP      := reaction_timer
CC       := gcc

CFLAGS   := -std=c11 -O2 -Wall -Wextra -Wpedantic
INCLUDES := -Iinclude -Iinclude/peripheral

# App sources
SRC      := src/main.c src/hw.c src/logic.c src/util.c
# FPGA peripheral layer (always compiled/linked)
HW_SRC   := src/hw_fpga.c

BIN      := $(APP)

.PHONY: all sim run clean run_hps

# Default target
all: sim

# -------------------------------
# Desktop simulation (adds -DSIMULATION)
# -------------------------------
sim: CFLAGS += -DSIMULATION
sim: $(BIN)

# Build the binary (link hw_fpga.c too)
$(BIN): $(SRC) $(HW_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

# Quick run on desktop
run: sim
	./$(BIN) --trials 3 --debounce_us 12000 --seed 123

# Run with sudo (useful on the HPS when /dev/mem is needed)
run_hps: sim
	sudo ./$(BIN) --trials 3 --debounce_us 12000

# Clean
clean:
	rm -f $(BIN)
