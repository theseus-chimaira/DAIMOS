; SIXMD presentation renderer, native 9-bit C character pointers.
; AC1 output fd, AC2 NUL-terminated source. Return 0 or 1.
; Preserve the existing heading, case-escape and emphasis rules.
; AC10 fd, AC11 primed/current byte pointer, AC12 heading flag.
        .text
        .globl sixmd_render_line
; Render a native C string as one SIXMD line, handling headings, case escapes and emphasis; return output status.
sixmd_render_line:
        ldb 3,2
        caie 3,045              ; %S format marker is not displayed
         jrst sixmd_enter
        move 4,2
        ildb 3,4
        cain 3,0123
         jrst sixmd_empty
sixmd_enter:
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        move 011,2
        setz 012,
        ldb 2,011
sixmd_heading:
        cain 2,043              ; '#'
         jrst sixmd_hash
        jumpe 012,sixmd_char
        cain 2,040
         jrst sixmd_space
        jrst sixmd_char
sixmd_hash:
        movei 012,1
        ildb 2,011
        jrst sixmd_heading
sixmd_space:
        ildb 2,011
        caie 2,0100             ; optional @? semantic anchor
         jrst sixmd_char
        move 3,011
        ildb 4,3
        caie 4,077
         jrst sixmd_char
        move 011,3
sixmd_next:
        ildb 2,011
sixmd_char:
        jumpe 2,sixmd_eol
        cain 2,0100
         jrst sixmd_case
        cain 2,0134             ; backslash escapes the next non-NUL
         jrst sixmd_escape
        cain 2,052              ; remove emphasis markers
         jrst sixmd_next
sixmd_put:
        move 1,010
        pushj 17,u_putc
        jumpe 1,sixmd_next
        jrst sixmd_fail
sixmd_case:
        ildb 2,011
        cain 2,0100
         jrst sixmd_put
        cail 2,0101
         caile 2,0132
          jrst sixmd_fail
        addi 2,040
        jrst sixmd_put
sixmd_escape:
        move 3,011
        ildb 4,3
        jumpe 4,sixmd_put
        move 2,4
        move 011,3
        jrst sixmd_put
sixmd_eol:
        move 1,010
        pushj 17,u_crlf
        jumpn 1,sixmd_fail
        jumpe 012,sixmd_done
        move 1,010
        pushj 17,u_crlf
        jumpe 1,sixmd_done
sixmd_fail:
        movei 1,1
sixmd_done:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
sixmd_empty:
        setz 1,
        popj 17,
