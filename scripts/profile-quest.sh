#!/usr/bin/env bash
# This harness only runs the explicitly installed benchmark build.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/data-root.sh
export TMPDIR="$PWD/.local/tmp"
export ADB=${ADB:-/Volumes/StandaloneVRProjects/rechan-quest/.toolchain/sdk/platform-tools/adb}
exec python3 -B quest/vr/profile_arenas.py "$@"
