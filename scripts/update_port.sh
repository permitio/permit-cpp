#!/usr/bin/env bash
set -euo pipefail

# Writes a released version into the port of vcpkg in ports/, and lists it in versions/. Run it after
# the release, on a new branch, and commit the three files that it stages. See PUBLISHING.md.
#
#   bash scripts/update_port.sh 1.0.0
cd "$(dirname "${BASH_SOURCE[0]}")/.."
fail() {
  echo "::error::$1" >&2
  exit 1
}
version=${1:-}
if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  fail 'Give a released version, such as 1.2.3, without a v.'
fi
port=permitio-permit-cpp
name=permit-cpp-$version.tar.gz
history=versions/p-/$port.json
baseline=versions/baseline.json

if [[ -e $history ]] && jq -e --arg version "$version" \
  'any(.versions[]; .version == $version)' "$history" >/dev/null; then
  fail "$history has $version already. A listed version never changes."
fi

work=$(mktemp -d)
curl --fail --silent --show-error --location --proto '=https' --retry 3 --max-time 120 \
  --output "$work/$name" \
  "https://github.com/permitio/permit-cpp/releases/download/v$version/$name"
gh release verify-asset "v$version" "$work/$name" --repo permitio/permit-cpp
read -r sha512 _ < <(cmake -E sha512sum "$work/$name")

sed "s/SHA512 [0-9a-f]*/SHA512 $sha512/" "ports/$port/portfile.cmake" >"$work/portfile.cmake"
cat "$work/portfile.cmake" >"ports/$port/portfile.cmake"
jq --arg version "$version" '.version = $version | del(."port-version")' \
  "ports/$port/vcpkg.json" >"$work/vcpkg.json"
cat "$work/vcpkg.json" >"ports/$port/vcpkg.json"
git add "ports/$port"

# vcpkg reads the port from this tree, which the commit will have.
tree=$(git write-tree --prefix="ports/$port/")
mkdir -p "$(dirname "$history")"
if [[ ! -e $history ]]; then echo '{"versions": []}' >"$history"; fi
jq --arg tree "$tree" --arg version "$version" \
  '.versions |= [{"git-tree": $tree, version: $version, "port-version": 0}] + .' \
  "$history" >"$work/history.json"
cat "$work/history.json" >"$history"
jq --arg port "$port" --arg version "$version" \
  '.default[$port] = {baseline: $version, "port-version": 0}' "$baseline" >"$work/baseline.json"
cat "$work/baseline.json" >"$baseline"
git add "$history" "$baseline"
echo "The port has $version. Commit it, and open a pull request."
