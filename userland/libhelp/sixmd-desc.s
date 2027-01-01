; Native SIXMD descriptor decoder. The shared daimos-tools C decoder
; defines the portable reference and file contract (sixmd-desc.h).
; Local word addresses, native71. All admitted indices are bounded by
; the validated descriptor; each native word is already exactly 36 bits.
        .abi native71
        .text
        .globl sixmd_desc_option
        .globl sixmd_desc_operand
        .globl sixmd_desc_validate

; AC1 descriptor, AC2 option index (three 12-bit cells per word).
sixmd_desc_option:
        idivi 2,3
        add 1,2
        imuli 3,014
        move 1,1(1)
        lsh 1,-030(3)
        andi 1,07777
        popj 17,

; AC1 descriptor, AC2 operand index. Skip the option words and reuse
; the raw SIXBIT accessor for the six-bit operand cells.
sixmd_desc_operand:
        ldb 3,[POINT 6,(1),27]
        addi 3,2
        idivi 3,3
        add 1,3
        addi 1,1
        jrst u_s6_digit

; AC1 descriptor, AC2 exact word count. No extra stack or saved ACs.
; Stream option cells and operand cells with byte pointers. AC2 is a
; seen bitmap for options, then the previous operand. AC4/5 hold
; remaining option/operand counts, AC6 the respective padding count.
; AC0 retains operand padding across the option scan.
sixmd_desc_validate:
        jumpe 1,scd_bad
        jumpe 2,scd_bad
        tlne 2,0777777
         jrst scd_bad
        caile 2,021
         jrst scd_bad
        move 3,(1)
        move 4,3
        lsh 4,-016
        came 4,[014707102]      ; SIXBIT SCD, version 2
         jrst scd_bad
        move 7,3
        andi 7,6
        cain 7,6
         jrst scd_bad
        ldb 4,[POINT 6,3,27]
        ldb 5,[POINT 5,3,32]
        jumpn 4,scd_counts
        jumpn 7,scd_bad
scd_counts:
        caile 4,044             ; 36 options
         jrst scd_bad
        caile 5,027             ; 23 operands
         jrst scd_bad
        ; Exactly one header plus ceil(o/3) + ceil(a/6) words.
        move 6,5
        addi 6,5
        idivi 6,6
        move 3,6
        movei 0,5
        sub 0,7
        move 6,4
        addi 6,2
        idivi 6,3
        add 3,6
        addi 3,1
        came 3,2
         jrst scd_bad
        movei 6,2
        sub 6,7
        setz 2,
        hrli 1,001400           ; P=0: first ILDB advances past header
        jumpe 4,scd_option_pad
scd_option:
        ildb 3,1
        move 7,3
        andi 7,077
        caile 7,011             ; class 0 through SCD_STRING, no reserved bits
         jrst scd_bad
        lsh 3,-6
        cail 3,041
         caile 3,072
          jrst scd_digit
        subi 3,041
        jrst scd_seen
scd_digit:
        cail 3,020
         caile 3,031
          jrst scd_bad
        addi 3,012              ; digits map to bitmap bits 26..35
scd_seen:
        movei 7,1
        lsh 7,(3)
        tdne 2,7
         jrst scd_bad
        ior 2,7
        sojg 4,scd_option
scd_option_pad:
        jumpe 6,scd_operand_start
scd_opad:
        ildb 3,1
        jumpn 3,scd_bad
        sojg 6,scd_opad
scd_operand_start:
        ; The option stream ends on a word boundary (or on the header).
        ; Change only byte size; the first ILDB starts the operand stream.
        hrli 1,000600
        move 6,0
        setz 2,
        jumpe 5,scd_operand_pad
scd_operand:
        ildb 3,1
        move 7,3
        andi 7,017
        cail 7,1
         caile 7,011
          jrst scd_bad
        trnn 2,020
         jrst scd_repeat
        trnn 3,020
         jrst scd_bad
scd_repeat:
        trne 2,040
         jrst scd_bad
        move 2,3
        sojg 5,scd_operand
scd_operand_pad:
        jumpe 6,scd_good
scd_apad:
        ildb 3,1
        jumpn 3,scd_bad
        sojg 6,scd_apad
scd_good:
        movei 1,1
        popj 17,
scd_bad:
        setz 1,
        popj 17,
