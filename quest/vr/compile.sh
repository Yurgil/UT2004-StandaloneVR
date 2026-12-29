#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
export TMPDIR="$PWD/.local/tmp"
ndk="${UT_ANDROID_SDK:-$PWD/../rechan-quest/.toolchain/sdk}/ndk/27.0.12077973/toolchains/llvm/prebuilt/darwin-x86_64"
xr="${UT_OPENXR_SDK:-$PWD/../battlefront-quest3/.local/openxr-sdk}"
mkdir -p build/arm64
"$ndk/bin/aarch64-linux-android29-clang++" ${UT_CALIBRATION:+-DUT_CALIBRATION} ${UT_BENCHMARK:+-DUT_BENCHMARK} -std=c++17 -fPIC -O2 -Wall -shared -static-libstdc++ -Wl,-soname,libscreen.so,-z,max-page-size=16384 -I"$xr/include" quest/vr/runtime.cpp -L"$xr/lib" -lopenxr_loader -llog -lEGL -lGLESv3 -o build/arm64/libscreen.so
