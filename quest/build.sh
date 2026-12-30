#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/data-root.sh
root="$PWD"
export TMPDIR="$root/.local/tmp"
export JAVA_HOME="${UT_JAVA_HOME:-$root/../rechan-quest/.toolchain/jdk/Contents/Home}"
export PATH="$JAVA_HOME/bin:$PATH"
sdk="${UT_ANDROID_SDK:-$root/../rechan-quest/.toolchain/sdk}"
ndk="$sdk/ndk/27.0.12077973/toolchains/llvm/prebuilt/darwin-x86_64"
bt="$sdk/build-tools/35.0.0"
android="$sdk/platforms/android-35/android.jar"
xr="${UT_OPENXR_SDK:-$root/../battlefront-quest3/.local/openxr-sdk}"
up="$root/.local/upstream"
src="$up/UT2004-Android-55/engine/Android/app/src/main"
apk="$up/UT2004-55.apk"
mkdir -p "$up" "$TMPDIR" build
if [[ ! -f "$apk" ]]; then
  curl -fSL https://github.com/tib-kpl/UT2004-Android/releases/download/55/UT2004-55.apk -o "$apk"
fi
echo "8504bff39c4159db7d21201ac621c68959df164d273eb2df6b954133b8921b96  $apk" | shasum -a 256 -c -
[[ -f "$up/release.tar.gz" ]] || curl -fSL https://codeload.github.com/tib-kpl/UT2004-Android/tar.gz/refs/tags/55 -o "$up/release.tar.gz"
echo "1ea363cc182767d3fc53e70af0095f86d554e7fd2719585fbe062eda77ab3499  $up/release.tar.gz" | shasum -a 256 -c -
if [[ ! -d "$src" || ! -d "$up/UT2004-Android-55/engine/Source" ]]; then
  tar -C "$up" -xzf "$up/release.tar.gz" UT2004-Android-55/engine
fi
mode=${1:---vr}
release=
if [[ "$mode" == "--release" ]]; then
    [[ -z "${UT_CALIBRATION:-}${UT_BENCHMARK:-}" ]] || { echo "Diagnostics forbidden for release" >&2; exit 1; }
    key="$root/.local/signing/release.p12"
    password="$root/.local/signing/release.pass"
    [[ -s "$key" && -s "$password" ]] || { echo "Missing release signing files in .local/signing" >&2; exit 1; }
    release=1
    mode=--vr
fi
if [[ "$mode" == "--vr" ]]; then
    if [[ -n "${UT_BENCHMARK:-}" && -n "${UT_CALIBRATION:-}" ]]; then
        echo "Choose one diagnostic build" >&2
        exit 1
    fi
    bash quest/vr/compile.sh
    python3 quest/vr/prepare.py
    bash quest/engine.sh
    javaSrc="$root/quest/vr/GameActivity.java"
    out="$root/build/UT2004-VR${UT_CALIBRATION:+-calibration}${UT_BENCHMARK:+-benchmark}.apk"
elif [[ "$mode" == "--flat" ]]; then
    javaSrc="$root/quest/GameActivity.java"
    out="$root/build/UT2004-Quest.apk"
else
    echo "Usage: bash quest/build.sh [--vr|--flat|--release]" >&2
    exit 1
fi
work=$(mktemp -d "$TMPDIR/quest.XXXXXX")
cd "$work"
mkdir -p classes res/drawable
unzip -qo "$apk" 'lib/arm64-v8a/*' 'assets/system/*'
cp "$src/res/mipmap-xxxhdpi/ic_launcher.png" res/drawable/ut.png
cp "$xr/lib/libopenxr_loader.so" lib/arm64-v8a/
if [[ "$mode" == "--vr" ]]; then
    cp "$root/build/arm64/Source/SDLLaunch/libUT2004.so" "$root/build/arm64/libscreen.so" "$root/build/arm64/_deps/sdl2-build/libSDL2.so" lib/arm64-v8a/
    "$ndk/bin/llvm-strip" --strip-unneeded lib/arm64-v8a/{libUT2004,libscreen,libSDL2}.so
    suffix=
    if [[ -n "${UT_BENCHMARK:-}" ]]; then
        sed 's/boolean BENCHMARK=false/boolean BENCHMARK=true/' "$javaSrc" > GameActivity.java
        javaSrc="$PWD/GameActivity.java"
        suffix=" benchmark"
    fi
    vr_version=55.10
    version="$vr_version VR${suffix}"
    code=5501
    if [[ -n "$release" ]]; then
        version="v${vr_version}-vr-beta"
        code=551001
        mkdir -p "$root/build/$version"
        out="$root/build/$version/UT2004-StandaloneVR-$version-arm64.apk"
    fi
    sed '/<uses-feature android:name="android.hardware.vr.headtracking"/a\
    <uses-feature android:name="oculus.software.overlay_keyboard" android:required="false"/>
' "$root/quest/AndroidManifest.xml" > VRManifest.xml
    sed "s/5501/$code/; s/versionName=\"55[.]1\"/versionName=\"${version}\"/; s/UT2004 Quest/Unreal Tournament 2004 VR${suffix}/" VRManifest.xml > AndroidManifest.xml
    if [[ -n "${UT_BENCHMARK:-}" ]]; then
        sed -i '' 's|</application>|    <profileable android:shell="true"/>\
    </application>|' AndroidManifest.xml
    fi
else
    cp "$root/quest/AndroidManifest.xml" .
    "$ndk/bin/aarch64-linux-android29-clang++" -std=c++17 -fPIC -O2 -Wall -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -I"$xr/include" "$root/quest/screen.cpp" -L"$xr/lib" -lopenxr_loader -llog -lEGL -o lib/arm64-v8a/libscreen.so
fi
javac -source 8 -target 8 -bootclasspath "$android:$bt/core-lambda-stubs.jar" -d classes "$src"/java/org/libsdl/app/*.java "$javaSrc"
jar cf code.jar -C classes .
"$bt/d8" --min-api 29 --lib "$android" code.jar
"$bt/aapt2" compile --dir res -o resources.zip
"$bt/aapt2" link --manifest AndroidManifest.xml -A assets -I "$android" -o temp.apk resources.zip
zip -q -r temp.apk classes.dex lib
"$bt/zipalign" -f 4 temp.apk aligned.apk
if [[ -n "$release" ]]; then
    "$bt/apksigner" sign --ks "$key" --ks-pass "file:$password" --v4-signing-enabled false --out "$out" aligned.apk
    "$bt/apksigner" verify --verbose --print-certs "$out"
    cd "$(dirname "$out")"
    shasum -a 256 "$(basename "$out")" > SHA256SUMS
    exit 0
fi
key="$root/.local/ut-quest.jks"
if [[ ! -f "$key" ]]; then
    keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias quest -keyalg RSA -keysize 2048 -validity 10000 -dname 'CN=UT2004 Local Debug'
fi
"$bt/apksigner" sign --ks "$key" --ks-pass pass:android --out "$out" aligned.apk
"$bt/apksigner" verify "$out"
