; Validate the mandatory five-word DTVOL record and zero padding.
; AC1=128-word RBN0 pointer; result 0 CLEAN, 1 DIRTY, -1 invalid.
        .text
        .globl dtfs_intent_validate
; Check the complete DTVOL identity, state, seal and zero padding; return 0
; CLEAN, 1 DIRTY, or -1 invalid.
dtfs_intent_validate:
        jumpe   1,dtfs_intent_bad
        move    2,(1)
        came    2,[0446466575400]      ; SIXBIT DTVOL
        jrst    dtfs_intent_bad
        move    3,1(1)
        jumpe   3,dtfs_intent_bad
        xor     2,3
        setcm   2,2
        came    2,2(1)                 ; full 36-bit identity check
        jrst    dtfs_intent_bad

        move    5,3(1)
        jumpe   5,dtfs_intent_seal
        came    5,[0552255225522]      ; exact WRITE_INTENT state
        jrst    dtfs_intent_bad
dtfs_intent_seal:
        move    2,(1)
        xor     2,3
        xor     2,5
        xor     2,[0246134572610]      ; independent seal salt
        setcm   2,2
        came    2,4(1)
        jrst    dtfs_intent_bad

        movei   2,5(1)
        movei   6,0173                  ; 123 zero padding words
dtfs_intent_padding:
        skipn   (2)
        jrst    dtfs_intent_next
        jrst    dtfs_intent_bad
dtfs_intent_next:
        aoj     2,
        sojg    6,dtfs_intent_padding
        jumpe   5,dtfs_intent_valid_clean
        movei   1,1
        popj    17,
dtfs_intent_valid_clean:
        setz    1,
        popj    17,
dtfs_intent_bad:
        seto    1,
        popj    17,
