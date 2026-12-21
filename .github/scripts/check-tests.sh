#!/usr/bin/env bash
set -euo pipefail

report=${1:?Usage: check-tests.sh JUNIT.xml}
# Node nests suites. CTest reports one executable even when individual Qt cases were skipped.
# Qt counts initialization and cleanup as tests. Require at least one additional pass.
if ! yq -p=xml -o=json '.' "$report" | jq -e '
  if has("testsuites") then
    [.testsuites | .. | objects | .testcase // empty] | flatten
    | length > 0 and all(.[]; has("+@name")
        and ((has("skipped") or has("failure") or has("error")) | not))
  else
    "Totals: ([3-9]|[1-9][0-9]+) passed, 0 failed, 0 skipped, 0 blacklisted" as $summary
    | .testsuite
    | (.["+@tests"] | tonumber) as $total
    | $total > 0 and .["+@skipped"] == "0" and .["+@failures"] == "0"
    and (.["+@disabled"] // "0") == "0" and (.["+@errors"] // "0") == "0"
    and ([.testcase] | flatten | length) == $total
    and all([.testcase] | flatten[];
      .["+@status"] == "run" and .failure == null
      and (.["system-out"] | test($summary)))
  end
' >/dev/null; then
  echo "::error::Expected a complete, nonempty JUnit report with no failures or skips."
  exit 1
fi
