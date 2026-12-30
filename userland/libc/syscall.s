; syscall.s -- shared DAIMOS PDP-6 monitor-UUO veneers.
;
; C arguments arrive in AC1..AC4.  The UUO effective address carries arg0,
; leaving AC2..AC4 as the remaining real arguments.  The kernel returns the
; result in AC1.  Direct monitor UUO 043 is unused; extension suboperation
; 043 under the multiplexed UUO 077 is SYS_EXT_RTCTL.  Regular files use the
; word-stream calls and character devices/pipes use READCHAR/WRITECHAR.

        .text

        .globl dsys_exit
        .globl dsys_open
        .globl dsys_close
        .globl dsys_chdir
        .globl dsys_getcwd
        .globl dsys_stat
        .globl dsys_dirread
        .globl dsys_unlink
        .globl dsys_rename
        .globl dsys_truncate
        .globl dsys_read_words
        .globl dsys_write_words
        .globl dsys_procinfo
        .globl dsys_meminfo
        .globl dsys_readchar
        .globl dsys_writechar
        .globl dsys_halt
        .globl dsys_chmod
        .globl dsys_dtfs_mount
        .globl dsys_dtfs_recover
        .globl dsys_unmount
        .globl dsys_flock
        .globl dsys_dup
        .globl dsys_dup2
        .globl dsys_seek
        .globl dsys_symlink
        .globl dsys_readlink
        .globl dsys_realpath
        .globl dsys_nice
        .globl dsys_run
        .globl dsys_wait
        .globl dsys_getpid
        .globl dsys_procctl
        .globl dsys_pipe
        .globl dsys_exec
        .globl dsys_gettime
        .globl dsys_settime
        .globl dsys_rtctl
        .globl dsys_logctl
        .globl dsys_storagectl
        .globl dsys_ttyctl
        .globl dsys_fsinfo
        .globl dsys_brk
        .globl dsys_utime
        .globl dsys_sleep
        .globl dsys_rmdir
        .globl dsys_chown
        .globl dsys_dtc_read_block
        .globl dsys_dtc_write_block
        .globl dsys_d6fs_mount
        .globl dsys_d6fs_read_block

dsys_exit:             uuo 040,0(1)
                       popj 17,
dsys_open:             uuo 041,0(1)
                       popj 17,
dsys_close:            uuo 042,0(1)
                       popj 17,
dsys_chdir:            uuo 045,0(1)
                       popj 17,
dsys_getcwd:           uuo 046,0(1)
                       popj 17,
dsys_stat:             uuo 047,0(1)
                       popj 17,
dsys_dirread:          uuo 050,0(1)
                       popj 17,
dsys_unlink:           uuo 052,0(1)
                       popj 17,
dsys_rename:           uuo 053,0(1)
                       popj 17,
dsys_truncate:         uuo 054,0(1)
                       popj 17,
dsys_read_words:       uuo 055,0(1)
                       popj 17,
dsys_write_words:      uuo 056,0(1)
                       popj 17,
dsys_procinfo:         uuo 057,0(1)
                       popj 17,
dsys_meminfo:          uuo 060,0(1)
                       popj 17,
dsys_readchar:         uuo 061,0(1)
                       popj 17,
dsys_writechar:        uuo 062,0(1)
                       popj 17,
dsys_halt:             uuo 063,0
                       popj 17,
dsys_chmod:            uuo 064,0(1)
                       popj 17,
dsys_dtfs_mount:       uuo 066,0(1)
                       popj 17,
; UUO 077, extension 054: AC2=action, AC3=fd or zero-based mount slot.
dsys_dtfs_recover:
                       move 3,2
                       move 2,1
                       movei 1,054
                       uuo 077,0(1)
                       popj 17,
dsys_unmount:          uuo 067,0(1)
                       popj 17,
dsys_flock:            uuo 070,0(1)
                       popj 17,
dsys_dup:              uuo 071,0(1)
                       popj 17,
 ; UUO 077, extension 055: path, target buffer, capacity in words.
dsys_realpath:
                       move 4,3
                       move 3,2
                       move 2,1
                       movei 1,056
                       uuo 077,0(1)
                       popj 17,
dsys_readlink:
                       move 4,3
                       move 3,2
                       move 2,1
                       movei 1,055
                       uuo 077,0(1)
                       popj 17,
dsys_symlink:          uuo 072,0(1)
                       popj 17,
dsys_nice:             uuo 073,0(1)
                       popj 17,
dsys_run:              uuo 074,0(1)
                       popj 17,
dsys_wait:             uuo 075,0(1)
                       popj 17,
dsys_getpid:           uuo 076,0
                       popj 17,
dsys_procctl:          uuo 077,0(1)
                       popj 17,
dsys_pipe:             movei 1,020
                       uuo 077,0(1)
                       popj 17,
dsys_exec:             move 2,1
                       movei 1,022
                       uuo 077,0(1)
                       popj 17,
dsys_gettime:          movei 1,023
                       uuo 077,0(1)
                       popj 17,
dsys_settime:          move 2,1
                       movei 1,037
                       uuo 077,0(1)
                       popj 17,
dsys_rtctl:            move 2,1
                       movei 1,043
                       uuo 077,0(1)
                       popj 17,
dsys_logctl:          move 4,3
                       move 3,2
                       move 2,1
                       movei 1,044
                       uuo 077,0(1)
                       popj 17,
dsys_storagectl:      move 2,1
                       movei 1,047
                       uuo 077,0(1)
                       popj 17,
dsys_ttyctl:          move 4,3
                       move 3,2
                       move 2,1
                       movei 1,050
                       uuo 077,0(1)
                       popj 17,
dsys_fsinfo:          move 3,2
                       move 2,1
                       movei 1,051
                       uuo 077,0(1)
                       popj 17,
dsys_brk:             move 2,1
                       movei 1,052
                       uuo 077,0(1)
                       popj 17,
dsys_dup2:             move 3,2
                       move 2,1
                       movei 1,024
                       uuo 077,0(1)
                       popj 17,
dsys_seek:             move 4,3
                       move 3,2
                       move 2,1
                       movei 1,032
                       uuo 077,0(1)
                       popj 17,
dsys_chown:            move 4,3
                       move 3,2
                       move 2,1
                       movei 1,033
                       uuo 077,0(1)
                       popj 17,
dsys_rmdir:            move 2,1
                       movei 1,034
                       uuo 077,0(1)
                       popj 17,
dsys_utime:            move 3,2
                       move 2,1
                       movei 1,035
                       uuo 077,0(1)
                       popj 17,
dsys_sleep:            move 2,1
                       movei 1,036
                       uuo 077,0(1)
                       popj 17,
        .globl dsys_mkfifo
dsys_mkfifo:           move 3,2
                       move 2,1
                       movei 1,021
                       uuo 077,0(1)
                       popj 17,

; Read one 128-word DECtape block into a userspace buffer.
; AC1=unit, AC2=block, AC3=buffer; UUO 077 extension uses AC1 as selector.
dsys_dtc_read_block:    move 4,3
                        move 3,2
                        move 2,1
                        movei 1,040
                        uuo 077,0(1)
                        popj 17,

; Write one 128-word DECtape block from a userspace buffer.  This extension
; is root-only in the kernel and exists so transient MKFS policy need not
; occupy the resident DTFS package.
dsys_dtc_write_block:   move 4,3
                        move 3,2
                        move 2,1
                        movei 1,045
                        uuo 077,0(1)
                        popj 17,

; Mount a userspace-validated D6FS handoff.
; C: AC1=handoff, AC2=target, AC3=flags.
dsys_d6fs_mount:        move 4,3
                        move 3,2
                        move 2,1
                        movei 1,042
                        uuo 077,0(1)
                        popj 17,

; AC1=logical root BLOCKSET block, AC2=128-word user buffer.
dsys_d6fs_read_block:   move 3,2
                        move 2,1
                        movei 1,053
                        uuo 077,0(1)
                        popj 17,
