#!/usr/bin/env bash
set -euo pipefail

# Installs libcurl with vcpkg for $TRIPLET, in the version that .github/vcpkg/vcpkg.json pins. The
# steps after this one find it in CMAKE_PREFIX_PATH, and Windows also finds its DLL.
here=$PWD
root=${VCPKG_INSTALLATION_ROOT:-}
if command -v cygpath >/dev/null; then
  here=$(cygpath --mixed "$here")
  root=$(cygpath --mixed "$root")
fi
prefix=$here/.cache/vcpkg/installed/$TRIPLET
manifest=$here/.github/vcpkg
export VCPKG_DEFAULT_BINARY_CACHE=$here/.cache/vcpkg/archives VCPKG_DISABLE_METRICS=1
mkdir -p "$VCPKG_DEFAULT_BINARY_CACHE"

# The images of GitHub have vcpkg, and a container does not.
if [[ -z $root ]]; then
  root=$(mktemp -d)
  git init --quiet "$root"
  git -C "$root" fetch --quiet --depth=1 https://github.com/microsoft/vcpkg \
    "$(jq -r '."builtin-baseline"' "$manifest/vcpkg.json")"
  git -C "$root" checkout --quiet FETCH_HEAD
  "$root/bootstrap-vcpkg.sh" -disableMetrics
fi

"$root/vcpkg" install --triplet="$TRIPLET" --x-manifest-root="$manifest" \
  --x-install-root="${prefix%/*}"
echo "CMAKE_PREFIX_PATH=$prefix" >>"$GITHUB_ENV"
# Only Windows needs this folder, for the DLL. The image of Rocky Linux sets no PATH, and there GitHub
# would leave this folder as the only one.
if command -v cygpath >/dev/null; then
  echo "$prefix/bin" >>"$GITHUB_PATH"
fi
