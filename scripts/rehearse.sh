#!/usr/bin/env bash
set -euo pipefail

# Installs an archive of the SDK in every way that a customer can, and runs the first example of the
# README with each. Without an archive, it builds the one of the last commit. It changes nothing
# outside dist/, and publishes nothing.
#
#   bash scripts/rehearse.sh [dist/permit-cpp-1.0.0.tar.gz]
if (($# > 0)); then
  archive=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
fi
cd "$(dirname "${BASH_SOURCE[0]}")/.."
if (($# == 0)); then
  bash scripts/build_archive.sh
  read -r _ archive <dist/SHA256SUMS
  archive=dist/$archive
fi
for way in fetch package vcpkg; do
  python3 -B scripts/consumer.py "$way" "$archive"
done
python3 -B scripts/consumer.py registry
