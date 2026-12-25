# FDraw - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
#
#   make            FDRAW.PRG (68000) and FDRAW030.PRG (68030 to 68060)
#   make test       runs test/run.py on the simulated Atari
#   make icons      draws the pictures of the tools again (needs Python with Pillow)
#   make clean
#
# FDraw is a SpIDE project. It is built with spcc and spasm from the spasm
# project beside this folder (SPASM to change that), so that all it needs is
# this computer's C compiler. FDRAW.PRJ opens in SpIDE on the Atari too.

SPASM  ?= ../spasm
PYTHON ?= python3
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib
SRC     = $(wildcard *.C *.H *.FRM *.IMG) FDRAW.PRJ
STACK   = 32768
PRGS    = FDRAW.PRG FDRAW030.PRG

all: $(PRGS)

FLAGS_FDRAW    =
FLAGS_FDRAW030 = -m68030

%.PRG: $(SRC) $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@test -x $(BIN)/spcc || $(MAKE) -C $(SPASM) tools library
	@mkdir -p build/$*
	@cp $(SRC) build/$*/
	cd build/$* && $(BIN)/spform "-L$(LIB)" FDRAW.PRJ
	cd build/$* && $(BIN)/spcc $(FLAGS_$*) @BUILD.RSP
	$(BIN)/spasm -quiet -nosym -DSTACK=$(STACK) -Ftos -tos-flags=7 -o $@ build/$*/BUILD.S
	@ls -l $@

test: all
	$(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" FDRAW.PRG
	EMU_CPU=68030 $(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" FDRAW030.PRG

icons:
	$(PYTHON) tools/icons.py

clean:
	rm -rf build $(PRGS)

.PHONY: all test icons clean
