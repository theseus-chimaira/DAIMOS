; Shared native PDP-6/KA10 pathname walker. file.c is the C reference.
; AC10..16 are preserved across provider calls, including sleeping I/O.
; One 18-word workspace per recursive level serves the name, stat and
; symlink target in sequence. None of those three objects overlap in
; lifetime. Pos and next vnode are separate; no static scratch storage.
        .text
        .globl file_lookup_path
        .globl file_parent_path

file_lookup_path:
        move    5,2
        movei   6,0
        jrst    file_walk_start_v20261210_1
file_parent_path:
        jumpe   3,kret_neg1
        move    5,2
        move    6,3
file_walk_start_v20261210_1:
        move    3,vfs_namespace_root
        skipn   7,file_table
        jrst    file_walk_depth_v20261210_1
        skipe   7,-1(7)
        move    3,7
file_walk_depth_v20261210_1:
        push    17,[0]
        movei   4,(17)
        pushj   17,file_walk_at_v20261210_1
        sub     17,kconst_1_1
        popj    17,

; Private ABI: path=1, start=3, depthp=4, nodep=5, leaf=6 (0=lookup).
; Frame: saved 10..16, 18 scratch words, pos, next.
file_walk_at_v20261210_1:
        jumpe   1,kret_neg1
        jumpe   5,kret_neg1
        move    7,(1)
        jumple  7,kret_neg1
        caile   7,0146
        jrst    kret_neg1
        add     17,[033,,033]
        movei   0,-032(17)
        hrli    0,10
        blt     0,-024(17)
        move    10,1                   ; path
        move    11,3                   ; current directory
        move    12,4                   ; shared symlink depth
        move    13,5                   ; output vnode pointer
        move    14,6                   ; optional output leaf
        move    16,7                   ; path character count
        movei   2,0
        pushj   17,file_path_char
        caie    1,017
        jumpn   11,file_walk_relative_v20261210_1
        move    11,vfs_namespace_root
file_walk_relative_v20261210_1:
        setzm   -1(17)                 ; component cursor
file_walk_component_v20261210_1:
        move    1,10
        movei   2,-1(17)
        movei   3,-023(17)
        pushj   17,file_component
        jumpl   1,file_walk_fail_v20261210_1
        jumpn   1,file_walk_access_v20261210_1
        jumpn   14,file_walk_fail_v20261210_1
        jrst    file_walk_publish_v20261210_1
file_walk_access_v20261210_1:
        move    1,11
        movei   2,1
        pushj   17,file_check_access
        jumpn   1,file_walk_fail_v20261210_1
        movei   15,0                   ; last parent component?
        jumpe   14,file_walk_classify_v20261210_1
        move    3,-1(17)
        caml    3,16
        movei   15,1
file_walk_classify_v20261210_1:
        movei   1,-023(17)
        movsi   2,0160000
        movei   3,1
        pushj   17,vfs_name_is6
        jumpn   1,file_walk_dot_v20261210_1
        movei   1,-023(17)
        movsi   2,0161600
        movei   3,2
        pushj   17,vfs_name_is6
        jumpn   1,file_walk_parent_v20261210_1
        jumpn   15,file_walk_leaf_v20261210_1
        move    1,11
        movei   2,-023(17)
        movei   3,(17)
        pushj   17,vfs_lookup
        jumpn   1,file_walk_fail_v20261210_1
        move    1,(17)
        movei   2,-023(17)             ; name dead, reuse as stat
        pushj   17,vfs_stat
        jumpn   1,file_walk_fail_v20261210_1
        move    3,-023(17)
        caie    3,6                    ; VFS_TYPE_SYMLINK
        jrst    file_walk_next_v20261210_1
        move    3,(12)
        cain    3,010                  ; eight links per whole walk
        jrst    file_walk_fail_v20261210_1
        move    15,-020(17)            ; stat.size_words
        cail    15,2
        caile   15,022                 ; 18 words
        jrst    file_walk_fail_v20261210_1
        move    1,(17)
        movei   2,0
        movei   3,-023(17)             ; stat dead, reuse as target
        move    4,15
        pushj   17,vfs_read_words
        came    1,15
        jrst    file_walk_fail_v20261210_1
        move    4,-023(17)
        jumple  4,file_walk_fail_v20261210_1
        caile   4,0146
        jrst    file_walk_fail_v20261210_1
        addi    4,5
        idivi   4,6                    ; positive count, signed divide
        aoj     4,
        came    4,15
        jrst    file_walk_fail_v20261210_1
        aos     (12)
        movei   1,-023(17)
        move    3,11
        move    4,12
        movei   5,(17)
        movei   6,0
        pushj   17,file_walk_at_v20261210_1
        jrst    file_walk_checked_next_v20261210_1
file_walk_dot_v20261210_1:
        jumpn   15,file_walk_fail_v20261210_1
        jrst    file_walk_component_v20261210_1
file_walk_parent_v20261210_1:
        jumpn   15,file_walk_fail_v20261210_1
        move    1,11
        movei   2,(17)
        pushj   17,vfs_parent
file_walk_checked_next_v20261210_1:
        jumpn   1,file_walk_fail_v20261210_1
file_walk_next_v20261210_1:
        move    11,(17)
        jrst    file_walk_component_v20261210_1
file_walk_leaf_v20261210_1:
        movem   11,(13)
        move    3,14
        hrli    3,-023(17)
        blt     3,4(14)
        jrst    file_walk_ok_v20261210_1
file_walk_publish_v20261210_1:
        movem   11,(13)
file_walk_ok_v20261210_1:
        movei   1,0
        jrst    file_walk_return_v20261210_1
file_walk_fail_v20261210_1:
        seto    1,
file_walk_return_v20261210_1:
        sub     17,[024,,024]          ; discard twenty local words
        jrst    kret_restore7_v20261211_31
