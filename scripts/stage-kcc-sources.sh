#!/bin/sh
# Convert the host KCC sources to native C-SIX and a native MAKEFILE.
set -eu
if [ "$#" -ne 6 ]; then
        echo 'usage: stage-kcc-sources.sh REPO OUT CSIX S6TEXT DAIMOS NATIVE' >&2
        exit 2
fi
repo=$1
out=$2
csix=$3
s6text=$4
daimos=$5
native=$6
if [ ! -f "$repo/cc.c" ] || [ ! -f "$repo/cc.h" ]; then
        echo "KCC source tree missing: $repo" >&2
        exit 1
fi
# D6FS stores four SIXBIT words per component. Check every explicit
# BUILD dependency/target and the implicit .S -> .DOBJ output before
# spending time staging sources. Host runtime output names are separate.
awk '
    /^[^#\t]/ {
        for (i = 1; i <= NF; ++i) {
            name = $i
            sub(/:$/, "", name)
            if (name !~ /^BUILD\//) continue
            sub(/^BUILD\//, "", name)
            if (name ~ /\.S$/) sub(/\.S$/, ".DOBJ", name)
            if (length(name) > 24) {
                print "Native KCC filename exceeds 24 characters: " name > "/dev/stderr"
                bad = 1
            }
        }
    }
    END { exit bad }
' "$repo/daimos.mk"
mkdir -p "$out/runtime" "$out/self/include/sys" "$out/ABI" "$out/BOOT"
for src in "$repo"/*.[chs] "$repo"/runtime/*.[cs] \
        "$repo"/self/include/*.h "$repo"/self/include/sys/*.h; do
        [ -f "$src" ] || continue
        rel=${src#"$repo"/}
        # Historical KCC uses form-feed as a page separator.  It is C
        # whitespace, but C-SIX cannot represent it; a space preserves
        # tokenization and the original physical line numbers.
        case "$src" in
        *.s)
                # DAS consumes ordinary SIXBIT S6REC, not C-SIX escapes.
                tr '\014' ' ' < "$src" | expand -t 8 | \
                    tr '[:lower:]' '[:upper:]' > "$out/$rel.ascii"
                "$s6text" --encode "$out/$rel.ascii" "$out/$rel"
                ;;
        *)
                tr '\014' ' ' < "$src" > "$out/$rel.ascii"
                "$csix" -e "$out/$rel.ascii" "$out/$rel"
                ;;
        esac
        rm -f "$out/$rel.ascii"
done
# Stage the authoritative shared inventory and native platform rules.
# Unix's platform include remains host-only. Native sees DAIMOS.MK.
sed 's/^PLATFORM ?= cross$/PLATFORM ?= daimos/' "$repo/Makefile" |         tr '[:lower:]' '[:upper:]' > "$out/MAKEFILE.ascii"
"$s6text" --encode "$out/MAKEFILE.ascii" "$out/MAKEFILE"
rm -f "$out/MAKEFILE.ascii"
# Translate portable Make recipe prefixes into native direct RUN syntax.
# Keep the authoritative daimos.mk valid for normal Unix make parsers.
awk '
    /^\t-@/ { print "> -!" substr($0, 4); next }
    /^\t@/ { print "> !" substr($0, 3); next }
    # The native S6REC dependency separator is !, not ASCII |.
    /^[^#\t].*:/ { deps = 1 }
    deps { gsub(/ [|] /, " ! "); deps = ($0 ~ /\\$/) }
    { print }
' "$repo/daimos.mk" | tr '[:lower:]' '[:upper:]' > "$out/DAIMOS.MK.ascii"
"$s6text" --encode "$out/DAIMOS.MK.ascii" "$out/DAIMOS.MK"
rm -f "$out/DAIMOS.MK.ascii"
for src in "$daimos/userland/libc/u.h" "$daimos/userland/libc/dsys.h" \
        "$daimos/system/kernel/proc/syscall.h" "$daimos/system/kernel/fs/file.h" \
        "$daimos/system/kernel/fs/vfs.h" "$daimos/system/kernel/core/kcore.h" \
        "$daimos/system/kernel/storage/storage.h" \
        "${PDP10_PREFIX:-$HOME/cross}/include/pdp10-sixbit.h"; do
        name=${src##*/}
        tr '\014' ' ' < "$src" > "$out/ABI/$name.ascii"
        "$csix" -e "$out/ABI/$name.ascii" "$out/ABI/$name"
        rm -f "$out/ABI/$name.ascii"
done
for spec in runtime/crt0.dobj:CRT0.DOBJ \
        runtime/daimos-bootstrap.dobj:BOOT.DOBJ \
        daimos-libc/libc/syscall.dobj:SYS.DOBJ \
        runtime/syscall-helpers.dobj:HELP.DOBJ \
        runtime/fp36-conversions.a:FP36.DARC \
        daimos-libc/libc/libc.a:LIBC.DARC; do
        source=${spec%%:*}
        target=${spec#*:}
        [ -s "$native/$source" ] || {
                echo "missing native KCC library: $native/$source" >&2
                exit 1
        }
        # Installed bootstrap inputs are read-only (0444).  Do not use cp:
        # overwriting a previously staged read-only output would fail.
        # install creates a writable, independently owned staging copy.
        install -m 0644 "$native/$source" "$out/BOOT/$target"
done
