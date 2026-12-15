#!/bin/bash
# Compila Extreme Tux Racer + shim sf:: para x86 (pruebas) o aarch64 (consola).
# Uso: ./build.sh x86|arm64
set -e
cd "$(dirname "$0")"
MODE=${1:-x86}
SYSROOT=$HOME/workspace/hedgewars/sysroot-arm64
GL4ES_INC=$HOME/workspace/assaultcube/gl4es-src/include
if [ "$MODE" = arm64 ]; then
  CXX=aarch64-linux-gnu-g++
  CC=aarch64-linux-gnu-gcc
  OUT=build-arm64
  INC="-Ishim -Isrc/src -I$GL4ES_INC -I$SYSROOT/usr/include -I$SYSROOT/usr/include/SDL2 -I$SYSROOT/usr/include/freetype2 -I$SYSROOT/usr/include/aarch64-linux-gnu"
  LIBS="-L$SYSROOT/usr/lib/aarch64-linux-gnu -lSDL2 -lfreetype -lpng16 -lz -lm -ldl -lpthread"
  # libGL.so.1 = gl4es en consola; enlazar contra el stub de gl4es del taller
  GLDIR=$HOME/workspace/speed-dreams/port/speeddreams/gl4es.aarch64
  LIBS="$LIBS $GLDIR/libGL.so.1 $HOME/workspace/speed-dreams/port/speeddreams/libs.aarch64/libGLU.so.1"
else
  CXX=g++
  CC=gcc
  OUT=build-x86
  INC="-Ishim -Isrc/src -I/usr/include/freetype2 $(sdl2-config --cflags)"
  LIBS="$(sdl2-config --libs) -lfreetype -lGL -lGLU -lm"
fi
mkdir -p "$OUT/obj"
CXXFLAGS="-O2 -std=c++14 -Wall -Wno-unused-parameter $INC -DETR_DATA_DIR=\"/tmp\""
CFLAGS="-O2 $INC"
OBJS=""
for f in src/src/*.cpp shim/sf_shim.cpp; do
  o="$OUT/obj/$(echo "$f" | tr '/' '_').o"
  OBJS="$OBJS $o"
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ shim/sf_shim.hpp -nt "$o" ]; then
    echo "CXX $f"
    $CXX $CXXFLAGS -c "$f" -o "$o" &
    # limitar paralelismo
    while [ "$(jobs -r | wc -l)" -ge 4 ]; do wait -n; done
  fi
done
wait
o="$OUT/obj/sf_vorbis.o"
if [ ! -f "$o" ] || [ shim/stb_vorbis.h -nt "$o" ]; then
  echo "CC shim/sf_vorbis.c"
  $CC $CFLAGS -c shim/sf_vorbis.c -o "$o"
fi
echo "LINK $OUT/etr"
$CXX $OBJS "$o" -o "$OUT/etr" -Wl,--allow-shlib-undefined $LIBS
ls -lh "$OUT/etr"
