; Native 9-bit concatenation. As in TENEX string routines, prime
; the byte pointers once, then use ILDB/IDPB rather than LDB/IBP.
        .text
        .globl strcat
strcat:
        move 3,1
        add 3,[0110000,,0]
strcat_seek_v2:
        ildb 4,3
        jumpn 4,strcat_seek_v2
        add 3,[0110000,,0]
        add 2,[0110000,,0]
strcat_copy_v2:
        ildb 4,2
        idpb 4,3
        jumpn 4,strcat_copy_v2
        popj 17,
