; Raw DECtape syscall marshalling. Bind only when DTC is detected.
        .text
        .globl tape_sys_dtc_read_block
        .globl tape_sys_dtc_write_block
; Read one raw 128-word DECtape block for transient userspace media discovery.
; AC2=unit, AC3=physical block, AC4=user buffer.  The scanner/checksum logic
; deliberately remains outside the resident kernel.
tape_sys_dtc_read_block:
        push    17,010
        setz    010,                    ; read operation
        jrst    tape_sys_dtc_block

; Root-only raw DECtape block write used by transient filesystem formatters.
; AC2=unit, AC3=physical block, AC4=user source buffer.
tape_sys_dtc_write_block:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        push    17,010
        movei   010,1                   ; write operation

tape_sys_dtc_block:
        move    6,2
        move    7,3
        move    1,4
        movei   5,0200
        pushj   17,native_sys_map_span
        jumpe   1,tape_sys_dtc_block_bad_map
        move    3,1                     ; mapped buffer
        hrrz    1,6
        hrrz    2,7
        jumpn   010,tape_sys_dtc_write_call
        pushj   17,dtc_read_block
        jrst    tape_sys_dtc_block_done
tape_sys_dtc_write_call:
        pushj   17,dtc_write_block
tape_sys_dtc_block_done:
        pop     17,010
        jrst    vm_user_mapping_release
tape_sys_dtc_block_bad_map:
        pop     17,010
        jrst    kret_neg1


; MTC LOGCTL operations, authorized by the fixed dispatcher.
        .text
        .globl tape_sys_mtc_ops
; Marshal authorized LOGCTL tape write, rewind or filemark; release the
; mapped record after write.
tape_sys_mtc_ops:
        caie    2,4
        jrst    tape_sys_mtc_control
        move    7,3                    ; unit
        move    1,4
        movei   5,0200
        pushj   17,native_sys_map_span
        jumpe   1,kret_neg1
        move    2,1                    ; mapped record
        move    1,7
        movei   3,0200
        seto    4,                     ; MTC write
        pushj   17,mtc_service
        jrst    vm_user_mapping_release
tape_sys_mtc_control:
        move    1,3
        movei   4,0400                 ; REWIND
        caie    2,6
        movei   4,01400                ; FILEMARK
        jrst    mtc_service
