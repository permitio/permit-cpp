#!/usr/bin/env bash
set -euo pipefail

prefix="$RUNNER_TEMP/install"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_COMPILE_WARNING_AS_ERROR=ON -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_AUTOGEN_PARALLEL=2
cmake --build build --parallel 2
cmake --install build --prefix "$prefix"
for file in lib/libclient.a include/OAIHttpRequest.h lib/cmake/Permit/PermitConfig.cmake; do
  if [[ ! -s $prefix/$file ]]; then
    echo "::error::Missing or empty SDK file $file after installation."
    exit 1
  fi
done
