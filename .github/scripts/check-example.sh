#!/usr/bin/env bash
set -euo pipefail

# Use a standalone consumer to catch missing headers, link dependencies or exported targets.
mkdir -p build/example
fence="\`\`\`"
sed -n "/^${fence}cpp$/,/^$fence$/{/^$fence/!p;}" README.md >build/example/main.cpp
sed -n "/^${fence}cmake$/,/^$fence$/{/^$fence/!p;}" README.md >build/example/CMakeLists.txt
if [[ ! -s build/example/main.cpp || ! -s build/example/CMakeLists.txt ]]; then
  echo "::error::The README needs a C++ example and a CMake project."
  exit 1
fi
cmake -S build/example -B build/example-out -G Ninja \
  -DPermit_DIR="$RUNNER_TEMP/install/lib/cmake/Permit" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build build/example-out --parallel 2

# Exercise only the documented missing-configuration path, without contacting Permit.
unset PERMIT_API_KEY PERMIT_PROJECT_ID PERMIT_ENVIRONMENT_ID PERMIT_USER_ID
status=0
build/example-out/read-user || status=$?
if [[ $status != 2 ]]; then
  echo "::error::Expected exit 2 without configuration, got $status."
  exit 1
fi
