#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

resolve_ndk() {
    if [ -n "${ANDROID_NDK_ROOT:-}" ]; then printf '%s\n' "$ANDROID_NDK_ROOT"; return; fi
    if [ -n "${ANDROID_NDK_HOME:-}" ]; then printf '%s\n' "$ANDROID_NDK_HOME"; return; fi

    for sdk in "${ANDROID_SDK_ROOT:-}" "${ANDROID_HOME:-}" "$HOME/Android/Sdk"; do
        [ -n "$sdk" ] || continue
        [ -d "$sdk/ndk" ] || continue
        candidate=$(find "$sdk/ndk" -mindepth 1 -maxdepth 1 -type d -print 2>/dev/null | sort -V | tail -n 1)
        if [ -n "$candidate" ]; then printf '%s\n' "$candidate"; return; fi
    done
}

NDK_ROOT=$(resolve_ndk || true)
if [ -z "$NDK_ROOT" ] || [ ! -f "$NDK_ROOT/build/cmake/android.toolchain.cmake" ]; then
    echo "Android NDK not found. Install r27c or r28c and set ANDROID_NDK_ROOT/ANDROID_NDK_HOME (or ANDROID_SDK_ROOT)." >&2
    exit 2
fi

CMAKE=${CMAKE:-cmake}
GENERATOR=${CMAKE_GENERATOR:-Ninja}
if ! command -v "$CMAKE" >/dev/null 2>&1; then
    echo "CMake 3.22 or newer is required (set CMAKE to its executable if needed)." >&2
    exit 2
fi
if [ "$GENERATOR" = Ninja ] && ! command -v ninja >/dev/null 2>&1; then
    echo "Ninja is required for the selected CMake generator; install Ninja or set CMAKE_GENERATOR." >&2
    exit 2
fi

BUILD_DIR="$ROOT/build/android-arm64-v8a"
OUT_DIR="$ROOT/build"

set -- -S "$ROOT" -B "$BUILD_DIR" -G "$GENERATOR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$NDK_ROOT/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-28 \
    -DANDROID_STL=c++_shared \
    -DTACZLEAN_BUILD_TESTS=OFF

if [ -n "${PRELOADER_ANDROID_ROOT:-}" ]; then
    set -- "$@" -DPRELOADER_ANDROID_ROOT="$PRELOADER_ANDROID_ROOT"
fi

"$CMAKE" "$@"
"$CMAKE" --build "$BUILD_DIR" --config Release --parallel "${BUILD_JOBS:-2}"

LIBRARY="$BUILD_DIR/libTaczLeanRE.so"
if [ ! -f "$LIBRARY" ]; then
    echo "Expected native library was not produced: $LIBRARY" >&2
    exit 1
fi

python3 "$ROOT/scripts/package_levipack.py" \
    --library "$LIBRARY" \
    --output "$OUT_DIR/TaCZ-Lean-RE-Tactics.levipack"
