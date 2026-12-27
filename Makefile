# Headless build of the emulator core only (no SDL): handy for syntax checks. The game itself is built with CMake (see README.md).
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -w -fno-strict-aliasing
SRC = src/tms34010_core.cpp src/blitter.cpp src/tunit.cpp src/gfxstore.cpp src/m6809.cpp src/wadpcm.cpp src/ymfm/ymfm_opm.cpp src/png.cpp src/menu.cpp src/romfont.cpp src/romdata.cpp src/icon.cpp
core.a: $(SRC)
	mkdir -p build && for f in $^; do $(CXX) $(CXXFLAGS) -Isrc -c $$f -o build/$$(basename $$f .cpp).o || exit 1; done && ar rcs build/core.a build/*.o
clean:
	rm -rf build
.PHONY: clean
