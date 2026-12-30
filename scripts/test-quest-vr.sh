#!/usr/bin/env bash
# Standalone contracts. No installation, headset or game data needed.
set -euo pipefail
cd "$(dirname "$0")/.."
export TMPDIR="$PWD/.local/tmp"
mkdir -p "$TMPDIR" build

sdk="${UT_ANDROID_SDK:-$PWD/../rechan-quest/.toolchain/sdk}"
ndk="$sdk/ndk/27.0.12077973/toolchains/llvm/prebuilt/darwin-x86_64/sysroot/usr/include"
xr="${UT_OPENXR_SDK:-$PWD/../battlefront-quest3/.local/openxr-sdk}/include"
cxx=(-std=c++17 -isystem "$(xcrun --show-sdk-path)/usr/include/c++/v1")
for suite in space combat-vr wheel aim menu edit stats index-pool vertex-stream texture-stages static plain-fields; do
    clang++ "${cxx[@]}" -Wall -Wextra -Werror "quest/vr/test-$suite.cpp" -o "build/test-$suite"
    "build/test-$suite"
done
clang -std=gnu11 -Wall -Wextra -Werror quest/vr/test-program-cache.c -o build/test-program-cache
build/test-program-cache
if [[ -f .local/upstream/UT2004-Android-55/engine/Deps/gl4es/src/gl/fpe_shader.c ]]; then
    python3 -B quest/vr/test-shader.py
fi
python3 -B quest/vr/test-profile.py
clang++ "${cxx[@]}" -O1 -ffunction-sections -Wl,-dead_strip -Iquest/vr -Iquest/vr/tests \
    -I"$xr" -idirafter "$ndk" quest/vr/tests/xr.cpp -o build/test-xr
build/test-xr
