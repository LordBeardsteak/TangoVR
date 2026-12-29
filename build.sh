#!/bin/bash
# Builds dist/TangoVR.dll and dist/version.dll on Linux or WSL, and puts the hand model next to them.
# Needs: git, cmake, g++-mingw-w64-x86-64-posix. The OpenXR SDK is fetched on the first run.
set -e
cd "$(dirname "$0")"; ROOT=$PWD; VERSION=$(cat VERSION); SDK=${OPENXR_SDK:-$ROOT/build/OpenXR-SDK}; CROSS=x86_64-w64-mingw32
mkdir -p build dist
[ -d "$SDK" ] || git clone --depth 1 --branch release-1.1.65 https://github.com/KhronosGroup/OpenXR-SDK "$SDK"
if [ ! -f build/xr/src/loader/libopenxr_loader.a ]; then
  cmake -S "$SDK" -B build/xr -DCMAKE_TOOLCHAIN_FILE="$ROOT/src/mingw.cmake" -DCMAKE_BUILD_TYPE=Release -DDYNAMIC_LOADER=OFF -DBUILD_TESTS=OFF -DBUILD_API_LAYERS=OFF \
    -DCMAKE_CXX_FLAGS="-DWINAPI_PARTITION_SYSTEM=0 -Wno-error" -DCMAKE_C_FLAGS="-Wno-error"
  cmake --build build/xr --target openxr_loader -j"$(nproc)"
fi
$CROSS-g++-posix -O2 -std=c++20 -Wall -Wno-missing-field-initializers -Wno-unknown-pragmas -Wno-misleading-indentation -Wno-unused-function \
  -Wno-cast-function-type -DRELEASE="$VERSION" -I"$SDK/include" -shared -static -s -o dist/TangoVR.dll src/tango.cpp \
  build/xr/src/loader/libopenxr_loader.a $(ls build/xr/src/external/jsoncpp/*.a 2>/dev/null) -lgdi32 -luser32 -ladvapi32 -lole32 -lshell32 -ldxguid -luuid -lwindowscodecs
$CROSS-gcc-posix -O2 -Wall -Wno-cast-function-type -shared -static -s -o dist/version.dll src/loader.c src/version.def
cp assets/TangoVR_arms.dat dist/
ls -l dist
