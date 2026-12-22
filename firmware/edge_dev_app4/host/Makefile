# Alat laptop untuk edge-dev-app (lihat README.md bagian "Simulator" dan "Validasi").
#   make -C host sim        simulator layar (libsim) untuk host/viewer.py
#   make -C host replay     replay pipeline device (fixed-point) dan acuan Python-persis
#   make -C host iss        hitung instruksi RISC-V pipeline device (taksiran CPU ESP32-C6)
#   make -C host fonts      10 varian font untuk viewer --font N
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra
SRC = ../rtrack.c ../kondisi.c ../ui.c ../gfx.c ../fonts.c ../heart.c
UNAME := $(shell uname)
LIBEXT := $(if $(filter Darwin,$(UNAME)),dylib,so)
RVFLAGS = -march=rv32imac_zicsr_zifencei -mabi=ilp32 -O2 -ffunction-sections -fdata-sections -nostartfiles -T iss/link.ld
RVLIBS = -Wl,--gc-sections -Wl,--no-warn-rwx-segments -lm -lc -lnosys -lgcc 2>/dev/null
RV ?= $(firstword $(wildcard $(HOME)/Library/Arduino15/packages/esp32/tools/esp-rv32/*/bin $(HOME)/.arduino15/packages/esp32/tools/esp-rv32/*/bin))

all: sim replay

# 10 varian font untuk dibandingkan di viewer (--font N); font firmware dipilih lewat PILIHAN di gen_font.py
PY ?= $(HOME)/Skripsi/radar-h10-study/.venv/bin/python
fonts: build
	for v in 1 2 3 4 5 6 7 8 9 10; do $(PY) gen_font.py --varian $$v --out build/font_v$$v && \
	  $(CC) $(CFLAGS) -I.. -shared -fPIC -o build/libsim_v$$v.$(LIBEXT) sim.c ../rtrack.c ../kondisi.c ../ui.c ../gfx.c ../heart.c \
	  build/font_v$$v/fonts.c -lm; done

build:
	mkdir -p build

sim: build
	$(CC) $(CFLAGS) -shared -fPIC -o build/libsim.$(LIBEXT) sim.c $(SRC) -lm

replay: build
	$(CC) $(CFLAGS) -o build/replay_dev replay.c ../rtrack.c -lm
	$(CC) $(CFLAGS) -DRT_USE_DOUBLE=1 -DRT_EXACT_PATH=1 -o build/replay_d replay.c rtrack_ref.c -lm
	$(CC) $(CFLAGS) -DRT_USE_DOUBLE=0 -DRT_EXACT_PATH=1 -o build/replay_f replay.c rtrack_ref.c -lm

iss: build
	$(CC) -O2 -o build/iss_rv32 iss/iss_rv32.c
	$(RV)/riscv32-esp-elf-gcc $(RVFLAGS) -include iss/prof_iss.h -o build/bench_dev.elf iss/start.S iss/bench_rv32.c \
	  iss/reent_iss.c ../rtrack.c $(RVLIBS)
	$(RV)/riscv32-esp-elf-gcc $(RVFLAGS) -o build/bench_ui.elf iss/start.S iss/bench_ui.c iss/reent_iss.c ../ui.c ../gfx.c ../heart.c \
	  ../fonts.c $(RVLIBS)

clean:
	rm -rf build

.PHONY: all sim replay iss fonts clean
