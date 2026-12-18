/**
 * @file dcs_io.s
 * @brief Resident PDP-6 Type 630 DCS terminal-multiplexer driver.
 *
 * The hardware has one receiver scanner for all sixteen lines. Readers name
 * the line they want; a scanner result for another line is deferred in that
 * logical TTY's existing process-session record by proc_tty_pending_store().
 * One MRES receive word and one event word are therefore sufficient for all
 * DCS lines, avoiding fixed per-line resident RAM.
 *
 * On the PDP-6 interface DCSA 0300 owns scanner control and character DATAO,
 * while DCSB 0304 reports the stopped receiver line through CONI and selects
 * the send-buffer line through CONO. The scanner is armed only while a reader
 * is waiting and is disabled after PI service until the consuming path rearms
 * it, so dcs_rx_word cannot be overwritten by a second line.
 *
 * The current KA10 simulator exposes its historical WAITS convention:
 * line numbers are biased by two and DATAO DCSB sends to the explicitly
 * selected buffer. Translate only at the device boundary; the common
 * logical TTY and mailbox remain zero-based. Do not change PDP-6 I/O.
 */

        .text
        .globl dcs_pi_handler
        .globl dcs_pi_tail
        .globl dcs_getchar
        .globl dcs_putchar
        .globl proc_tty_pending_take
        .globl proc_tty_pending_store
        .globl proc_wait_event_intr
        .globl proc_wakeup_event
        .globl pdp10_pi_handler_return
        .globl kret_ok
        .globl kret_arg
        .globl kret_neg2

/**
 * @brief Capture one armed stopped-scanner receive byte.
 * PDP-6 uses PI4 so the Type-136 PI3 data channel can preempt this
 * handler, including its process wakeup scan. KA10 retains PI2.
 * @return Does not return normally; jumps to pdp10_pi_handler_return.
 *
 * AC1 is clobbered; AC2, AC3, and AC17 are preserved for the generic PI ABI.
 * dcs_rx_word is zero when empty and packed(line,byte)+1 when ready, keeping
 * line 0/NUL distinct from the empty marker. If a word is already pending the
 * scanner is simply disabled, preventing overwrite until a reader consumes it.
 */
dcs_pi_handler:
        ; Shared level: stopped AND assigned to this PI. An idle scanner
        ; must not fabricate a byte during CTY/GE or RM10 service.
        coni 0300,1
        andi 1,017
        .ifdef DAIMOS_KA10
        caie 1,012
        .else
        caie 1,014
        .endif
        jrst dcs_pi_tail
        skipe dcs_rx_word
        jrst dcs_pi_disable
        coni 0304,1
        andi 1,077
        .ifdef DAIMOS_KA10
        subi 1,2                     ; WAITS line number -> physical line
        .endif
        lsh 1,010
        movem 1,dcs_rx_word
        datai 0304,1
        andi 1,0377
        iorm 1,dcs_rx_word
        aos dcs_rx_word
        setom dcs_rx_event
        movei 1,dcs_rx_event
        pushj 17,proc_wakeup_event
dcs_pi_disable:
        cono 0300,0
        jrst dcs_pi_tail
; Patchable DCS PI continuation after scanner service or an unrelated
; interrupt.
dcs_pi_tail:
        jrst pdp10_pi_handler_return

/**
 * @brief Return one byte from exactly one requested DCS line.
 * @param AC1 Requested physical DCS line 0..15.
 * @return AC1 = byte 0..0377, or a negative status from the event wait path;
 *         invalid line numbers return DCS_E_ARG (-1).
 *
 * The requested line is saved on the AC17 stack across calls into process/TTY
 * helpers. Before arming the scanner the routine clears dcs_rx_event and then
 * rechecks dcs_rx_word, closing the interrupt-versus-sleep lost-wakeup race.
 * A byte for another scanner line is moved into that logical TTY's packed
 * pending field and its readers are awakened before scanning resumes.
 */
dcs_getchar:
        caile 1,017
        jrst kret_arg
        push 17,1
dcs_getchar_loop:
        move 1,(17)
        addi 1,1                     ; DCS line N is logical TTY N+1
        pushj 17,proc_tty_pending_take
        jumpge 1,dcs_getchar_done

        move 2,dcs_rx_word
        jumpn 2,dcs_getchar_ready
        setzm dcs_rx_event
        ; Clear-before-arm plus the second ready check prevents lost wakeups.
        .ifdef DAIMOS_KA10
        cono 0300,000012
        .else
        cono 0300,000014
        .endif
        skipe dcs_rx_word
        jrst dcs_getchar_loop
        movei 1,dcs_rx_event
        pushj 17,proc_wait_event_intr
        jumpn 1,dcs_getchar_done
        jrst dcs_getchar_loop

dcs_getchar_ready:
        setzm dcs_rx_word
        subi 2,1
        ldb 3,[POINT 6,2,27]
        camn 3,(17)
        jrst dcs_getchar_ready_ours
        move 1,3
        addi 1,1
        andi 2,0377
        pushj 17,proc_tty_pending_store
        ; Wake a reader of the line for which this byte was deferred.
        setom dcs_rx_event
        movei 1,dcs_rx_event
        pushj 17,proc_wakeup_event
        jrst dcs_getchar_loop

dcs_getchar_ready_ours:
        move 1,2
        andi 1,0377
dcs_getchar_done:
        sub 17,kconst_1_1
        popj 17,

/**
 * @brief Send one byte through the Type 630 send buffer.
 * @param AC1 DCS_PACK(line, byte), with physical line 0..15.
 * @return AC1 = DCS_E_OK (0), DCS_E_ARG (-1), or DCS_E_TIMEOUT (-2).
 *
 * AC2..AC4 are scratch. On PDP-6, honor the simulator's DCSB TX-ready
 * contract. Only the select/test/write transaction excludes PI6; disk
 * interrupts remain available and a stalled line has a bounded wait.
 */
dcs_putchar:
        ldb 2,[POINT 6,1,27]
        caile 2,017
        jrst kret_arg
        .ifdef DAIMOS_KA10
        cono 0304,2(2)               ; KA10 simulator's biased send line
        andi 1,0377
        datao 0304,1                 ; explicitly selected send buffer
        .else
        andi 1,0377
        movei 4,0200000              ; bounded poll, as for CTY output
dcs_putchar_try:
        coni 0004,3
        cono 0004,01002              ; serialize the shared send selector
        cono 0304,0(2)
        conso 0304,0100              ; selected line accepts a byte
        jrst dcs_putchar_stall
        datao 0300,1
        trne 3,000002
        cono 0004,02002
        jrst kret_ok
dcs_putchar_stall:
        trne 3,000002
        cono 0004,02002
        sojg 4,dcs_putchar_try
        jrst kret_neg2               ; never claim an unaccepted byte
        .endif
        jrst kret_ok

        .bss
/** packed(line,byte)+1 receive mailbox; zero means no scanner result pending. */
dcs_rx_word:
        .block 1
/** Process-event word for readers sleeping on receiver-scanner progress. */
dcs_rx_event:
        .block 1
