# make                       baut ./chips (braucht nur SDL2 und einen C-Compiler)
# make verify ROM=chips.lnx  vergleicht jedes Bild mit dem Original (braucht python3)
CC     ?= cc
CFLAGS ?= -O2
PY     ?= python3
ROM    ?= game.lnx
SDL_CFLAGS ?= $(shell sdl2-config --cflags)
SDL_LIBS   ?= $(shell sdl2-config --libs)
GAME = $(wildcard src/game/*.c)
TOY  = $(wildcard src/toy/*.c)
HOST = src/host/blit.c src/host/synth.c src/host/system.c
REST = src/host/saves.c src/host/rewind.c src/host/lang.c src/host/png.c
HDR  = $(wildcard src/game/*.h src/host/*.h src/toy/*.h)
V    = verify

chips: src/host/main.c $(REST) $(GAME) $(TOY) $(HOST) $(HDR)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -o $@ src/host/main.c $(REST) $(GAME) $(TOY) $(HOST) $(SDL_LIBS) -lm

verify: build/original build/native
	$(PY) $V/compare.py "$(ROM)"
build/native: $V/native.c $V/script.h $(GAME) $(HOST) $(HDR)
	@mkdir -p build
	$(CC) $(CFLAGS) -DSYNTH_LOG -o $@ $V/native.c $(GAME) $(HOST)
build/interp.c: $V/tools/gen_interp.py $V/tools/m65.py
	@mkdir -p build
	$(PY) $V/tools/gen_interp.py > $@
build/analyse: $V/tools/analyse.c build/interp.c $V/hw.c
	$(CC) -O2 -I$V -o $@ $V/tools/analyse.c build/interp.c $V/hw.c
build/original.gen.c: build/analyse $V/tools/session.txt $V/tools/recomp.py
	@test -f "$(ROM)" || { echo 'ROM fehlt: make verify ROM=/pfad/zu/chips.lnx'; exit 1; }
	build/analyse "$(ROM)" $V/tools/session.txt build/blocks.txt
	$(PY) $V/tools/recomp.py $@ build/blocks.txt
build/original: build/original.gen.c $V/original.c $V/dispatch.c $V/hw.c
	$(CC) -O1 -I$V -o $@ $V/original.c $V/dispatch.c $V/hw.c build/original.gen.c
clean:
	rm -rf build chips
.PHONY: verify clean
