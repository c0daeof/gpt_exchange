#!/bin/sh
set -eu
# Reproduce Task 11.4 diagnostics from a clean copy of ecosystem/src.
# Usage: ./run_diagnostics.sh <ecosystem_src_dir> <out_dir> [seeds...]
SRC=${1:?src dir}
OUT=${2:?out dir}
shift 2
SEEDS=${*:-"12345 23456 34567"}
mkdir -p "$OUT"
cp "$SRC"/*.cpp "$SRC"/*.h "$OUT"/ 2>/dev/null || true
cp memory_diag.h memory_diag.cpp main_host_diag.cpp "$OUT"/
g++ -O2 -std=c++17 -Wall -Wextra -Wpedantic -I"$OUT" \
  "$OUT"/main_host_diag.cpp "$OUT"/world.cpp "$OUT"/organism.cpp \
  "$OUT"/evolution.cpp "$OUT"/genome.cpp "$OUT"/brain.cpp \
  "$OUT"/plasticity.cpp "$OUT"/memory_diag.cpp -o "$OUT"/task114_diag -lm
for s in $SEEDS; do
  mkdir -p "$OUT/seed_$s"
  (cd "$OUT/seed_$s" && ../task114_diag --seed="$s" --world-seed=1000 --log=1 --run-id="diag_seed$s" > main.csv)
done
