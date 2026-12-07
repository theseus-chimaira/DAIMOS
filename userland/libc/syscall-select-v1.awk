# Select independent syscall veneers from the authoritative syscall.s.
# Only global dsys_ labels, straight-line instructions ending in POPJ,
# declarations and comments are admitted. Reject a changed source layout
# rather than silently dropping a dependency or a new entry point.
BEGIN {
    n = split(names, requested, /[ \t]+/)
    if (!n) bad = 1
    for (i = 1; i <= n; ++i) {
        if (requested[i] !~ /^dsys_[a-z0-9_]+$/ || wanted[requested[i]]++)
            bad = 1
    }
    print "; Generated syscall subset; do not edit."
    print "        .text"
}
/^[ \t]*($|;)/ { next }
/^[ \t]*\.text[ \t]*$/ { next }
/^[ \t]*\.globl[ \t]+dsys_[a-z0-9_]+[ \t]*$/ {
    if (declared[$2]++) bad = 1
    if ($2 in wanted) print
    next
}
/^dsys_[a-z0-9_]+:/ {
    if (active && !returned) bad = 1
    active = $0
    sub(/:.*/, "", active)
    if (defined[active]++ || !(active in declared)) bad = 1
    returned = 0
    rest = $0
    sub(/^[^:]+:[ \t]*/, "", rest)
    if (rest != "" && rest !~ /^(move|movei|uuo)[ \t]+/)
        bad = 1
    if (active in wanted) print
    next
}
/^[ \t]+(move|movei|uuo|popj)[ \t]+/ {
    if (!active || returned) bad = 1
    if ($1 == "popj") {
        if ($2 != "17,") bad = 1
        returned = 1
    }
    if (active in wanted) print
    next
}
{ bad = 1 }
END {
    if (!active || !returned) bad = 1
    for (name in declared) if (!(name in defined)) bad = 1
    for (name in wanted) if (!(name in defined)) bad = 1
    if (bad) {
        print "syscall-select: invalid source or selection" > "/dev/stderr"
        exit 1
    }
}
