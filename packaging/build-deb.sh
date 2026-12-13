#!/bin/sh
# Builds tidemark_<version>_<arch>.deb inside a clean Debian container, so the
# binary links against Debian's Qt and OpenSSL rather than the host's.
#   packaging/build-deb.sh            # Debian 13 (trixie)
#   DEBIAN_IMAGE=ubuntu:25.04 packaging/build-deb.sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
IMAGE="${DEBIAN_IMAGE:-docker.io/library/debian:trixie}"
ENGINE="$(command -v podman || command -v docker)"
OUT="$ROOT/packaging/out"
mkdir -p "$OUT"

"$ENGINE" run --rm -v "$ROOT:/src:ro" -v "$OUT:/out" "$IMAGE" sh -euc '
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends build-essential debhelper devscripts fakeroot \
      qt6-base-dev qt6-base-dev-tools qt6-declarative-dev libqt6sql6-sqlite libssl-dev qmake6 pkgconf ca-certificates >/dev/null
  mkdir -p /build && cp -r /src /build/tidemark && cd /build/tidemark
  rm -rf build debian && cp -r packaging/debian debian
  dpkg-buildpackage -b -us -uc
  cp ../tidemark_*.deb /out/
  ls -la /out
'
echo "Built: $(ls "$OUT"/*.deb)"
