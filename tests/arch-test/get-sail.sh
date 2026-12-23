#!/usr/bin/env bash
# Downloads the Sail model of RISC-V (https://github.com/riscv/sail-riscv),
# which computes the expected results of the architecture tests (generate.py), into
# tools/sail.

set -euo pipefail

# The framework only accepts one version (REQUIRED_SAIL_VERSION in
# riscv-arch-test/framework/src/act/config.py)
VERSION="0.17.1"
ARCHIVE="sail-riscv-Linux-x86_64.tar.gz"
SHA256="840cc6e51834ad9ef2906bb96f948aee6d5e18ddbe6d40fc30310c58b9d8893d"
URL="https://github.com/riscv/sail-riscv/releases/download/$VERSION/$ARCHIVE"

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)
DEST="$(dirname "$(dirname "$SCRIPT_DIR")")/tools/sail"

if [[ -x "$DEST/bin/sail_riscv_sim" && "$("$DEST/bin/sail_riscv_sim" --version)" == "$VERSION" ]]; then
    echo "Sail $VERSION is already in $DEST"
    exit 0
fi

TMP=$(mktemp -d)
trap 'rm -rf "${TMP:?}"' EXIT
curl --fail --location --retry 3 --silent --show-error --output "$TMP/$ARCHIVE" "$URL"
echo "$SHA256  $TMP/$ARCHIVE" | sha256sum --check --quiet
mkdir "$TMP/sail"
tar -xf "$TMP/$ARCHIVE" -C "$TMP/sail" --strip-components=1

rm -rf "${DEST:?}"
mv "$TMP/sail" "$DEST"
echo "Sail $VERSION installed in $DEST"
