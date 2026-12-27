#!/usr/bin/env bash
set -euo pipefail

# Builds the libcurl $LIBCURL from its source and installs it in .cache/libcurl, unless it is there
# already. The steps after this one find it in CMAKE_PREFIX_PATH.
case $LIBCURL in
7.87.0) sha256=ee5f1a1955b0ed413435ef79db28b834ea5f0fb7c8cfb1ce47175cc3bee08fff ;;
8.24.0) sha256=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174 ;;
*)
  echo "::error::This script has no checksum for libcurl $LIBCURL." >&2
  exit 2
  ;;
esac
prefix=$PWD/.cache/libcurl
if [[ ! -x $prefix/bin/curl ]]; then
  work=$(mktemp -d)
  archive=$work/curl.tar.xz
  curl --fail --silent --show-error --location --proto '=https' --retry 3 --max-time 120 \
    --output "$archive" "https://curl.se/download/curl-$LIBCURL.tar.xz"
  sha256sum --check <<<"$sha256  $archive"
  tar -xf "$archive" -C "$work"
  cd "$work/curl-$LIBCURL"
  # The SDK speaks HTTP/1.1 and needs none of the optional libraries.
  ./configure --prefix="$prefix" --with-openssl --enable-threaded-resolver --disable-static \
    --disable-ldap --without-libpsl --without-libidn2 --without-nghttp2 --without-brotli \
    --without-zstd
  make --jobs="$(nproc)"
  make install
fi
"$prefix/bin/curl" --version | grep "^curl $LIBCURL "
echo "CMAKE_PREFIX_PATH=$prefix" >>"$GITHUB_ENV"
