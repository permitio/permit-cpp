#!/usr/bin/env bash
set -euo pipefail

# Installs the Doxygen that writes the API reference. The packages of Ubuntu have an older one.
version=1.18.0
work=$(mktemp -d)
archive=$work/doxygen.tar.gz
curl --fail --silent --show-error --location --proto '=https' --retry 3 --max-time 120 \
  --output "$archive" \
  "https://github.com/doxygen/doxygen/releases/download/Release_${version//./_}/doxygen-$version.linux.bin.tar.gz"
sha256sum --check \
  <<<"14fa81bdc34171edb5f1f02b1d60e74802f0439b77fa44e592565d517d72df90  $archive"
tar -xzf "$archive" -C "$work"
"$work/doxygen-$version/bin/doxygen" --version
echo "$work/doxygen-$version/bin" >>"$GITHUB_PATH"
