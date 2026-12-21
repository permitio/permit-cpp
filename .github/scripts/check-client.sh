#!/usr/bin/env bash
set -euo pipefail

# The original OpenAPI document is absent. Compare this reviewed snapshot by name and content.
export LC_ALL=C
manifest=.openapi-generator/FILES
baseline=.openapi-generator/client.sha256
shopt -s nullglob
files=(client/OAI*.cpp client/OAI*.h)
if ((${#files[@]} == 0)); then
  echo "::error::No generated C++ sources found."
  exit 1
fi
if ! grep -E '^client/OAI[^/]+\.(cpp|h)$' "$manifest" | sort |
  diff -u - <(printf '%s\n' "${files[@]}" | sort); then
  echo "::error::The generated C++ file list differs from $manifest."
  exit 1
fi
digest=$(sha256sum "${files[@]}" | sha256sum | cut -d ' ' -f 1)
case ${1:-} in
--write) printf '%s\n' "$digest" >"$baseline" ;;
'')
  if [[ ! -s $baseline || $digest != "$(cat "$baseline")" ]]; then
    echo "::error::The generated client changed. Review the diff before updating $baseline."
    exit 1
  fi
  ;;
*)
  echo "Usage: check-client.sh [--write]" >&2
  exit 2
  ;;
esac
echo "Verified ${#files[@]} generated C++ files."
