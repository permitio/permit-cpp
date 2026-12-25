#!/usr/bin/env bash
set -euo pipefail

# Installs what the build and the tests need on Linux: the compiler in CXX, the headers of libcurl
# unless LIBCURL names another place, the command openssl, and the locale de_DE.UTF-8.
libcurl=${LIBCURL:-system}
if ((EUID == 0)); then sudo=(); else sudo=(sudo); fi

# Adds the packages of the LLVM project, because Ubuntu does not have this Clang.
add_llvm() {
  local key
  key=$(mktemp)
  curl --fail --silent --show-error --proto '=https' --retry 3 --max-time 60 --output "$key" \
    https://apt.llvm.org/llvm-snapshot.gpg.key
  sha256sum --check <<<"8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d  $key"
  "${sudo[@]}" install -D --mode=0644 "$key" /etc/apt/keyrings/llvm.asc
  printf 'deb [signed-by=/etc/apt/keyrings/llvm.asc] %s %s main\n' \
    "https://apt.llvm.org/$1/" "llvm-toolchain-$1-$2" |
    "${sudo[@]}" tee /etc/apt/sources.list.d/llvm.list
}

# shellcheck source=/dev/null
source /etc/os-release
case $ID in
alpine)
  # The C library of Alpine takes the name of any locale, so there is none to install.
  apk add --no-cache cmake curl-dev g++ make openssl python3
  ;;
rocky)
  dnf install --assumeyes --setopt=install_weak_deps=False \
    cmake diffutils gcc-c++ glibc-langpack-de gzip jq kernel-headers make openssl perl-core \
    pkgconf-pkg-config python3.11 tar unzip xz zip
  ;;
debian | ubuntu)
  packages=(ca-certificates cmake locales make openssl python3)
  if [[ $libcurl == system ]]; then
    packages+=(libcurl4-openssl-dev)
  else
    packages+=(libssl-dev xz-utils zlib1g-dev)
  fi
  case $CXX in
  g++*) packages+=("$CXX") ;;
  clang++-23)
    add_llvm "$VERSION_CODENAME" 23
    packages+=(clang-23 libclang-rt-23-dev)
    ;;
  clang++-*) packages+=("clang-${CXX##*-}") ;;
  *)
    echo "::error::This script cannot install the compiler $CXX." >&2
    exit 2
    ;;
  esac
  "${sudo[@]}" apt-get update
  "${sudo[@]}" apt-get install --yes --no-install-recommends "${packages[@]}"
  "${sudo[@]}" localedef --inputfile=de_DE --charmap=UTF-8 de_DE.UTF-8
  if [[ $VERSION_ID == 22.04 ]]; then
    # The image also has a newer CMake, and this one is the oldest that the SDK supports.
    /usr/bin/cmake --version | grep '^cmake version 3\.22\.'
    echo /usr/bin >>"$GITHUB_PATH"
  fi
  ;;
*)
  echo "::error::This script does not know the system $ID." >&2
  exit 2
  ;;
esac
