#!/usr/bin/env bash
set -euo pipefail

# Builds the SDK as C++$STANDARD with warnings as errors, runs all tests, and builds the project of
# a customer with it in three ways. CXX or CMAKE_GENERATOR names the compiler, and CMAKE_PREFIX_PATH
# the place of libcurl if it is not the one of the system.
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
# CMake takes an empty one for a name.
if [[ -z ${CXX:-} ]]; then unset CXX; fi
if [[ -z ${CMAKE_GENERATOR:-} ]]; then unset CMAKE_GENERATOR; fi
here=$PWD
if command -v cygpath >/dev/null; then here=$(cygpath --mixed "$here"); fi

# Builds the folder $1 in $2 and runs its tests. More arguments go to CMake.
build_and_test() {
  cmake -S "$1" -B "$2" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD="$STANDARD" "${@:3}"
  cmake --build "$2" --config Release --parallel 4
  ctest --test-dir "$2" --build-config Release --output-on-failure --no-tests=error \
    --stop-on-failure
}

if [[ $(uname) == Darwin ]]; then /opt/homebrew/bin/python3 -B tests/conformance/repeat.py; fi
build_and_test . build/ci -DPERMIT_WERROR=ON

cmake --install build/ci --config Release --prefix build/installed
for file in LICENSE NOTICE; do
  cmake -E compare_files "$file" "build/installed/share/licenses/permit/$file"
done
build_and_test tests/consumer build/consumer/package -DPERMIT_FROM=package \
  -DPermit_ROOT="$here/build/installed"

build_and_test tests/consumer build/consumer/folder -DPERMIT_FROM=folder -DPERMIT_FOLDER="$here"

bash scripts/build_archive.sh
read -r sha256 archive <dist/SHA256SUMS
build_and_test tests/consumer build/consumer/archive -DPERMIT_FROM=archive \
  -DPERMIT_URL="$here/dist/$archive" -DPERMIT_SHA256="$sha256"

cmake --install build/consumer/archive --config Release --prefix build/consumer/installed
installed=$(ls build/consumer/installed)
if [[ $installed != bin ]]; then
  echo "The project of a customer installs more than its own program: $installed" >&2
  exit 1
fi
