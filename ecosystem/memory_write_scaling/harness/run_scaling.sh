#!/bin/sh
set -eu
# Usage: ./run_scaling.sh <clean_src_dir> <work_dir> [ticks=100000]
SRC=${1:?src dir}; WORK=${2:?work dir}; TICKS=${3:-100000}
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WORK"; mkdir -p "$WORK/src"
cp -r "$SRC"/* "$WORK/src/"
cp "$HERE/memory_scale_diag.h" "$HERE/memory_scale_diag.cpp" "$WORK/src/"
cp "$HERE/main_host_diag.cpp" "$WORK/src/main_host.cpp"
cp "$HERE/brain_diag.cpp" "$WORK/src/brain.cpp"
cp "$HERE/organism_scaled_write.cpp" "$WORK/src/organism.cpp"
mkdir -p "$WORK/bin"
for pair in "A 1" "B 8" "C 16" "D 32" "E 64"; do
  set -- $pair; v=$1; d=$2
  (cd "$WORK/src" && g++ -O2 -std=c++17 -Wall -Wextra -Wpedantic -I. \
    -DMEMORY_WRITE_DIVISOR=$d main_host.cpp world.cpp organism.cpp evolution.cpp \
    genome.cpp brain.cpp plasticity.cpp memory_scale_diag.cpp -o "$WORK/bin/sim_$v" -lm)
done
for pair in "A 1" "B 8" "C 16" "D 32" "E 64"; do
  set -- $pair; v=$1; d=$2
  for s in 12345 23456 34567; do
    dir="$WORK/${v}_seed${s}_r1"; mkdir -p "$dir"
    (cd "$dir" && "$WORK/bin/sim_$v" --seed="$s" --world-seed=1000 --log=1 \
      --run-id="${v}_seed${s}_r1" --variant="$v" --divisor="$d" --ticks="$TICKS" > main.csv)
  done
done
echo "done: $WORK"
