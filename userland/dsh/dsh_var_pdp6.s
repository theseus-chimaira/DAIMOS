; dsh_var_pdp6.s -- compact packed, heap-backed DSH variables.
; One word per descriptor: LH occupancy/export and two seven-bit lengths;
; RH payload pointer. Zero is free. Lengths are 0..64.
; Payload stores the used SIXBIT name words followed by value words.
; The same heap also owns transient wide argument arrays.
; AC1..AC7 scratch, AC10..AC15 callee-preserved.
        .text
        .globl dsh_var_set
        .globl dsh_var_view
        .globl dsh_var_unset
        .globl dsh_heap_alloc
        .globl dsh_heap_free

; Quotient AC6 = ceiling(AC6/6), remainder AC7 overwritten.
dv_words:
        addi    6,5
        idivi   6,6
        popj    17,

; Compare slot AC5 to name AC11, returning AC1 boolean.
dv_nameeq:
        hlrz    2,0(5)
        andi    2,0177
        came    2,0(11)
         jrst   dv_ne_no
        move    6,2
        pushj   17,dv_words
        hrrz    4,0(5)
        movei   7,1
 dv_ne_loop:
        move    2,4
        add     2,7
        move    3,11
        add     3,7
        move    2,-1(2)
        came    2,0(3)
         jrst   dv_ne_no
        caige   7,0(6)
         aoja   7,dv_ne_loop
        movei   1,1
        popj    17,
 dv_ne_no:
        setz    1,
        popj    17,

; Copy as many packed payload words as the source length requires.
; AC5 base pointer, AC2 destination word offset, AC3 source s6.
dv_copy_in:
        move    6,0(3)
        pushj   17,dv_words
        movei   7,0
 dv_ci_loop:
        caml    7,6
         popj   17,
        move    4,3
        add     4,7
        move    1,1(4)
        move    4,5
        add     4,2
        add     4,7
        movem   1,0(4)
        aoja    7,dv_ci_loop

; Common slot search: state AC10, name AC11. AC5 returns matching
; slot or first free slot, or zero when full. AC14/15 are scratch.
        .ifdef DSH_SPARSE
; AC3 nonzero admits a new chunk, only for assignment and LOCAL.
; Chunks never move or disappear while LOCAL frames borrow slots.
dv_find:
        push    17,12
        push    17,13
        move    13,3
        setz    12,
        setz    15,
dvf_chunk:
        move    1,12
        lsh     1,-1
        add     1,10
        move    5,0(1)
        trnn    12,1
         hlrz   5,5
        andi    5,0777777
        jumpe   5,dvf_missing
        movei   14,020(5)
dvf_sparse_loop:
        skipn   0(5)
         jrst   dvf_sparse_free
        pushj   17,dv_nameeq
        jumpn   1,dvf_sparse_done
dvf_sparse_next:
        addi    5,1
        camge   5,14
         jrst   dvf_sparse_loop
        addi    12,1
        caige   12,4
         jrst   dvf_chunk
dvf_first:
        move    5,15
dvf_sparse_done:
        pop     17,13
        pop     17,12
        popj    17,
dvf_sparse_free:
        skipn   15
         move   15,5
        jrst    dvf_sparse_next
dvf_missing:
        jumpn   15,dvf_first
        jumpe   13,dvf_first
        movei   1,020
        pushj   17,dsh_heap_alloc
        move    5,1
        jumpe   5,dvf_sparse_done
        ; Allocator payload is not necessarily zero. Publish only after
        ; initializing all descriptors in the newly owned extent.
        move    2,5
        movei   3,020(5)
dvf_clear:
        setzm   0(2)
        addi    2,1
        camge   2,3
         jrst   dvf_clear
        move    1,12
        lsh     1,-1
        add     1,10
        trne    12,1
         jrst   dvf_right
        hrlm    5,0(1)
        jrst    dvf_sparse_done
dvf_right:
        hrrm    5,0(1)
        jrst    dvf_sparse_done
        .else
dv_find:
        move    5,10
        movei   14,0100(10)
        setz    15,
dvf_flat_loop:
        skipn   0(5)
         jrst   dvf_flat_free
        pushj   17,dv_nameeq
        jumpn   1,dvf_flat_done
dvf_flat_next:
        addi    5,1
        camge   5,14
         jrst   dvf_flat_loop
        move    5,15
dvf_flat_done:
        popj    17,
dvf_flat_free:
        skipn   15
         move   15,5
        jrst    dvf_flat_next

        .endif

; struct dsh_var *dsh_var_slot(state,name)
; Requires a validated nonempty name. Hidden locals count as occupied.
        .globl dsh_var_slot
dsh_var_slot:
        push    17,10
        push    17,11
        push    17,14
        push    17,15
        move    10,1
        move    11,2
        .ifdef DSH_SPARSE
        movei   3,1
        .endif
        pushj   17,dv_find
        move    1,5
        pop     17,15
        pop     17,14
        pop     17,11
        pop     17,10
        popj    17,

; int dsh_var_set(state,name,value,exported)
        .globl dsh_var_set_counted
; Both entry types have the same native length+packed-payload layout.
dsh_var_set_counted:
dsh_var_set:
        push    17,10
        push    17,11
        push    17,12
        push    17,13
        push    17,14
        push    17,15
        move    10,1
        move    11,2
        move    12,3
        move    13,4
        skipn   10
         jrst   dvs_fail
        skipn   11
         jrst   dvs_fail
        skipn   12
         jrst   dvs_fail
        skipn   0(11)
         jrst   dvs_fail
        move    1,0(11)
        caile   1,0100
         jrst   dvs_fail
        move    1,0(12)
        caile   1,0100
         jrst   dvs_fail
        ; Preserve the public export convention for any positive value.
        jumple 13,dvs_find
        movei   13,1
dvs_find:
        .ifdef DSH_SPARSE
        movei   3,1
        .endif
        pushj   17,dv_find
        jumpe   5,dvs_fail
        move    14,5
        jrst    dvs_store

; int dsh_var_shadow(slot,name,value)
; Caller has validated lengths, chosen slot and retained its old
; descriptor. Same allocator and packed copy; old payload stays owned
; by the LOCAL frame. Failure leaves the descriptor unchanged.
        .globl dsh_var_shadow
dsh_var_shadow:
        push    17,10
        push    17,11
        push    17,12
        push    17,13
        push    17,14
        push    17,15
        move    14,1
        move    11,2
        move    12,3
        movei   13,2
dvs_store:
; Allocate replacement before freeing old storage.  This also supports
; setting a variable to a value expanded from its current payload.
        move    6,0(11)
        pushj   17,dv_words
        push    17,6
        move    6,0(12)
        pushj   17,dv_words
        pop     17,1
        add     1,6
        pushj   17,dsh_heap_alloc
        skipn   1
         jrst   dvs_fail
        move    15,1
        move    5,14
        ; Mode 2 is private to the LOCAL entry. Preserve the old extent.
        hrrz    2,0(5)
        move    1,0(5)
        caie    13,2
         jrst   dvs_ordinary
        setz    2,
        move    1,[0040000000000]
dvs_ordinary:
        push    17,2
        tlz     1,0537777               ; retain export and local flags
        hrri    1,0
        jumpl   13,dvs_meta
        tlz     1,0200000
        caie    13,1
         jrst   dvs_meta
        tlo     1,0200000
 dvs_meta:
        move    2,0(12)
        lsh     2,7
        ior     2,0(11)
        lsh     2,022                   ; lengths into LH
        ior     1,2
        tlo     1,0400000
        hrr     1,15                    ; publish payload pointer in RH
        movem   1,0(5)
        move    5,15
        setz    2,
        move    3,11
        pushj   17,dv_copy_in
        move    6,0(11)
        pushj   17,dv_words
        move    2,6
        move    3,12
        pushj   17,dv_copy_in
        pop     17,1
        pushj   17,dsh_heap_free
        setz    1,
        jrst    dvs_done
 dvs_fail:
        seto    1,
 dvs_done:
        pop     17,15
        pop     17,14
        pop     17,13
        pop     17,12
        pop     17,11
        pop     17,10
        popj    17,

; const kword_t *dsh_var_view(state,name,lenp)
; Borrow only the used packed value words. The caller owns lenp.
dsh_var_view:
        push    17,10
        push    17,11
        push    17,12
        push    17,14
        push    17,15
        move    10,1
        move    11,2
        move    12,3
        .ifdef DSH_SPARSE
        setz    3,
        .endif
        pushj   17,dv_find
        jumpe   5,dvg_absent
        skipn   0(5)
         jrst   dvg_absent
        hlrz    1,0(5)
        trne    1,0100000
         jrst   dvg_absent
        move    6,1
        andi    6,0177
        lsh     1,-7
        andi    1,0177
        movem   1,0(12)
        pushj   17,dv_words
        hrrz    1,0(5)
        add     1,6
        jrst    dvg_done
dvg_absent:
        setzm   0(12)
        setz    1,
dvg_done:
        pop     17,15
        pop     17,14
        pop     17,12
        pop     17,11
        pop     17,10
        popj    17,

; int dsh_var_unset(state, name)
dsh_var_unset:
        push    17,10
        push    17,11
        push    17,14
        push    17,15
        move    10,1
        move    11,2
        .ifdef DSH_SPARSE
        setz    3,
        .endif
        pushj   17,dv_find
        jumpe   5,dvu_absent
        skipn   0(5)
         jrst   dvu_absent
 dvu_found:
        move    1,0(5)
        tlne    1,040000                 ; local slot/name stay reserved
         jrst   dvu_local
        hrrz    1,1
        setzm   0(5)                    ; clear ownership and metadata
        pushj   17,dsh_heap_free
        jrst    dvu_done
 dvu_local:
        tlz     1,0200000                ; hidden local never exported
        tlo     1,0100000
        movem   1,0(5)
dvu_absent:
 dvu_done:
        pop     17,15
        setz    1,
        pop     17,14
        pop     17,11
        pop     17,10
        popj    17,
