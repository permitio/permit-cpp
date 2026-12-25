#!/usr/bin/env bash
set -euo pipefail

# Chooses the rows of .github/build-rows.json that this run builds. A pull request builds one row for
# each system, and main builds all of them.
rows=$(jq -c --arg event "$GITHUB_EVENT_NAME" '
  [.[] | select($event != "pull_request" or ."pull-request") | del(."pull-request")]
' .github/build-rows.json)
echo "rows=$rows" >>"$GITHUB_OUTPUT"
jq -r '.[].name' <<<"$rows"
