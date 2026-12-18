; PDP-6 resident packed two-bit storage-mode checks for disk swap.
; Caller serializes publication under PROC_TRANSITION. AC4..AC7 scratch.
; AC1=slot, AC2=expected, AC3=new state for publish. Returns 0 or -1.
        .text
        .globl  proc_storage_runtime
        .globl  proc_storage_expect
        .globl  proc_storage_publish

        .globl  proc_storage_mode
; Check the authoritative slot mode against AC2; return 0 on match, -1 otherwise.
proc_storage_expect:
        caile   2,2
        jrst    proc_storage_bad
        pushj   17,proc_storage_mode
        jumpl   1,proc_storage_bad
        camn    1,2
        jrst    proc_storage_good
proc_storage_bad:
        seto    1,
        popj    17,
proc_storage_good:
        setz    1,
        popj    17,

; Read the authoritative two-bit storage state once. Return 0..2 or
; -1 for an invalid slot/map or retired mode 3. Preserve AC2/3;
; AC4=word address, AC5=negative shift, AC6=decoded mode on success.
proc_storage_mode:
        skipn   4,proc_storage_runtime
        jrst    proc_storage_bad
        jumple  1,proc_storage_bad
        caml    1,proc_storage_runtime+1
        jrst    proc_storage_bad
        move    4,1
        idivi   4,022                   ; 18 slots per 36-bit word
        lsh     5,1                     ; two bits per slot
        add     4,proc_storage_runtime
        movn    5,5
        move    6,(4)
        lsh     6,0(5)
        andi    6,3
        caile   6,2
        jrst    proc_storage_bad
        move    1,6
        popj    17,

; Under caller transition exclusion, atomically replace a validated mode with AC3.
proc_storage_publish:
        jumpl   3,proc_storage_bad
        caile   3,2
        jrst    proc_storage_bad
        pushj   17,proc_storage_expect
        jumpn   1,proc_storage_bad
        ; Under the caller's transition lock, change exactly the bits
        ; which differ from the validated old mode, in one memory write.
        xor     3,2
        movn    5,5
        lsh     3,0(5)
        xorm    3,(4)
        popj    17,                     ; AC1 already zero

; int proc_storage_exchange_modes is disk-swap MRES only.

; KCORE v1538: fail-stop for an exhausted physical I/O on the selected root.
; AC1=filesystem provider (6 D6FS, 7 TSFS), AC2=public mount ID.
; The calling provider supplies these from the actual failed I/O owner,
; never from the physical controller number alone.  A secondary mount,
; failed boot probe before root publication, or unrelated provider must
; return -1 through the normal filesystem error path.  This entry is
; only called for a failed backing/physical transfer on a previously
; validated filesystem operation. A missing backing callback is itself an
; unusable root provider; a malformed user argument or EOF never enters
; this path. No persistent device or fault table is needed.
        .globl  kcore_root_fs_io_failure
        .globl  vfs_namespace_root
kcore_root_fs_io_failure:
        lsh     1,6                     ; provider,,public mount ID
        ior     1,2
        move    2,vfs_namespace_root
        lsh     2,-030                  ; compare root's top twelve bits
        camn    1,2
        jrst    kcore_root_fs_io_halt
        seto    1,                      ; secondary: retain normal I/O error
        popj    17,
kcore_root_fs_io_halt:
        movei   1,1                     ; root-specific fatal reason
        jrst    kcore_critical_device_lost

; KCORE v1515: terminal dispatch after a *critical service* has failed.
; AC1=1: selected boot ROOT; AC1=2: active or still-owned BACKSTORE.
; Unknown reason is a caller invariant violation, with its own HALT PC.
; Never enter directly from a controller PI/watchdog: those events may be
; unrelated to the critical service, or the driver may recover internally.
; v1538 ROOT and v1541 BACKSTORE caller gates classify an actual failed,
; validated I/O after normal bounded driver recovery. No proof of permanent
; physical media disappearance is required for such a critical request;
; identical failures on unrelated secondary filesystem mounts are nonfatal.
;
; No KINIT, console, process-private stack or live filesystem is needed here.
; Distinct HALT *addresses* identify the failed owner without storing a
; panic string or another permanent data word. HALT . leaves the halted PC
; at the actual instruction, never in low-core vector words; CONTINUE just
; halts again. There is no cleanup or owner release.
        .globl  kcore_critical_device_lost
kcore_critical_device_lost:
        cono    0004,000400             ; disable global PI before HALT
        caie    1,1
        jrst    kcore_critical_media_check_swap
kcore_critical_media_root_halt:
        halt    .                       ; confirmed boot root lost
        jrst    .-1
kcore_critical_media_check_swap:
        caie    1,2
        jrst    kcore_critical_media_bad_reason
kcore_critical_media_swap_halt:
        halt    .                       ; confirmed BACKSTORE lost
        jrst    .-1
kcore_critical_media_bad_reason:
        halt    .                       ; invalid caller reason
        jrst    .-1
