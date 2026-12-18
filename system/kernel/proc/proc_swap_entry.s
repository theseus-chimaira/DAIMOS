; Permanent KCORE entry points for the pinned process swap service.
; Before installation, memory-pressure reclamation safely fails.
        .text
        .globl proc_swap_reclaim
        .globl proc_swap_service_one
        .globl proc_swap_term
        .globl kret_neg1
; Permanent patchable memory-reclaim entry; refuses until the selected MRES is installed.
proc_swap_reclaim:
        jrst kret_neg1
; Permanent patchable slot-0 service entry; refuses before memory MRES installation.
proc_swap_service_one:
        jrst kret_neg1
; Default refusal: no installed memory service must never free
; an unknown DISK or PACKED owner. The RESIDENT common path does
; not call this trampoline.
proc_swap_term:
        jrst kret_neg1
        .globl proc_swap_storage_invariant
; HALT witness for an impossible memory-storage ownership or publication invariant.
proc_swap_storage_invariant:
        halt .
