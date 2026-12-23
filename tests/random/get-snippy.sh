#!/usr/bin/env bash
# Downloads llvm-snippy (https://github.com/syntacore/snippy), the generator of
# the random programs (difftest.py), into tools/snippy.

set -euo pipefail

VERSION="3.0"
ARCHIVE="snippy-x86_64-linux-ubuntu.tar.xz"
SHA256="18ea7ee6194f152597bf0bbacdfaba5be64485c5dfb533dbf723f3fec2d0aedb"
URL="https://github.com/syntacore/snippy/releases/download/snippy-$VERSION/$ARCHIVE"

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
DEST="$(dirname "$(dirname "$SCRIPT_DIR")")/tools/snippy"

if [[ -f "$DEST/version" && "$(cat "$DEST/version")" == "$VERSION" ]]; then
    echo "llvm-snippy $VERSION is already in $DEST"
    exit 0
fi

TMP=$(mktemp -d)
trap 'rm -rf "${TMP:?}"' EXIT
curl --fail --location --retry 3 --silent --show-error --output "$TMP/$ARCHIVE" "$URL"
echo "$SHA256  $TMP/$ARCHIVE" | sha256sum --check --quiet
tar -xf "$TMP/$ARCHIVE" -C "$TMP"

# snippy starts the ld.lld next to it, which needs libxml2.so.2. Newer
# distributions do not have it: use the system's lld there.
if ! "$TMP/bin/ld.lld" --version &>/dev/null; then
    if ! LLD=$(command -v ld.lld); then
        >&2 echo "Error: the ld.lld of the release does not run here, and there is none in PATH (install lld)"
        exit 1
    fi
    ln -sf "$LLD" "$TMP/bin/ld.lld"
fi

mkdir -p "$DEST"
rm -rf "${DEST:?}/bin" "${DEST:?}/share"
mv "$TMP/bin" "$TMP/share" "$DEST/"
echo "$VERSION" > "$DEST/version"
echo "llvm-snippy $VERSION installed in $DEST"
