#!/bin/bash

clear
clear

CXX=x86_64-w64-mingw32-g++

RELEASE="-DNDEBUG -O2"
DEBUG="-g -DDEBUG"
WARNINGS="-Wno-deprecated-declarations -Wno-write-strings"

# Update this path to where you extracted the SDL3 MinGW development libraries
SDL3_DIR="./windows_sdl3_64bit"

# Ensure output directory exists
mkdir -p ./bin_win32

echo "=== Building Calculator.exe ==="

$CXX ./platform_backends/sdl_platform_layer.cpp \
  -std=gnu++17 \
  $RELEASE \
  -msse4.2 \
  $WARNINGS \
  -mwindows \
  -I ./libs/GLAD/include \
  -I "$SDL3_DIR/include" \
  -I "$SDL3_DIR/include/SDL3" \
  -L "$SDL3_DIR/lib" \
  -lopengl32 \
  -lSDL3 \
  -luser32 -lgdi32 -lwinmm -limm32 -lversion \
  -lole32 -lsetupapi -lshell32 -ladvapi32 -lcomdlg32 -ldxguid \
  -luuid -loleaut32 \
  -static -static-libgcc -static-libstdc++ \
  -o ./bin_win32/Calculator.exe

echo "=== Build complete! Output is in ./bin_win32 ==="
