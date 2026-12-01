#!/bin/sh
# Build the host component and install into the selected PDP-10 prefix.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
export PDP10_PREFIX
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR" "$PDP10_PREFIX/bin"
: "${JOBS:=2}"
case "$JOBS" in ''|*[!0-9]*|0) echo "invalid JOBS" >&2; exit 2;; esac
# Install only host tools and the distinct DAIMOS target libc.
# Kernel and boot images are built separately with make build/boot.
cd "$root"
work=$(mktemp -d "$TMPDIR/daimos-host-build-v1.XXXXXXXX")
printf 'Build directory: %s\n' "$work"
make -j"$JOBS" -C tools/host install BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX"
make -j"$JOBS" -C userland/libc install BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX" \
    CC="$PDP10_PREFIX/bin/kcc" DAS="$PDP10_PREFIX/bin/das" DARC="$PDP10_PREFIX/bin/darc"
