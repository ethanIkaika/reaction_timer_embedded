# =========================================================
# reaction_timer / Makefile
# =========================================================

APP      := reaction_timer

CC       ?= gcc

CFLAGS   := -std=gnu99 -O2 -Wall -Wextra
INCLUDES := -Iinclude -Iinclude/peripheral -Ilib
LIBS     := -lrt          # <-- for clock_gettime on the DE10 image

SRC      := src/main.c \
            src/hw.c \
            src/logic.c \
            src/util.c \
            src/hw_fpga.c

BIN      := $(APP)

.PHONY: all sim run clean hps run_hps

# ---------------------------------------------------------
# Default target: build simulation version (desktop)
# ---------------------------------------------------------
all: sim

# ---------------------------------------------------------
# Simulation build (runs on your PC/WSL, no /dev/mem)
# ---------------------------------------------------------
sim: CFLAGS += -DSIMULATION
sim: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LIBS)

run: sim
	./$(BIN) --trials 3 --debounce_us 12000 --seed 123

# ---------------------------------------------------------
# HPS build (runs on DE10 HPS with /dev/mem)
# ---------------------------------------------------------
hps: CFLAGS += -DHW_BUILD
hps: $(BIN)

run_hps: hps
	sudo ./$(BIN) --trials 3 --debounce_us 10000

# ---------------------------------------------------------
# Cleanup
# ---------------------------------------------------------
clean:
	rm -f $(BIN)
