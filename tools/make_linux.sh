#!/bin/bash
# Builds the Linux package (tar.gz with the binary and a README). Needs: g++, cmake, ninja or make, libsdl2-dev.
#   tools/make_linux.sh   ->  builds/MK1PC-linux-x86_64.tar.gz     (the player needs the SDL2 runtime: apt install libsdl2-2.0-0)
set -e
cd "$(dirname "$0")/.."
ROOT=$PWD; BUILD="$ROOT/build-linux"; OUT="$ROOT/builds/MK1PC-linux"
rm -rf "$BUILD" "$OUT"; mkdir -p "$OUT/roms"
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --target mk1pc -j "$(nproc)"
cp "$BUILD/mk1pc" "$OUT/mk1pc"; strip "$OUT/mk1pc" 2>/dev/null || true
cat > "$OUT/README.txt" <<'TXT'
MK1 PC (arcade emulation core + PC front-end) - Linux

THE ROMs ARE NOT INCLUDED. You need your own copy of mk.zip (Mortal Kombat, T-Unit rev 5.0, "mk" in MAME).
mk.zip itself does NOT work: UNZIP it and put the files that were inside (mkt-ug12.bin ... mks-u13.rom) in the "roms" folder next to mk1pc,
or in ~/.local/share/mk1pc/mk1pc/roms, or run:  ./mk1pc /path/to/the/folder

Needs the SDL2 runtime (Debian/Ubuntu: sudo apt install libsdl2-2.0-0).
The first start takes about 30 seconds: it makes the title screen, the stage pictures, the fighter palettes and the icon from YOUR ROM (once).
TXT
( cd "$ROOT/builds" && tar czf MK1PC-linux-x86_64.tar.gz MK1PC-linux )
echo "Done: $ROOT/builds/MK1PC-linux-x86_64.tar.gz"
