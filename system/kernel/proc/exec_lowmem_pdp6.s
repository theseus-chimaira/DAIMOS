/**
 * @file exec_lowmem_pdp6.s
 * @brief Compact destructive low-memory EXEC retry for the PDP-6.
 *
 * The ordinary EXEC path remains transactional: it loads a staged VM before
 * destroying the current one.  A 32K machine may not have enough free core
 * for both images.  exec_load_process() reports EXEC_LOAD_NOMEM before it has
 * attached swap backing and after rolling back any new RT reservation.  This
 * helper then copies the already-validated bounded EXEC launch block into
 * kernel-dynamic core, releases the old image, and retries from that copy while retaining the
 * transaction hold.
 *
 * C ABI:
 *   AC1 = mapped EXEC launch block
 *   AC2 = launch-block words
 *   AC3 = argc,,envc
 *   AC4 = result scratch with six writable words; words 0..4 are the public
 *         entry, stack, argc, argv, envp result and word 5 is temporary
 *   AC1 return = 0 success, -1 before destructive commit, -2 after it
 *
 * AC10..AC16 are preserved.  The local frame holds seven saved ACs plus one
 * launch-copy base word.  After vm_space_destroy() succeeds the old image is
 * already irrecoverable, so the retry loads directly into the current process
 * descriptor instead of maintaining a staged three-word proc copy.
 */

        .text
        .globl  exec_replace_current_lowmem
        .globl  mm_alloc
        .globl  mm_free
        .globl  proc_swap_storage_invariant_v30
        .globl  vm_space_destroy
        .globl  vm_space_startup
        .globl  vm_user_mapping_hold
        .globl  vm_user_mapping_release
        .globl  exec_load_process
        .globl  proc_exec_hold_v1934
        .globl  proc_exec_release_v1933
        .globl  sixbit_record_words
        .globl  proc_current_slot
        .globl  proc_slot_ptr
        .globl  proc_rt_owner
        .globl  fs_copy_words

        .equ    EXEC_LAUNCH_MM_OWNER,013
        .equ    MM_TYPE_KERNEL_DYNAMIC,3
        .equ    PROC_USER_MAP_BIT,2
        .equ    PROC_FDCTL_OFFSET,024
        .equ    PROC_SWAP_BACKING_OFFSET,0506
        .equ    PROC_CRED_OFFSET,066
        .equ    PROC_BRK_OFFSET,0507
        .equ    EXEC_LOAD_RT_REQUIRED,1
        .equ    EXEC_LOAD_NOMEM,-2

        .equ    EXEC_R_SAVE_FIRST,-020
        .equ    EXEC_R_SAVE_LAST,-012
        .equ    EXEC_R_STAGED,-011
        .equ    EXEC_R_STARTUP,-006
        .equ    EXEC_R_OLD_SWAP,-002
        .equ    EXEC_R_NEW_SWAP,-001
        .equ    EXEC_R_COUNTS,0
        ; Two transient EXEC stack words preserve the otherwise spare fifth
        ; mount-slot bit across staged backing, commit and failed rollback.
        ; Persistent process RAM and the one-word swap record are unchanged.
        .equ    EXEC_R_OLD_EXT,-022
        .equ    EXEC_R_NEW_EXT,-021
        ; Both PURE dependencies remain visible while the shared
        ; process record is temporarily switched for VM teardown.
        .equ    EXEC_R_OLD_HOLD,-026
        .equ    EXEC_R_NEW_HOLD,-024
        .equ    EXEC_R_FRAME,027

/**
 * @brief Transactionally replace the current process image.
 *
 * @param AC1 Mapped EXEC V1/V2 launch block.
 * @param AC2 Available mapped words.
 * @param AC3 Five-word result vector: entry, stack, argc, argv, envp.
 * @return AC1 zero on success or -1 before commit failure.
 *
 * The C transaction is intentionally preserved exactly: validate the complete
 * bounded launch block, stage a replacement VM, construct startup records,
 * then destroy the old image only after the replacement is complete.  The
 * compact PDP-6 spelling keeps validation pointers and transaction identity in
 * AC10..AC16 and keeps the two transient backing holds on the private stack.
 */
        .globl  exec_replace_current
        .globl  proc_current_ptr
        .globl  proc_swap_records
exec_replace_current:
        add     17,[EXEC_R_FRAME,,EXEC_R_FRAME]
        movei   0,EXEC_R_SAVE_FIRST(17)
        hrli    0,010
        blt     0,EXEC_R_SAVE_LAST(17)
        setzm   EXEC_R_OLD_HOLD+1(17)
        setzm   EXEC_R_NEW_HOLD+1(17)
        move    10,1                   ; launch block
        move    11,2                   ; available words, then launch words
        move    12,3                   ; result vector

        caige   11,5
        jrst    exec_replace_invalid
        hlrz    1,(10)
        caie    1,2                    ; sole supported EXEC layout
        jrst    exec_replace_invalid
        hrrz    7,(10)
        caige   7,5
        jrst    exec_replace_invalid
        camle   7,11                  ; launch words must fit mapped span
        jrst    exec_replace_invalid
        move    11,7

        hlrz    13,1(10)               ; close-on-success mask
        caile   13,0177777             ; exactly sixteen descriptor bits
        jrst    exec_replace_invalid
        hrrz    13,1(10)               ; actual argc
        caile   13,030                 ; SYS_RUN_ARG_MAX, same startup ABI
        jrst    exec_replace_invalid
        move    14,2(10)               ; envc must also be a pure RH value
        tlne    14,0777777
        jrst    exec_replace_invalid
        caile   14,020
        jrst    exec_replace_invalid
        hrlz    1,13
        ior     1,14
        movem   1,EXEC_R_COUNTS(17)

        move    16,10
        add     16,11                  ; exact end of launch block
        movei   15,3(10)               ; counted path record
        move    1,15
        movei   2,1
        pushj   17,sixbit_record_words
        jumpe   1,exec_replace_invalid
        add     15,1                   ; first argv/env record
        camle   15,16                  ; path record must fit block
        jrst    exec_replace_invalid

        add     13,14                  ; number of following records
        move    14,15                  ; preserve validated argv/env start
exec_replace_validate_records:
        jumpe   13,exec_replace_validate_done
        caml    15,16                  ; each record must start before block end
        jrst    exec_replace_invalid
        move    1,15
        setz    2,
        pushj   17,sixbit_record_words
        jumpe   1,exec_replace_invalid
        add     15,1
        camle   15,16                  ; record end must not exceed block
        jrst    exec_replace_invalid
        sojg    13,exec_replace_validate_records
exec_replace_validate_done:
        came    15,16
        jrst    exec_replace_invalid

        ; Count startup storage and retain it with the record pointer.
        move    4,15
        sub     4,14
        hrrz    1,EXEC_R_COUNTS(17)
        hlrz    2,EXEC_R_COUNTS(17)
        add     4,1
        add     4,2
        aoj     4,
        skipn   1
         jrst    exec_replace_stack_counted_v1
        aoj     4,
exec_replace_stack_counted_v1:
        move    15,14
        hrl     15,4

        move    13,proc_current_slot
        move    16,proc_current_ptr
        setz    14,
        camn    13,proc_rt_owner       ; skip setting old-RT flag if owner differs
        movei   14,1
        move    1,proc_swap_records
        add     1,13
        move    2,(1)
        movem   2,EXEC_R_OLD_SWAP(17)
        hlrz    1,(16)
        move    2,PROC_CRED_OFFSET(1)
        lsh     2,-033
        andi    2,037
        movem   2,EXEC_R_OLD_EXT(17)

        ; Preserve the old dependency before a staged loader can
        ; replace the slot's packed backing and credential identity.
        move    1,EXEC_R_OLD_SWAP(17)
        hlrz    2,(16)
        movei   3,EXEC_R_OLD_HOLD(17)
        pushj   17,proc_exec_hold_v1934
        jumpn   1,exec_replace_invalid

        move    1,(16)
        movem   1,EXEC_R_STAGED(17)     ; staged.meta = current->meta
        ; A loader failure can occur before it has allocated any staged VM.
        ; Give the transient descriptor an unambiguous empty owner so an
        ; unsuccessful loader rollback is distinguishable from no allocation.
        setom   EXEC_R_STAGED+1(17)
        movei   1,EXEC_R_STAGED(17)
        move    2,13
        movei   3,3(10)                 ; validated path
        hlrz    4,15
        pushj   17,exec_load_process
        movem   1,EXEC_R_STAGED+2(17)   ; staged.sched is dead; keep result here
        ; CAIE uses an 18-bit immediate and cannot match the full 36-bit
        ; negative error (-2). Compare with a memory literal instead, as
        ; native_sys_exec does for EXEC_REPLACE_FATAL. Otherwise VM pressure
        ; is misreported as ordinary load failure and the retry is skipped.
        came    1,[-2]
        jrst    exec_replace_loaded
        ; No staged image exists. The old permanent owner is intact.
        ; Destructive retry owns its own lifetime transaction.
        movei   1,EXEC_R_OLD_HOLD(17)
        pushj   17,proc_exec_release_v1933
        move    1,10
        move    2,11
        hll     2,15                   ; startup words,,launch length
        move    3,EXEC_R_COUNTS(17)
        move    4,12
        pushj   17,exec_replace_current_lowmem
        jrst    exec_replace_return

exec_replace_loaded:
        jumpl   1,exec_replace_load_failed_v1719
        hlrz    4,1
        hrl     15,4                   ; span/2,,record pointer
        ; No yielding operation between loader return and the new
        ; hold. The permanent record still identifies the new image.
        move    1,proc_swap_records
        add     1,13
        move    1,(1)
        hlrz    2,(16)
        movei   3,EXEC_R_NEW_HOLD(17)
        pushj   17,proc_exec_hold_v1934
        ; A successful attachment must have a valid backing identity.
        ; Losing it is an invariant failure, not a safe rollback.
        jumpn   1,exec_replace_staged_invariant_v1719
        movei   1,EXEC_R_STAGED(17)
        move    2,15
        move    3,EXEC_R_COUNTS(17)
        movei   4,EXEC_R_STARTUP(17)
        pushj   17,vm_space_startup
        jumpe   1,exec_replace_startup_ok

        movei   1,EXEC_R_STAGED(17)
        move    2,13
        pushj   17,vm_space_destroy
        ; This is an unpublished, stack-owned image. Returning on refused
        ; teardown would lose the only descriptor identifying its MM owner.
        jumpn   1,exec_replace_staged_invariant_v1719
        jrst    exec_replace_restore_fail

exec_replace_load_failed_v1719:
        ; exec_load_process normally destroys a partially loaded VM itself.
        ; Its destructor may have refused MM or backing release, however.
        ; Retry a remaining staged owner before the transient frame vanishes.
        move    1,EXEC_R_STAGED+1(17)
        camn    1,[-1]
        jrst    exec_replace_restore_fail
        movei   1,EXEC_R_STAGED(17)
        move    2,13
        pushj   17,vm_space_destroy
        jumpn   1,exec_replace_staged_invariant_v1719
        jrst    exec_replace_restore_fail

exec_replace_startup_ok:
        hlrz    1,(16)
        move    2,PROC_CRED_OFFSET(1)
        lsh     2,-033
        andi    2,037
        movem   2,EXEC_R_NEW_EXT(17)
        move    1,proc_swap_records
        add     1,13
        move    2,(1)
        movem   2,EXEC_R_NEW_SWAP(17)
        move    2,EXEC_R_OLD_SWAP(17)
        movem   2,(1)
        hlrz    1,(16)
        move    2,EXEC_R_OLD_EXT(17)
        dpb     2,[POINT 5,PROC_CRED_OFFSET(1),8]

        ; The validated launch stream is no longer needed. Keep the existing
        ; mapping hold as an EXEC transaction guard across old-VM teardown:
        ; backing detach can sleep after VM_NONE is published.
        move    1,16
        move    2,13
        pushj   17,vm_space_destroy
        jumpe   1,exec_replace_commit

        movei   1,EXEC_R_STAGED(17)
        move    2,13
        ; The old VM still owns the old backing on a failed destroy.
        ; Destruction of the *staged* VM must see the new backing record,
        ; otherwise proc_swap_detach can retire the old executable instead.
        move    3,proc_swap_records
        add     3,13
        move    4,EXEC_R_NEW_SWAP(17)
        movem   4,(3)
        hlrz    3,(16)
        move    4,EXEC_R_NEW_EXT(17)
        dpb     4,[POINT 5,PROC_CRED_OFFSET(3),8]
        pushj   17,vm_space_destroy
        jumpn   1,exec_replace_staged_invariant_v1719
        jrst    exec_replace_restore_fail

exec_replace_commit:
        move    1,EXEC_R_STAGED+1(17)
        movem   1,1(16)
        ; Match the portable EXEC commit: the stable u-area survives image
        ; replacement, so reset its heap floor/current break to the complete
        ; newly committed VM rather than inheriting the old program's break.
        hlrz    1,(16)
        hlrz    2,1(16)
        hrl     2,2
        move    3,15
        hrri    3,0
        ior     2,3
        movem   2,PROC_BRK_OFFSET(1)
        setzm   PROC_SWAP_BACKING_OFFSET(1)
        move    1,proc_swap_records
        add     1,13
        move    2,EXEC_R_NEW_SWAP(17)
        movem   2,(1)
        ; vm_space_destroy detached the old backing and cleared its extension.
        hlrz    1,(16)
        move    2,EXEC_R_NEW_EXT(17)
        dpb     2,[POINT 5,PROC_CRED_OFFSET(1),8]

        hlrz    1,EXEC_R_STAGED(17)
        movem   1,(12)
        move    1,EXEC_R_STARTUP+3(17)
        movem   1,1(12)
        move    1,EXEC_R_STARTUP(17)
        movem   1,2(12)
        move    1,EXEC_R_STARTUP+1(17)
        movem   1,3(12)
        move    1,EXEC_R_STARTUP+2(17)
        movem   1,4(12)

        jumpe   14,exec_replace_success
        move    1,EXEC_R_STAGED+2(17)
        trnn    1,EXEC_LOAD_RT_REQUIRED ; old RT + new non-RT image
        jrst    exec_replace_release_rt
        jrst    exec_replace_success
exec_replace_release_rt:
        camn    13,proc_rt_owner        ; clear only if still owned by this slot
        setzm   proc_rt_owner
exec_replace_success:
        ; New VM is published. Only the synchronous return remains.
        hlrz    1,(16)
        move    2,PROC_FDCTL_OFFSET(1)
        andcmi  2,PROC_USER_MAP_BIT
        movem   2,PROC_FDCTL_OFFSET(1)
        setz    1,
        jrst    exec_replace_return

exec_replace_restore_fail:
        ; exec_load_process normally rolls back a newly acquired RT owner on
        ; its own failure.  Startup/commit failures occur after a successful
        ; load and therefore need the C transaction's explicit rollback.
        jumpn   14,exec_replace_restore_swap
        move    1,EXEC_R_STAGED+2(17)
        jumpl   1,exec_replace_restore_swap
        trnn    1,EXEC_LOAD_RT_REQUIRED
        jrst    exec_replace_restore_swap
        camn    13,proc_rt_owner        ; preserve ownership if it changed
        setzm   proc_rt_owner
exec_replace_restore_swap:
        move    1,proc_swap_records
        add     1,13
        move    2,EXEC_R_OLD_SWAP(17)
        movem   2,(1)
        hlrz    1,(16)
        move    2,EXEC_R_OLD_EXT(17)
        dpb     2,[POINT 5,PROC_CRED_OFFSET(1),8]
        ; An old-VM destructor may free the PROCESS extent, publish VM_NONE
        ; and subsequently refuse backing detach. That commit is irreversible:
        ; the caller must enter fatal process teardown, not resume the old PC.
        move    1,1(16)
        camn    1,[-1]
        jrst    exec_replace_irreversible_v1719
exec_replace_invalid:
        seto    1,
        jrst    exec_replace_return
exec_replace_irreversible_v1719:
        hlrz    1,(16)
        move    2,PROC_FDCTL_OFFSET(1)
        andcmi  2,PROC_USER_MAP_BIT
        movem   2,PROC_FDCTL_OFFSET(1)
        movni   1,2                    ; EXEC_REPLACE_FATAL
exec_replace_return:
        ; Only retire transient dependencies after the surviving
        ; permanent owner is restored/committed or the VM is gone.
        push    17,1
        movei   1,EXEC_R_NEW_HOLD-1(17)
        pushj   17,proc_exec_release_v1933
        movei   1,EXEC_R_OLD_HOLD-1(17)
        pushj   17,proc_exec_release_v1933
        pop     17,1
        movei   0,010
        hrli    0,EXEC_R_SAVE_FIRST(17)
        blt     0,016
        sub     17,[EXEC_R_FRAME,,EXEC_R_FRAME]
        popj    17,

exec_replace_staged_invariant_v1719:
        ; Unlike a failed RUN, a staged EXEC has no permanent descriptor
        ; or slot-0 retry owner. Never return to user with this owner lost.
        halt    4
        jrst    .-1

        ; Frame offsets relative to the fully advanced AC17.
        .equ    EXEC_LM_SAVE_FIRST,-010
        .equ    EXEC_LM_SAVE_LAST,-002
        .equ    EXEC_LM_LAUNCH,-001
        .equ    EXEC_LM_FRAME,011

exec_replace_current_lowmem:
        add     17,[EXEC_LM_FRAME,,EXEC_LM_FRAME]
        movei   0,EXEC_LM_SAVE_FIRST(17)
        hrli    0,010
        blt     0,EXEC_LM_SAVE_LAST(17)

        move    10,1                    ; original mapped launch block
        move    11,2                    ; launch words
        move    12,3                    ; argc,,envc
        move    13,4                    ; caller result vector
        move    14,proc_current_slot

        ; Descriptor lookup is cold here; reuse the resident slot helper.
        move    1,14
        pushj   17,proc_slot_ptr
        move    15,1

        ; Allocate a transient copy before invalidating the mapped user source.
        setzm   EXEC_LM_LAUNCH(17)
        movei   1,EXEC_LM_LAUNCH(17)
        push    17,1                    ; fifth mm_alloc argument
        hrrz    1,11
        movei   2,MM_TYPE_KERNEL_DYNAMIC
        movei   3,EXEC_LAUNCH_MM_OWNER
        setz    4,                      ; MM_ALLOC_LOW
        pushj   17,mm_alloc
        sub     17,kconst_1_1
        jumpn   1,exec_lowmem_alloc_fail

        ; The source and destination are distinct MM extents.  Reuse the
        ; resident overlap-safe word copier rather than open-coding BLT setup.
        move    1,10
        move    2,EXEC_LM_LAUNCH(17)
        hrrz    3,11
        pushj   17,fs_copy_words

        ; The copied launch block no longer borrows the old physical VM.
        ; Retain the existing hold as transaction ownership across both
        ; teardown and reload, including the VM_NONE interval. Reclaim and
        ; scheduler admission must see the same uninterrupted lifetime.

        move    1,15
        move    2,14
        pushj   17,vm_space_destroy
        jumpe   1,exec_lowmem_old_gone

        ; A failed backing detach can follow a committed MM free. In that
        ; case VM_NONE is already published: the old APR is no longer owned,
        ; and the caller must enter fatal EXIT rather than resume userspace.
        move    1,1(15)
        camn    1,[-1]
        jrst    exec_lowmem_fatal_v1720
        ; The old VM and its original mapping hold are still owned.
        ; Ordinary EXEC failure may return through the original image.
        seto    16,
        jrst    exec_lowmem_free

exec_lowmem_fatal_v1720:
        movni   16,2                    ; committed old VM, no user resume
        jrst    exec_lowmem_free

exec_lowmem_old_gone:
        move    10,EXEC_LM_LAUNCH(17)
        addi    10,3                    ; copied EXEC path record
        move    1,10
        movei   2,1
        pushj   17,sixbit_record_words
        add     1,10
        hrr     11,1                   ; startup words,,records

        ; The transaction hold also protects the newly allocated VM while
        ; the loader sleeps. META and SCHED remain the live process identity.
        move    1,15
        move    2,14
        move    3,10
        hlrz    4,11
        pushj   17,exec_load_process
        move    16,1
        jumpl   1,exec_lowmem_fatal
        hlrz    4,1
        hrl     11,4                   ; span/2,,record pointer
        hrrzs   16
        movem   2,(13)

        move    1,15
        move    2,11
        move    3,12
        movei   4,2(13)                 ; argc,argv,envp,stack -> result[2..5]
        pushj   17,vm_space_startup
        jumpe   1,exec_lowmem_commit

        ; The replacement VM exists but startup construction failed.  Release
        ; it before returning the fatal-after-commit indication.
        move    1,15
        move    2,14
        pushj   17,vm_space_destroy
        jrst    exec_lowmem_fatal

exec_lowmem_commit:
        ; exec_load_process populated the current descriptor directly and
        ; attached the replacement executable backing in proc_swap_records.
        ; The old u-area survives VM replacement; no swapped-image descriptor
        ; may remain there after the replacement becomes resident.
        hlrz    1,(15)
        setzm   PROC_SWAP_BACKING_OFFSET(1)
        ; Reset floor,,current break to the complete newly allocated VM.  The
        ; heap therefore begins above the declared startup/stack reservation.
        hlrz    2,1(15)
        hrl     2,2
        move    3,11
        hrri    3,0
        ior     2,3
        movem   2,PROC_BRK_OFFSET(1)

        ; Return entry PC and move the temporary stack word from result[5]
        ; into its public slot.  argc/argv/envp are already in result[2..4].
        move    1,5(13)
        movem   1,1(13)

        ; A successful non-RT replacement releases prior ownership.  An
        ; RT_REQUIRED replacement leaves the slot as the active RT owner.
        cain    16,EXEC_LOAD_RT_REQUIRED
        jrst    exec_lowmem_success
exec_lowmem_release_old_rt:
        camn    14,proc_rt_owner        ; release only current owner
        setzm   proc_rt_owner
exec_lowmem_success:
        setz    16,
        jrst    exec_lowmem_free

exec_lowmem_fatal:
        ; Live identity remains published even if VM teardown refused.
        ; Release the hold only after the transient launch copy is freed.
        movni   16,2                    ; EXEC_REPLACE_FATAL

exec_lowmem_free:
        move    1,EXEC_LM_LAUNCH(17)
        movei   2,MM_TYPE_KERNEL_DYNAMIC
        movei   3,EXEC_LAUNCH_MM_OWNER
        pushj   17,mm_free
        ; The launch copy was never published as a persistent owner.
        ; On a refused free it is still MM-owned, but returning would
        ; discard the only pointer with the transient EXEC stack frame.
        ; Stop rather than report success/fatal completion with orphaned
        ; physical RAM. Do not force unpin or invent a release.
        jumpn   1,proc_swap_storage_invariant_v30
        came    16,[-1]                ; ordinary failure retains old map
        pushj   17,vm_user_mapping_release
        move    1,16
        jrst    exec_lowmem_return

exec_lowmem_alloc_fail:
        seto    1,
exec_lowmem_return:
        sub     17,kconst_2_2           ; drop two locals
        jrst    kret_restore7_v20261211_31
