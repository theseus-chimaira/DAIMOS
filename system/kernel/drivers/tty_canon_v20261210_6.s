; Canonical editor and allocation policy, owned by TTY MRES.
; Fixed KCORE retains the session records, checked release and line bases.
        .text
        .globl tty_line_take_v20261210_6
        .globl tty_canon_input_v20261210_6
        .globl proc_tty_line_ensure
        .globl proc_tty_echo
        .globl proc_tty_echo_erase
; Packed canonical-line SIXBIT helpers.  Cooked input admits only ASCII
; 040..0137, so storing the canonical line as six native SIXBIT tokens/word
; saves dynamic RAM and makes bulk S6REC reads a direct word copy.  READCHAR
; still sees ASCII because line_get adds 040 on extraction.
        .globl  proc_tty_line_put
proc_tty_line_put:
        move    6,3                    ; preserve character
        subi    6,040                  ; ASCII -> SIXBIT
        idivi   2,6                    ; AC2=word index, AC3=token index
        addi    2,1                    ; word zero is the line header
        add     2,1                    ; AC2=&line[word]
        movei   4,5
        sub     4,3
        imuli   4,6                    ; shift=(5-token)*6
        movei   5,077
        lsh     5,0(4)                 ; mask
        move    7,0(2)
        setcm   5,5
        and     7,5
        lsh     6,0(4)
        ior     7,6
        movem   7,0(2)
        popj    17,

        .globl  proc_tty_line_get
proc_tty_line_get:
        idivi   2,6                    ; AC2=word index, AC3=token index
        addi    2,1
        add     2,1
        movei   4,5
        sub     4,3
        imuli   4,6
        move    5,0(2)
        movn    4,4
        lsh     5,0(4)
        andi    5,077
        addi    5,040                  ; SIXBIT -> ASCII
        move    1,5
        popj    17,

; int tty_line_take_v20261210_6(unsigned int tty)
; Drain one cooked byte, allocate the bounded line block before a hardware
; read, or return -3 when the caller must obtain another device byte.
tty_line_take_v20261210_6:
        cail    1,025
        jrst    kret_neg1
        move    2,proc_tty_records(1)
        move    3,2
        lsh     3,-031
        trnn    3,01                   ; RAW mode never allocates a line
        jrst    kret_neg3
        push    17,1                   ; tty survives allocator/helper calls
        pushj   17,proc_tty_line_ensure
        jumpe   1,tty_line_take_v20261210_6_bad
        move    7,1                    ; line base; byte helper preserves AC7
        move    6,0(7)                 ; line header
        trnn    6,0200000              ; READY
        jrst    tty_line_take_v20261210_6_more
        move    2,6
        andi    2,0377                 ; length
        move    3,6
        lsh     3,-010
        andi    3,0377                 ; drain index
        camge   3,2
        jrst    tty_line_take_v20261210_6_byte
        trne    6,0400000              ; submitted by CR/LF
        jrst    tty_line_take_v20261210_6_nl
        jrst    tty_line_take_v20261210_6_eof ; explicit EOF or exhausted partial
tty_line_take_v20261210_6_byte:
        movei   4,1(3)                 ; new drain index
        and     6,[-0177401]           ; clear old drain field
        move    5,4
        lsh     5,010
        ior     6,5
        movem   6,0(7)
        move    1,7
        move    2,3
        pushj   17,proc_tty_line_get
        move    2,6
        andi    2,0377                 ; length
        move    3,6
        lsh     3,-010
        andi    3,0377                 ; updated drain index
        came    3,2
        jrst    tty_line_take_v20261210_6_ret
        trne    6,0400000              ; newline remains for next read
        jrst    tty_line_take_v20261210_6_ret
        ; Preserve a one-shot EOF after the last byte of a partial ^D
        ; line, as an empty READY EOF record. Neither a following byte
        ; read nor a word read may consume the next line or replay data.
        move    6,[000001200000]
        movem   6,0(7)
tty_line_take_v20261210_6_ret:
        sub     17,kconst_1_1              ; discard saved tty
        popj    17,
tty_line_take_v20261210_6_nl:
        move    1,0(17)
        pushj   17,proc_tty_line_reset
        sub     17,kconst_1_1
        movei   1,012
        popj    17,
tty_line_take_v20261210_6_eof:
        move    1,0(17)
        pushj   17,proc_tty_line_reset
        sub     17,kconst_1_1
        jrst    kret_neg2
tty_line_take_v20261210_6_more:
        sub     17,kconst_1_1
        jrst    kret_neg3
tty_line_take_v20261210_6_bad:
        sub     17,kconst_1_1
        jrst    kret_neg1

/**
 * @brief Process one input byte through the resident canonical TTY editor.
 *
 * AC1=TTY, AC2=character. AC10..AC13 preserve editor state across echo/MM
 * helpers and satisfy the KCC callee-save ABI.
 */
tty_canon_input_v20261210_6:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    10,1                   ; tty
        move    11,2                   ; input byte
        cail    10,025
        jrst    proc_tty_canon_bad
        move    3,proc_tty_records(10)
        move    13,3
        lsh     13,-031
        andi    13,07                  ; mode bits
        trnn    13,01
        jrst    proc_tty_canon_raw
        andi    11,0177
        move    4,3
        lsh     4,-034                 ; suppress LF immediately after CR
        trnn    4,1
        jrst    proc_tty_canon_no_cr_pending
        move    4,[02000000000]
        andcam  4,proc_tty_records(10)
        caie    11,012
        jrst    proc_tty_canon_no_cr_pending
        jrst    proc_tty_canon_repeat
proc_tty_canon_no_cr_pending:
        move    1,10
        pushj   17,proc_tty_line_base_get
        jumpn   1,proc_tty_canon_have_base_v41
        ; A read blocked in the device driver can outlive a stop/mode
        ; reset. We are in the authorized reader, not interrupt context.
        move    1,10
        pushj   17,proc_tty_line_ensure
proc_tty_canon_have_base_v41:
        move    12,1                   ; current canonical line block
        jumpe   12,proc_tty_canon_bad
        move    6,0(12)                ; header
        trne    6,0200000              ; already submitted
        jrst    proc_tty_canon_take
        move    7,6
        andi    7,0377                 ; current length
        caie    11,015                 ; CR
        jrst    proc_tty_canon_check_lf
        move    4,[02000000000]
        iorm    4,proc_tty_records(10) ; remember CR so a following LF vanishes
        jrst    proc_tty_canon_newline
proc_tty_canon_check_lf:
        cain    11,012                 ; bare LF is also a newline
        jrst    proc_tty_canon_newline
        caie    11,010                 ; BS
        cain    11,0177                ; DEL
        jrst    proc_tty_canon_erase
        caie    11,025                 ; ^U
        jrst    proc_tty_canon_not_kill
        trnn    13,02                  ; echo each erased column when enabled
        jrst    proc_tty_canon_kill_store
        push    17,7
proc_tty_canon_kill_loop:
        skipn   0(17)
        jrst    proc_tty_canon_kill_done
        sos     0(17)
        move    1,10
        pushj   17,proc_tty_echo_erase
        jrst    proc_tty_canon_kill_loop
proc_tty_canon_kill_done:
        sub     17,kconst_1_1
proc_tty_canon_kill_store:
        and     6,[-0400]              ; length = 0
        movem   6,0(12)
        jrst    proc_tty_canon_repeat
proc_tty_canon_not_kill:
        caie    11,004                 ; ^D
        jrst    proc_tty_canon_not_eof
        jumpn   7,proc_tty_canon_partial_eof
        tlo     6,1                    ; EOF is bit 18, low bit of left half
        iori    6,0200000              ; READY for an empty ^D
        jrst    proc_tty_canon_eof_store
proc_tty_canon_partial_eof:
        iori    6,0200000              ; submit nonempty partial line
proc_tty_canon_eof_store:
        movem   6,0(12)
        jrst    proc_tty_canon_take
proc_tty_canon_not_eof:
        cail    7,0170                 ; 120-byte bounded canonical line
        jrst    proc_tty_canon_full
        ; Cooked DAIMOS input is systemwide SIXBIT text.  Fold lowercase
        ; before both storage and echo, then reject printable non-SIXBIT.
        caige   11,0141                ; 'a'
        jrst    proc_tty_canon_sixbit_range
        caile   11,0172                ; 'z'
        jrst    proc_tty_canon_sixbit_range
        subi    11,040                 ; ASCII lowercase -> uppercase
proc_tty_canon_sixbit_range:
        caige   11,040
        jrst    proc_tty_canon_repeat
        caile   11,0137                ; '_' is highest ASCII SIXBIT glyph
        jrst    proc_tty_canon_full    ; bell + retry
        move    4,6
        and     4,[-0400]
        movei   5,1(7)
        ior     4,5
        movem   4,0(12)                ; commit length before helper call
        move    1,12
        move    2,7
        move    3,11
        pushj   17,proc_tty_line_put
        trnn    13,02
        jrst    proc_tty_canon_repeat
        caige   11,040
        jrst    proc_tty_canon_repeat
        caile   11,0176
        jrst    proc_tty_canon_repeat
        move    1,10
        move    2,11
        pushj   17,proc_tty_echo
        jrst    proc_tty_canon_repeat
proc_tty_canon_newline:
        iori    6,0600000              ; READY|NL
        movem   6,0(12)
        trnn    13,02
        jrst    proc_tty_canon_take
        move    1,10
        movei   2,015
        pushj   17,proc_tty_echo
        move    1,10
        movei   2,012
        pushj   17,proc_tty_echo
        jrst    proc_tty_canon_take
proc_tty_canon_erase:
        jumpe   7,proc_tty_canon_repeat
        subi    7,1
        and     6,[-0400]
        ior     6,7
        movem   6,0(12)
        trnn    13,02
        jrst    proc_tty_canon_repeat
        move    1,10
        pushj   17,proc_tty_echo_erase
        jrst    proc_tty_canon_repeat
proc_tty_canon_full:
        trnn    13,02
        jrst    proc_tty_canon_repeat
        move    1,10
        movei   2,007
        pushj   17,proc_tty_echo
proc_tty_canon_repeat:
        movni   1,3
        jrst    proc_tty_canon_return
proc_tty_canon_raw:
        move    1,11
        andi    1,0177
        jrst    proc_tty_canon_return
proc_tty_canon_bad:
        seto    1,
        jrst    proc_tty_canon_return
proc_tty_canon_take:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        ; Submission is non-draining.  READCHAR retries through line_take;
        ; READ_WORDS consumes the complete packed READY line directly.
        jrst    kret_neg3
proc_tty_canon_return:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

; Allocate one 21-word canonical line on demand. The local base is also
; the MM output slot; pass its address as the native fifth stack argument.
proc_tty_line_ensure:
        push    17,10
        move    10,1
        pushj   17,proc_tty_line_base_get
        jumpn   1,tty_ensure_return_v20261210_1
        push    17,1
        movei   5,(17)
        push    17,5
        movei   3,02000(10)
        movei   1,025
        movei   2,3
        movei   4,0
        pushj   17,mm_alloc
        sub     17,kconst_1_1
        jumpn   1,tty_ensure_fail_v20261210_1
        move    1,(17)
        movei   2,025
        pushj   17,fs_zero_words
        move    1,10
        move    2,(17)
        pushj   17,proc_tty_line_base_set
tty_ensure_pop_v20261210_1:
        pop     17,1
tty_ensure_return_v20261210_1:
        pop     17,10
        popj    17,
tty_ensure_fail_v20261210_1:
        setzm   (17)
        jrst    tty_ensure_pop_v20261210_1

; Packed TTY output, including the conventional erase sequence.
proc_tty_echo:
        andi    1,077
        lsh     1,010
        andi    2,0377
        ior     1,2
        jrst    native_sys_putchar_call
proc_tty_echo_erase:
        push    17,10
        move    10,1
        movei   2,010
        pushj   17,proc_tty_echo
        move    1,10
        movei   2,040
        pushj   17,proc_tty_echo
        move    1,10
        movei   2,010
        pop     17,10
        jrst    proc_tty_echo


        .text
        .equ PROC_FDCTL_OFFSET,024
        .globl proc_tty_read_enter
        .globl proc_tty_input
        .globl proc_tty_output
        .globl proc_event_send
        .globl proc_current_ptr
        .globl native_sys_getchar_call
        .globl native_sys_putchar_call
; The TTY package owns byte admission, foreground signal dispatch and
; device routing. The fixed process layer owns events, sessions and MM.
        .globl proc_control_tty_owned
; Shared current-session lookup. AC2/3 are preserved. AC1 is tty or
; -1, AC4 is caller pgrp, AC6 is control, AC7 is the attached record.
; Only NO_TTY (not DETACHED or malformed ownership) falls back to CTY.
tty_current_owned_v20261210_19:
        move    4,proc_current_ptr
        pushj   17,proc_control_tty_owned
        tlne    6,0770000
        jrst    tty_current_group_v20261210_19
        setz    1,
tty_current_group_v20261210_19:
        move    4,proc_current_ptr
        hrrz    4,(4)
        andi    4,0377
        popj    17,

/** @brief Enter or resume a blocking read on the current controlling TTY. */
proc_tty_read_enter:
proc_tty_read_enter_retry:
        pushj   17,tty_current_owned_v20261210_19
        jumpl   1,kret_neg1
        tlne    6,016                 ; pending native INT/TERM/HUP
        jrst    kret_neg1
        trne    6,1
        jrst    kret_neg1
        tlne    6,0770000
        jrst    tty_read_fg_v20261210_19
        popj    17,                   ; NO_TTY historical CTY
tty_read_fg_v20261210_19:
        ldb     3,[POINT 8,7,27]
        camn    3,4
        popj    17,
        move    1,4                   ; stop current background pgrp
        movei   2,3
        movei   3,1
        pushj   17,proc_event_send
        jumpn   1,kret_neg1
        jrst    proc_tty_read_enter_retry

/** @brief Route a hardware input byte to its owning foreground group. */
proc_tty_input:
        move    3,1                   ; tty; AC2=character
        pushj   17,tty_current_owned_v20261210_19
        jumpl   1,kret_neg1
        came    1,3
        jrst    kret_neg1
        andi    2,0177
        tlne    6,0770000
        jrst    proc_tty_input_attached
        jrst    tty_input_byte_v20261210_19
proc_tty_input_attached:
        ldb     5,[POINT 8,7,27]
        jumpe   5,kret_neg1
        came    5,4
        jrst    kret_neg1
        ldb     6,[POINT 3,7,10]       ; canonical/echo/signals mode
        trnn    6,04
        jrst    proc_tty_input_mode
        caie    2,3
        jrst    proc_tty_input_tstp
        move    1,5
        setz    2,                    ; SYS_EVENT_INT
        movei   3,1
        pushj   17,proc_event_send
        jrst    kret_neg1
proc_tty_input_tstp:
        caie    2,032
        jrst    proc_tty_input_mode
        move    1,5
        movei   2,3                    ; SYS_EVENT_TSTP
        movei   3,1
        pushj   17,proc_event_send
        jumpn   1,kret_neg1
        jrst    kret_neg3
proc_tty_input_mode:
        trne    6,01
        jrst    tty_canon_input_v20261210_6
tty_input_byte_v20261210_19:
        move    1,2
        popj    17,

/** @brief Pack one output byte for the validated controlling TTY. */
proc_tty_output:
        move    2,1
        pushj   17,tty_current_owned_v20261210_19
        jumpl   1,kret_neg1
        lsh     1,010
        andi    2,0377
        ior     1,2
        popj    17,

        .globl tty_sys_getchar_v20261210_19
tty_sys_getchar_v20261210_19:
        pushj   17,proc_tty_read_enter
        jumpl   1,kret_neg1
        push    17,1                   ; logical controlling TTY
        pushj   17,tty_line_take_v20261210_6  ; drain cooked data before hardware
        came    1,[-3]
        jrst    native_sys_getchar_buffered
        move    1,(17)                 ; restore logical TTY
native_sys_getchar_again:
        pushj   17,native_sys_getchar_call
        jumpl   1,native_sys_getchar_error
        move    2,1                    ; character
        pop     17,1                   ; logical TTY
        pushj   17,proc_tty_input
        camn    1,[-3]                 ; consumed/editing/signal: retry
        jrst    tty_sys_getchar_v20261210_19
        popj    17,
native_sys_getchar_buffered:
native_sys_getchar_error:
        sub     17,kconst_1_1
        popj    17,

        .globl tty_sys_putchar_v20261210_19
tty_sys_putchar_v20261210_19:
        pushj   17,proc_tty_output
        jumpl   1,kret_neg1
        jrst    native_sys_putchar_call
