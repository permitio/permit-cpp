#!/usr/bin/env bash
set -euo pipefail

# Builds the site with the guides and the API reference in build/reference with Doxygen. A warning
# is an error, such as the one about a public name without a text or a link that leads nowhere.
cd "$(dirname "${BASH_SOURCE[0]}")/.."
version=$(sed -n 's/^#define PERMIT_VERSION "\(.*\)"$/\1/p' include/permit/version.h)
mkdir -p build
# These settings are the ones that CI depends on. All others are in docs/Doxyfile.
printf '%s\n' '@INCLUDE = docs/Doxyfile' "PROJECT_NUMBER = $version" 'OUTPUT_DIRECTORY = build' \
  'GENERATE_HTML = YES' 'HTML_OUTPUT = reference' 'WARN_AS_ERROR = FAIL_ON_WARNINGS' | doxygen -
if [[ ! -s build/reference/index.html ]]; then
  echo '::error::Doxygen wrote no build/reference/index.html.' >&2
  exit 1
fi
echo 'Built build/reference/index.html'
