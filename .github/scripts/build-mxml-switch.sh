#!/bin/bash
# Build and install mxml for Nintendo Switch homebrew.
#
# devkitPro packages mxml only for PowerPC (ppc-mxml), not for Switch, so
# fceugx's Switch build has to provide it. This mirrors the ppc-mxml PKGBUILD
# (same version and checksum) but builds only the static library; the mxml
# test and doc tools are not needed and are not cross-linked.
#
# Used by CI, and runnable locally from a devkitPro MSYS2 / Linux shell:
#   bash .github/scripts/build-mxml-switch.sh
set -euo pipefail

VERSION=3.3.1
SHA256=0c663ed1fe393b5619f80101798202eea43534abd7c8aff389022fd8c1dacc32
URL="https://github.com/michaelrsweet/mxml/releases/download/v${VERSION}/mxml-${VERSION}.tar.gz"

DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
# switchvars.sh sets PORTLIBS_PREFIX, PATH, CFLAGS/CPPFLAGS/LDFLAGS for aarch64-none-elf
source "$DEVKITPRO/switchvars.sh"

if [ -f "$PORTLIBS_PREFIX/lib/libmxml.a" ] && [ -f "$PORTLIBS_PREFIX/include/mxml.h" ]; then
	echo "mxml already installed in $PORTLIBS_PREFIX"
	exit 0
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"

curl -fL --retry 5 --retry-delay 5 -o mxml.tar.gz "$URL"
echo "$SHA256  mxml.tar.gz" | sha256sum -c -
tar xzf mxml.tar.gz
cd "mxml-${VERSION}"

./configure --prefix="$PORTLIBS_PREFIX" --host=aarch64-none-elf \
	--disable-shared --enable-static --disable-threads
make libmxml.a

install -d "$PORTLIBS_PREFIX/lib/pkgconfig" "$PORTLIBS_PREFIX/include"
install -m 644 libmxml.a "$PORTLIBS_PREFIX/lib/libmxml.a"
install -m 644 mxml.h "$PORTLIBS_PREFIX/include/mxml.h"
install -m 644 mxml.pc "$PORTLIBS_PREFIX/lib/pkgconfig/mxml.pc"
install -Dm 644 LICENSE "$PORTLIBS_PREFIX/licenses/switch-mxml/LICENSE"
echo "Installed mxml ${VERSION} to $PORTLIBS_PREFIX"
