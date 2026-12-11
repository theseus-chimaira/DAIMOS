; Disk-swap MRES only; backing decoder and EXEC remain fixed.
        .text
        .globl proc_swap_reload_pure
/*
 * Recreate PURE executable text in a newly allocated process extent.
 *
 * Plain DXR2 needs only the text prefix.  Compressed DXR2 is decoded as a
 * complete initialized image and the subsequently restored swap suffix
 * overwrites all writable state, avoiding a second compressed-text decoder.
 *
 * Input: AC1 = packed backing state, AC2 = physical process base,
 *        AC3 = owning stable u-area base.
 * Return AC1 = 0 on success, -1 on backing/read/decode failure.
 */
proc_swap_reload_pure:
        add     17,[010,,010]
        movei   0,-7(17)
        hrli    0,010
        blt     0,-1(17)                ; preserve AC10..AC16
        move    10,1                    ; packed backing
        move    11,2                    ; physical base
        move    2,3                     ; owning u-area for slot bit 4
        pushj   17,proc_swap_unpack_backing
        move    12,1                    ; executable vnode
        move    13,2                    ; text words
        jumpe   13,proc_swap_reload_fail

        move    1,12
        movei   2,1                     ; DXR flags/image word
        movei   3,(17)
        movei   4,1
        pushj   17,vfs_read_words
        caie    1,1
        jrst    proc_swap_reload_fail
        move    14,(17)
        trne    14,EXEC_DXR_F_COMPRESSED
        jrst    proc_swap_reload_compressed

        move    1,12
        movei   2,3                     ; DXR2 payload offset
        move    3,11
        addi    3,EXEC_USER_ORIGIN
        move    4,13
        pushj   17,vfs_read_words
        came    1,13
        jrst    proc_swap_reload_fail
        jrst    proc_swap_reload_ok

proc_swap_reload_compressed:
        hlrz    15,14                   ; uncompressed image words
        jumpe   15,proc_swap_reload_fail
        hrlz    4,15
        move    6,11
        addi    6,EXEC_USER_ORIGIN
        hrr     4,6
        move    1,12
        movei   2,3
        setz    3,                      ; trusted immutable backing
        pushj   17,d6codec_decode_vfs_v1458
        jumpn   1,proc_swap_reload_fail
proc_swap_reload_ok:
        setz    1,
        jrst    proc_swap_reload_return
proc_swap_reload_fail:
        seto    1,
proc_swap_reload_return:
        movei   0,010
        hrli    0,-7(17)
        blt     0,016
        sub     17,[010,,010]
        popj    17,
