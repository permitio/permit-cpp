#!/usr/bin/env bash
set -euo pipefail

# Runs each fuzz target for SECONDS_EACH seconds, from the inputs in fuzz/corpus.
cmake --preset fuzz
cmake --build --preset fuzz --parallel 4
for source in fuzz/*.cpp; do
  name=$(basename "$source" .cpp)
  found=build/fuzz/found/$name
  mkdir -p "$found"
  "build/fuzz/fuzz/fuzz_$name" -max_total_time="$SECONDS_EACH" -print_final_stats=1 \
    -artifact_prefix=build/fuzz/ "$found" "fuzz/corpus/$name"
done
