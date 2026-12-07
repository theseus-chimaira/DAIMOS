; Copy at most count 9-bit characters; pad remaining bytes with NUL.
; A zero count touches neither input nor output.
        .text
        .globl strncpy
strncpy:
        jumpe 3,strncpy_done_v2
        move 4,1
        add 2,[0110000,,0]
        add 4,[0110000,,0]
strncpy_copy_v2:
        ildb 5,2
        jumpe 5,strncpy_pad_v2
        idpb 5,4
        sojg 3,strncpy_copy_v2
        popj 17,
strncpy_pad_v2:
        idpb 5,4
        sojg 3,strncpy_pad_v2
strncpy_done_v2:
        popj 17,
