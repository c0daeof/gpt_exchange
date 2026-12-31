#!/bin/sh
set -eu
# Rebuild and run the Task 13 retention harness.
# Genomes are read from harness/genomes_selected.bin (extracted from Task 12 C/D 100k checkpoints).
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$(cd "$HERE/.." && pwd)
g++ -O2 -std=c++17 -Wall -Wextra -Wpedantic \
  -I/workspaces/the_colony/ecosystem/src \
  "$HERE/retention_harness.cpp" -o /tmp/task13_retention -lm
cd "$OUT"
/tmp/task13_retention --genomes="$HERE/genomes_selected.bin" --log=1
python3 "$HERE/analyze_retention.py"
