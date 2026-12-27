#!/usr/bin/env bash
set -euo pipefail

# Publishes the release of the tag $TAG with the files in dist/. A second run finishes what the first
# one began. A published release never changes.
fail() {
  echo "::error::$1"
  exit 1
}
scripts=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
version=${TAG#v}
notes=$(bash "$scripts/release-notes.sh" "$version")
(cd dist && sha256sum --check SHA256SUMS)

commit=$(gh api "repos/$GITHUB_REPOSITORY/commits/tags/$TAG" --jq .sha)
if [[ $commit != "$GITHUB_SHA" ]]; then
  fail "The tag $TAG is at $commit now, and this run built $GITHUB_SHA."
fi

releases=$(gh api --paginate "repos/$GITHUB_REPOSITORY/releases?per_page=100" --jq '.[]')
drafts=$(jq -r --arg tag "$TAG" 'select(.tag_name == $tag) | .draft' <<<"$releases")
if [[ $drafts == *false* ]]; then
  echo "$TAG is published already."
  exit
fi
if [[ -n $drafts ]]; then
  # Nobody has seen the draft of a run that stopped halfway, and it may lack a file.
  gh release delete "$TAG" --repo "$GITHUB_REPOSITORY" --yes
fi

# The draft gets all its files first, because nobody can add one to a published release.
gh release create "$TAG" "dist/permit-cpp-$version.tar.gz" dist/SHA256SUMS \
  --repo "$GITHUB_REPOSITORY" --draft --verify-tag --title "$version" --notes-file - <<<"$notes"
gh release edit "$TAG" --repo "$GITHUB_REPOSITORY" --draft=false --latest
echo "Published $TAG."
