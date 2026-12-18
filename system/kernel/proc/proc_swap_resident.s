; Shared PDP-6/KA10 native resident swap metadata operations.
; C references: vm_pdp6_swap.c and proc_pure_attach.c.
; Storage service owns the nonresident physical release and publishes
; RESIDENT before this leaf retires the backing metadata.
        .text
        .globl proc_swap_detach
        .globl proc_swap_attach
        .globl proc_swap_records
        .globl proc_swap_blocks_used
        .globl proc_storage_runtime

; Retire executable backing metadata only after the selected service successfully releases any nonresident owner.
proc_swap_detach:
        push    17,10
        push    17,11
        push    17,12
        move    10,1                   ; slot
        move    11,1
        lsh     11,1
        add     11,1
        add     11,proc_table          ; stable process descriptor
        move    4,proc_swap_records
        add     4,1
        move    12,(4)                 ; original backing state
        movei   2,0
        pushj   17,proc_storage_expect
        jumpe   1,swap_detach_clear
        move    1,10
        move    2,11
        move    3,12
        pushj   17,proc_swap_term
        jumpn   1,swap_detach_fail
swap_detach_clear:
        add     10,proc_swap_records
        setzm   (10)
        move    4,(11)
        trnn    4,0400000              ; HAS_UAREA
        jrst    swap_detach_stage
        hlrz    4,4
        setzm   0506(4)
        hrloi   6,0760777              ; preserve non-executable credentials
        andm    6,066(4)
swap_detach_stage:
        ldb     4,[POINT 3,2(11),2]
        caie    4,1                    ; SIDL only
        jrst    swap_detach_return
        movei   6,035
        andcam  6,2(11)
swap_detach_return:
        pop     17,12
        pop     17,11
        pop     17,10
        popj    17,                    ; AC1 already zero on success
swap_detach_fail:
        seto    1,
        jrst    swap_detach_return

; int proc_swap_attach(slot,backing,text_words,flags)
; Validate every field and the published mount before touching metadata.
; The DTFS/D6FS admission call must precede all owner publication.
proc_swap_attach:
        ldb     5,[POINT 6,2,5]        ; provider 4..7
        cail    5,4
        caile   5,7
        jrst    kret_neg1
        ldb     6,[POINT 6,2,11]       ; public mount ID
        jumpe   6,kret_neg1
        skipge  vfs_mount_limit       ; unsigned limit, as in C reference
        jrst    swap_attach_mount
        camle   6,vfs_mount_limit
        jrst    kret_neg1
swap_attach_mount:
        ldb     7,[POINT 6,2,17]       ; local kind = 1 + provider parity
        move    0,5
        andi    0,1
        aoj     0,
        came    7,0
        jrst    kret_neg1
        skipn   7,vfs_mount_root_base
        jrst    kret_neg1
        add     7,6
        move    7,-1(7)
        xor     7,2
        tlne    7,0777700              ; same provider AND mount
        jrst    kret_neg1
        tdne    4,[-2]                 ; only PURE flag
        jrst    kret_neg1
        trnn    4,1
        movei   3,0
        jumpl   3,kret_neg1
        caile   3,037777
        jrst    kret_neg1
        cail    5,5
        cail    5,7
        jrst    swap_attach_pack
        ; The existing admission ABI preserves AC2..AC5. Only the
        ; slot in AC1 needs saving. No metadata has been published yet.
        push    17,1
        move    1,2
        pushj   17,vfs_dtfs_owner_admit
        move    5,1
        pop     17,1
        jumpn   5,kret_neg1
swap_attach_pack:
        ldb     6,[POINT 6,2,11]
        soj     6,                     ; zero-based mount
        lsh     3,026                  ; PURE text length
        hrri    3,(2)                  ; full eighteen-bit backing index
        move    7,6
        andi    7,017
        lsh     7,022
        ior     3,7                    ; complete packed backing record
        lsh     2,-036                 ; original provider
        move    0,2
        lsh     0,2                    ; SIDL provider identity
        trne    6,020
        tro     0,1
        lsh     2,034                  ; u-area provider identity
        trne    6,020
        tlo     2,01000
        move    5,1
        lsh     5,1
        add     5,1
        add     5,proc_table
        move    7,(5)
        trnn    7,0400000              ; HAS_UAREA
        jrst    swap_attach_no_uarea
        hlrz    7,7
        move    4,066(7)
        tlz     4,017000
        ior     4,2
        movem   4,066(7)
        ldb     7,[POINT 3,2(5),2]
        caie    7,1                    ; SIDL also stages the identity
        jrst    swap_attach_publish
        jrst    swap_attach_stage
swap_attach_no_uarea:
        ldb     7,[POINT 3,2(5),2]
        caie    7,1
        jrst    kret_neg1
swap_attach_stage:
        move    4,2(5)
        trz     4,035
        ior     4,0
        movem   4,2(5)
swap_attach_publish:
        add     1,proc_swap_records
        movem   3,(1)
        jrst    kret_zero

        .bss
; Pointer to KINIT-allocated per-slot swap/backing records.
proc_swap_records:
        .block 1
; Current count of BACKSTORE blocks allocated to process swap runs.
proc_swap_blocks_used:
        .block 1
; Pointer and slot count for the authoritative packed two-bit storage-mode map.
proc_storage_runtime:
        .block 2
        .text
