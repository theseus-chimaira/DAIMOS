#!/bin/sh
# Fixed, coordinator-approved jobs. No agent-generated shell commands.
set -eu
test "$#" -eq 1
job=$1
export TMPDIR="$HOME/tmp"
root="$HOME/git/p10-native-worker-20261210-v3"
export PDP10_PREFIX="$HOME/cross-native-20261210-v3"
export DAIMOS_REPO="$root/DAIMOS"
export PATH="$PDP10_PREFIX/bin:$PATH"
if test "$(uname -o 2>/dev/null || :)" = Android; then
    JOBS=2
else
    JOBS=4
fi
export JOBS
unset CC COMPILER MAKEFLAGS MFLAGS
manifest="$root/SOURCE-MANIFEST-V3.txt"
for repo in DAIMOS daimos-testkit; do
    expected=$(awk -v repo="$repo" '$1==repo {print $2}' "$manifest")
    actual=$(git -C "$root/$repo" rev-parse HEAD)
    test -n "$expected" && test "$expected" = "$actual"
    git -C "$root/$repo" diff --quiet HEAD --
    printf 'SOURCE %s %s\n' "$repo" "$actual"
done
test -x "$PDP10_PREFIX/bin/pdp10-dec-none-gcc"
mkdir -p "$TMPDIR"
work=$(mktemp -d "$TMPDIR/kcore-worker-job-v1.XXXXXXXX")
printf 'WORKDIR %s\n' "$work"
cd "$work"
export TMPDIR="$work"
case "$job" in
    pdp6-gcc|ka10-gcc|ka10-kcc)
        machine=${job%-*}
        compiler=${job##*-}
        b="$work/build"
        mkdir "$b"
        timeout 600 make -j"$JOBS" -C "$DAIMOS_REPO/system/boot/pdp6" \
            BUILD="$b" DAIMOS_MACHINE="$machine" BOOT_PROFILE=lowmem \
            COMPILER="$compiler" BOOT=dsk ROOT=disk "$b/kcore.map" \
            </dev/null >"$work/build.log" 2>&1 || {
                rc=$?; tail -40 "$work/build.log" >&2; exit "$rc";
            }
        sha256sum "$b/kcore.dxr"
        grep -E '__kcore_low_(end|init_end)' "$b/kcore.map"
        if sh "$DAIMOS_REPO/system/boot/pdp6/image/check-kcore-32k-v1.sh" "$b/kcore.map"; then
            echo 'SIZE_GATE PASS'
        else
            echo 'SIZE_GATE FAIL (link completed; size gate not passed)'
        fi
        ;;
    primary-compiler|provider-lock|static-libgcc)
        case "$job" in
            primary-compiler) testname=daimos-primary-compiler-v326 ;;
            provider-lock)
                test -x "$PDP10_PREFIX/bin/pdp6"
                testname=daimos-provider-lock-native-v327 ;;
            static-libgcc) testname=daimos-gcc-static-libgcc-v102 ;;
        esac
        timeout 600 sh "$root/daimos-testkit/tests/validation/$testname.sh" </dev/null
        ;;
    *) echo "Unsupported worker job: $job" >&2; exit 2 ;;
esac
