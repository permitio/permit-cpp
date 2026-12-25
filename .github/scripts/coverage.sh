#!/usr/bin/env bash
set -euo pipefail

# Runs the tests with GCC and requires that they reach the lines of src/. Generated files do not
# count.
minimum_percent=95
# A report that misses files has fewer lines than this one. Raise it when the SDK grows.
minimum_lines=3500

cmake --preset coverage
cmake --build --preset coverage --parallel 4
ctest --preset coverage --stop-on-failure

# A template has its lines once for each type. With --merge-lines they count once.
summary=build/coverage/coverage.json
gcovr --root . --filter 'src/' --exclude 'src/generated/' --merge-lines \
  --gcov-executable "gcov-${CXX##*-}" --json-summary "$summary" --txt - build/coverage
jq --exit-status --argjson lines "$minimum_lines" --argjson percent "$minimum_percent" '
  if .line_total < $lines then
    "Only \(.line_total) lines were measured, and \($lines) are the least.\n" | halt_error
  elif .line_percent < $percent then
    "The tests reach \(.line_percent) % of the lines, and \($percent) % are the least.\n"
    | halt_error
  else
    "The tests reach \(.line_percent) % of \(.line_total) lines."
  end' "$summary"
