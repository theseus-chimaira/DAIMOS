#!/bin/sh
# Build the host component and install into the selected PDP-10 prefix.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
case "$PDP10_PREFIX" in /*) ;; *) PDP10_PREFIX="$PWD/$PDP10_PREFIX" ;; esac
export PDP10_PREFIX
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR"
. "$root/install-priv.sh"
: "${JOBS:=2}"
case "$JOBS" in ''|*[!0-9]*|0) echo "invalid JOBS" >&2; exit 2;; esac
# Install only DAIMOS-specific helpers and the distinct target libc.
# The canonical daimos-tools installation is a prerequisite.
# Kernel and boot images are built separately with make build/boot.
cd "$root"
work=$(mktemp -d "$TMPDIR/daimos-host-build.XXXXXXXX")
printf 'Build directory: %s\n' "$work"
make -j"$JOBS" -C tools/host build BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX"
make -j"$JOBS" -C userland/libc build BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX" \
    CC="$PDP10_PREFIX/bin/kcc" DAS="$PDP10_PREFIX/bin/das" DARC="$PDP10_PREFIX/bin/darc"
p10_install_select "$PDP10_PREFIX/bin" "$PDP10_PREFIX/bin/mkauxstore" \
    "$PDP10_PREFIX/bin/mkdtfs" "$PDP10_PREFIX/bin/csix" "$PDP10_PREFIX/lib/libc.a" "$PDP10_PREFIX/lib/libsys.a"
p10_install_run make -C tools/host install-built BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX"
p10_install_run make -C userland/libc install-built BUILD_ROOT="$work" PDP10_PREFIX="$PDP10_PREFIX"
