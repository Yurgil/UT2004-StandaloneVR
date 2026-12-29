#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
source scripts/data-root.sh
root=$PWD
export TMPDIR="$root/.local/tmp"
sdk="${UT_ANDROID_SDK:-$root/../rechan-quest/.toolchain/sdk}"
export PATH="$sdk/cmake/3.22.1/bin:$PATH"
eng="$root/.local/upstream/UT2004-Android-55/engine"
cd "$eng"
build="$root/build/arm64"
# These two Karma files passed fixed-step KTrace comparisons on Quest 3.
# Keep the upstream -O0 pin everywhere else, including the inertia tensor code.
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
 -DCMAKE_TOOLCHAIN_FILE="$sdk/ndk/27.0.12077973/build/cmake/android.toolchain.cmake" \
 -DANDROID_PLATFORM=android-29 -DANDROID_ABI=arm64-v8a -DANDROID_STL=c++_shared \
 '-DUE_KARMA_O2_FILES=^(keaMatrix_PcSparse_vanilla|IxSphylPrimitives)[.]c$' \
 '-DUE_KARMA_O2_OPTIONS=-O2;-ffp-contract=on;-fwrapv;-fno-strict-aliasing' \
 -DFETCHCONTENT_SOURCE_DIR_METOOLKITKARMADECOMP="$PWD/Deps/metoolkit-karma-decomp" \
 -DFETCHCONTENT_SOURCE_DIR_SDL2="$PWD/Deps/SDL2" -DFETCHCONTENT_SOURCE_DIR_GL4ES="$PWD/Deps/gl4es" \
 -DFETCHCONTENT_SOURCE_DIR_OPENALSOFT="$PWD/Deps/openal-soft" -DFETCHCONTENT_SOURCE_DIR_ETCPAK="$PWD/Deps/etcpak" \
 -DFETCHCONTENT_SOURCE_DIR_ASTCENC="$PWD/Deps/astc-encoder" -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$build" --target SDLLaunch -j${JOBS:-8}
