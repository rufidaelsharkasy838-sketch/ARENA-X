#!/usr/bin/env bash
set -euo pipefail

BUILD_TYPE="${1:-Release}"
BUILD_DIR="build"

cmake -S . -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_C_COMPILER=gcc \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DARENA_X_BUILD_GUI=ON

cmake --build "$BUILD_DIR"
ctest --test-dir "$BUILD_DIR" --output-on-failure

mkdir -p benchmarks/results
"./${BUILD_DIR}/bench_arena.exe" --out "benchmarks/results/benchmark_results.csv"
