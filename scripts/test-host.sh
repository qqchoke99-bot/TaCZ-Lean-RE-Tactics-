#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CXX=${CXX:-c++}
OUT=${TMPDIR:-/tmp}/tacz-lean-host-test
"$CXX" -std=c++20 -Wall -Wextra -Werror -pedantic \
  -I"$ROOT/include" -I"$ROOT/src" \
  "$ROOT/tests/lean_math_test.cpp" "$ROOT/src/LeanState.cpp" -o "$OUT"
"$OUT"
rm -f "$OUT"
