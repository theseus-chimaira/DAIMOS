; storage_router.s -- fixed Type-136 ownership boundary for split storage MRESes.
;
; DTC/MTC and DSK270 share the PDP-6 Type-136 data channel and therefore the
; PI3 data-completion and PI5 controller-status levels.  Only this small router
; is registered on those PI levels.  MINIT patches the two leaf jumps when the
; corresponding tape or disk MRES is installed.
;
; storage_state ownership codes are preserved from the combined driver:
;  -1 DTC read, -2 MTC read, -3 DSK read, -4 DSK write,
;  -5 MTC write, -6 DTC write.  Nonnegative state has no active controller.

        .text
        .globl storage_pi_handler
        .globl storage_dct_handler
        .globl storage_pi_dsk_jump
        .globl storage_pi_tape_jump
        .globl storage_dct_dsk_jump
        .globl storage_dct_tape_jump
        .globl storage_state
        .globl storage_iowd
        .globl storage_count
        .globl storage_clock_tick
        .globl storage_clock_tape_jump
        .globl storage_clock_dsk_jump
        .globl storage_clock_drm_jump
        .globl pdp10_pi_dispatch_done

; Route controller-status PI5 by the negative shared transfer ownership
; code.
storage_pi_handler:
        skipl 2,storage_state
        jrst pdp10_pi_dispatch_done
        trne 2,2
        jrst storage_pi_tape_jump

; MINIT rewrites only the RH target of these JRST words.  The DSK slot is the
; natural fall-through for states -3/-4, saving a separate branch.
storage_pi_dsk_jump:
        jrst pdp10_pi_dispatch_done
; Patched PI5 tail entry to the tape MRES; default returns from PI
; dispatch.
storage_pi_tape_jump:
        jrst pdp10_pi_dispatch_done

; Route data-channel PI3 to tape for search states, otherwise by transfer
; owner.
storage_dct_handler:
        move 2,storage_state
        ; DECtape RBN search needs Type-136 PI3 to claim the mark word
        ; before the following DATA SYNC.  Search states >= 0200 belong to
        ; tape; the negative read/write states retain their original odd/even
        ; ownership distinction below.  DSK's -3/-4 paths are unaffected.
        caige 2,0200
        jrst storage_dct_transfer_router
        jrst storage_dct_tape_jump
storage_dct_transfer_router:
        trne 2,2
        jrst storage_dct_tape_jump
; Patched PI3 tail entry for DSK transfers; inactive target ends PI
; dispatch.
storage_dct_dsk_jump:
        jrst pdp10_pi_dispatch_done
; Patched PI3 tail entry for tape searches and transfers.
storage_dct_tape_jump:
        jrst pdp10_pi_dispatch_done

; CLK calls this fixed KCORE service once per qualified line-clock tick.
; A negative storage_count is a shared wall-clock timeout used only while a
; polled storage operation is waiting; positive transfer word counts are left
; alone. Tape, DSK and DRM watchdogs share this tick: KINIT patches the RH
; target of the installed drivers' direct calls. No resident timer table.
storage_clock_tick:
        skipge storage_count
        aos storage_count
; Patched call to the tape watchdog; default is a no-op return.
storage_clock_tape_jump:
        pushj 017,storage_clock_noop
; Patched call to the disk watchdog after the tape tick.
storage_clock_dsk_jump:
        pushj 017,storage_clock_noop
; Patched drum watchdog tail call; otherwise return to the clock caller.
storage_clock_drm_jump:
        jrst storage_clock_noop
storage_clock_noop:
        popj 017,

; PI3 and PI5 each have exactly one registered storage router.  Leaf drivers
; may therefore use AC2 internally and bypass the generic AOBJN fanout tail
; by jumping directly to the common PI-dispatch return.
