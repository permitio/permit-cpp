#!/usr/bin/env bash
set -euo pipefail

# Downloads the release $TAG as anybody can, compares it with the files in dist/ that this run
# tested, and checks both signatures: the one of GitHub on the release, and ours on the archive.
version=${TAG#v}
name=permit-cpp-$version.tar.gz
address=https://github.com/$GITHUB_REPOSITORY/releases/download/$TAG
downloaded=$(mktemp -d)
for file in "$name" SHA256SUMS; do
  curl --fail --silent --show-error --location --proto '=https' --max-time 120 \
    --retry 5 --retry-all-errors --output "$downloaded/$file" "$address/$file"
  if ! cmp "$downloaded/$file" "dist/$file"; then
    echo "::error::The published $file is not the one that this run tested."
    exit 1
  fi
done

if ! gh release verify "$TAG" --repo "$GITHUB_REPOSITORY"; then
  echo '::error::GitHub did not sign the release. Are immutable releases on? See PUBLISHING.md.'
  exit 1
fi
gh release verify-asset "$TAG" "$downloaded/$name" --repo "$GITHUB_REPOSITORY"
gh attestation verify "$downloaded/$name" --repo "$GITHUB_REPOSITORY" \
  --signer-workflow "$GITHUB_REPOSITORY/.github/workflows/publish.yml" --source-ref "refs/tags/$TAG"

python3 -B scripts/consumer.py fetch "dist/$name" --url "$address/$name"
