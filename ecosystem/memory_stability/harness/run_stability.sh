#!/bin/sh
set -eu
# Rebuild A/B from clean copies of ecosystem/src plus the harness files.
# A = raw prev_out store (baseline), B = clamp_fixed(out, -1, +1) in organism_store_prev_out.
# Usage: ./run_stability.sh <repo_src_dir> <work_dir> [ticks=1000000]
SRC=${1:?repo src dir}; WORK=${2:?work dir}; TICKS=${3:-1000000}
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WORK"; mkdir -p "$WORK"
cp -r "$SRC" "$WORK/srcA"; cp -r "$SRC" "$WORK/srcB"
for v in A B; do
  cp "$HERE/stability_diag.h" "$HERE/stability_diag.cpp" "$WORK/src$v/"
  cp "$HERE/main_host.cpp" "$WORK/src$v/main_host.cpp"
  cp "$HERE/brain.cpp" "$WORK/src$v/brain.cpp"
done
cp "$HERE/organism_A.cpp" "$WORK/srcA/organism.cpp"
cp "$HERE/organism_B.cpp" "$WORK/srcB/organism.cpp"
for v in A B; do
  (cd "$WORK/src$v" && g++ -O2 -std=c++17 -Wall -Wextra -Wpedantic -I. \
    main_host.cpp world.cpp organism.cpp evolution.cpp genome.cpp brain.cpp plasticity.cpp stability_diag.cpp \
    -o "$WORK/task115_$v" -lm)
done
for v in A B; do for s in 12345 23456 34567; do
  d="$WORK/${v}_seed$s"; mkdir -p "$d"
  (cd "$d" && "$WORK/task115_$v" --seed="$s" --world-seed=1000 --log=1 \
    --run-id="${v}_seed$s" --variant="$v" --ticks="$TICKS" > main.csv)
done; done
echo "done: $WORK"
