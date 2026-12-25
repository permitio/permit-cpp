#!/usr/bin/env bash
set -euo pipefail

# Finds the release that GitHub marks as "Latest", and checks that its tag is still the released one.
tag=$(gh release view --repo "$GITHUB_REPOSITORY" --json tagName --jq .tagName)
if [[ ! $tag =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo "::error::The latest release is '$tag', which is no version of the SDK."
  exit 1
fi
gh release verify "$tag" --repo "$GITHUB_REPOSITORY"
echo "tag=$tag" >>"$GITHUB_OUTPUT"
