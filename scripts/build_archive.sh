#!/usr/bin/env bash
set -euo pipefail

# Builds the archive of a release from the last commit: dist/permit-cpp-<version>.tar.gz, and its
# checksum in dist/SHA256SUMS. Two builds of one commit have the same bytes.
cd "$(dirname "${BASH_SOURCE[0]}")/.."
fail() {
  echo "::error::$1" >&2
  exit 1
}

version=$(git show HEAD:include/permit/version.h |
  sed -n 's/^#define PERMIT_VERSION "\([0-9]*\.[0-9]*\.[0-9]*\)"$/\1/p')
if [[ -z $version ]]; then
  fail 'include/permit/version.h needs a line such as #define PERMIT_VERSION "1.2.3".'
fi
name=permit-cpp-$version

# Git gives each file the time of the commit, no owner and a fixed order.
pack() {
  git -c tar.umask=0022 archive --format=tar --prefix="$name/" HEAD CMakeLists.txt LICENSE NOTICE \
    README.md cmake include src third_party | gzip -9n
}
mkdir -p dist
pack >"dist/$name.tar.gz"
if ! pack | cmp - "dist/$name.tar.gz"; then
  fail 'Two builds of the archive differ.'
fi

# The sources are in the archive by their kind. Any other file has to be in the list.
sources='^(include/permit|src)/(.*/)?([^/]+\.(cpp|h|cmake)|CMakeLists\.txt)$'
files=$(tar -tzf "dist/$name.tar.gz" | sed -n "s|^$name/\(.*[^/]\)$|\1|p" | grep -Ev "$sources" |
  LC_ALL=C sort)
if ! diff scripts/archive-files.txt - <<<"$files"; then
  fail 'The archive has other files than the sources and scripts/archive-files.txt.'
fi

# On Windows, CMake ends the line with a carriage return, which would belong to the name.
(cd dist && cmake -E sha256sum "$name.tar.gz" | tr -d '\r' >SHA256SUMS)
echo "Built dist/$name.tar.gz"
