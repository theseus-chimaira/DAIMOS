; Append at most count 9-bit bytes, always terminate. A zero count
; cannot change a valid destination string; return immediately.
        .text
        .globl strncat
strncat:
        jumpe 3,strncat_done_v2
        move 4,1
        add 4,[0110000,,0]
strncat_seek_v2:
        ildb 5,4
        jumpn 5,strncat_seek_v2
        add 4,[0110000,,0]
        add 2,[0110000,,0]
strncat_copy_v2:
        ildb 5,2
        idpb 5,4
        jumpe 5,strncat_done_v2
        sojg 3,strncat_copy_v2
        setz 5,
        idpb 5,4
strncat_done_v2:
        popj 17,
