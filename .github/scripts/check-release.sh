#!/usr/bin/env bash
set -euo pipefail

# Checks that this commit can be released as the version that it declares. A release also has to
# agree with its tag. A rehearsal is a manual run without a tag. It changes nothing.
fail() {
  echo "::error::$1"
  exit 1
}
scripts=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

# CMake reads the version from the same line.
version=$(sed -n 's/^#define PERMIT_VERSION "\(.*\)"$/\1/p' include/permit/version.h)
number='(0|[1-9][0-9]*)'
if [[ ! $version =~ ^$number\.$number\.$number$ ]]; then
  fail "include/permit/version.h needs a version such as 1.2.3, and has '$version'."
fi

case $GITHUB_EVENT_NAME in
push)
  if [[ $GITHUB_REF != "refs/tags/v$version" ]]; then
    fail "The tag is ${GITHUB_REF#refs/tags/}, but include/permit/version.h has $version."
  fi
  ;;
workflow_dispatch) ;;
*) fail "A release cannot start from a $GITHUB_EVENT_NAME event." ;;
esac

if ! git merge-base --is-ancestor "$GITHUB_SHA" origin/main; then
  fail "The commit $GITHUB_SHA is not on main."
fi

bash "$scripts/release-notes.sh" "$version" >/dev/null

checks=$(gh api \
  "repos/$GITHUB_REPOSITORY/commits/$GITHUB_SHA/check-runs?check_name=CI&filter=latest")
if ! jq -e '[.check_runs[] | select(.app.slug == "github-actions")]
  | length > 0 and all(.[]; .conclusion == "success")' <<<"$checks" >/dev/null; then
  fail "The check CI has not passed on $GITHUB_SHA. Wait for it or fix it, then run this again."
fi

echo "version=$version" >>"$GITHUB_OUTPUT"
echo "This commit can be released as $version."
