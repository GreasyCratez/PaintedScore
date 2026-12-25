#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export MPC_PLUGIN_FOLDER="$PWD/build/fixtures"
arm="build/GreasyCratez - VST - Painted Score/VST/painted-score-arm32.so"
readelf --dyn-syms -W "$arm" >build/imports.txt
if grep -E ' (fstat|stat|lstat|__fxstat|__xstat)' build/imports.txt; then exit 1; fi
echo 'PASS ARM32 libc import check'
# The folder walk needs a drive called Documents. Run tools/run_tests.py first: it makes the fixtures.
rm -rf build/drives && mkdir -p build/drives && cp -r build/fixtures/Documents build/drives/
g++ -O1 -g -std=c++17 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -DSCORE_DRIVE_ROOT='"build/drives"' -Isrc -I../../framework tests/score_test.cpp -ldl -o build/score_sanitized
./build/score_sanitized
echo "== all Linux checks passed"
