/**
 * @file block_decompressor.inc
 * @brief Shared fixed-low-core 53-word block decoder for Stage-1 and KCORE.
 *
 * All internal jumps target d6b_low_base plus the offset of
 * their local label relative to d6b_image_start.  Stage-1 may
 * copy this compiled image from any location to executive address 000062
 * and execute it independently. The identical source is linked as the
 * first KCORE TEXT object at address 000062. Its compressed wire format
 * and six-register streaming state are unchanged from block v1441.
 *
 * Compared with the original 61-instruction v1452 fixed image, this
 * combines the input count check with SOJL, inverts the final literal
 * branch, uses CAIN/AOJA for one-word zero runs, extracts the length
 * with LDB from an in-image byte pointer, and constructs the backward
 * match source with indexed MOVNI. Result: 52 executable instructions
 * plus one byte-pointer word, zero static DATA/BSS and relocations.
 *
 * Preserve all file-data validation here. The VFS adapter verifies
 * compressed extent consumption, input refill and available buffers.
 * Both executable code and the inline byte pointer are copied to 062.
 */
        .equ d6b_low_base,000062
        .text
        .globl d6codec_block_fixed
        .globl d6codec_block_core
        .globl d6b_image_start
        .globl d6b_image_end
; Fixed low-core block LZ/RLE decoder entry shared by KCORE and boot loaders.
d6codec_block_fixed:
; Streaming core alias: resume pending literal or decode next command using the existing register state.
d6codec_block_core:
; Start of the decoder copy image; internal targets use fixed low core 000062.
d6b_image_start:
        jumpn   11,d6b_low_base+(d6b_literal-d6b_image_start)

d6b_command:
        jumpe   13,d6b_low_base+(d6b_success-d6b_image_start)
        sojl    4,d6b_low_base+(d6b_need_input-d6b_image_start)
        move    0,0(3)
        aoj     3,
        trne    0,0777777              ; reserved low 18 bits
        jrst    d6b_low_base+(d6b_error-d6b_image_start)
        ldb     6,d6b_low_base+(d6b_length_pointer-d6b_image_start)
        aoj     6,                      ; length 1..128
        sub     13,6
        jumpl   13,d6b_low_base+(d6b_error-d6b_image_start)
        hlrz    7,0                     ; distance is LH low 9 bits
        andi    7,0777
        lsh     0,-042                 ; opcode bits 35..34
        jumpe   0,d6b_low_base+(d6b_literal_header-d6b_image_start)
        caie    0,1
        jrst    d6b_low_base+(d6b_match_header-d6b_image_start)
        jumpn   7,d6b_low_base+(d6b_error-d6b_image_start)
        setzm   0(12)
        cain    6,1                     ; skip AOJA for lengths > 1
        aoja    12,d6b_low_base+(d6b_command-d6b_image_start)    ; one-word zero run

d6b_zero_blt:
        hrlz    0,12                    ; source = zero seed
        hrri    0,1(12)                 ; destination after zero seed
        jrst    d6b_low_base+(d6b_copy_blt-d6b_image_start)

d6b_match_header:
        caie    0,2
        jrst    d6b_low_base+(d6b_error-d6b_image_start)
        movni   5,1(7)                 ; -(distance_field + 1)
        add     5,12                   ; match source address
        camge   5,14                   ; source must not precede origin
        jrst    d6b_low_base+(d6b_error-d6b_image_start)
        hrlz    0,5                    ; BLT source from match history

; The literal path enters here after updating its source/refill state.
d6b_copy_set_dest:
        hrr     0,12                   ; destination = output cursor
; The zero-run path enters here with a destination one past its seed.
d6b_copy_blt:
        add     12,6                   ; advance output cursor
        blt     0,-1(12)              ; copy through last destination
        jumpe   11,d6b_low_base+(d6b_command-d6b_image_start)

; A pending literal not completed by the current input window resumes
; from d6b_literal after the VFS adapter supplies the next window.
d6b_need_input:
        movei   0,1
        popj    17,
d6b_error:
        seto    0,
        popj    17,
d6b_success:
        setz    0,
        popj    17,

d6b_literal_header:
        jumpn   7,d6b_low_base+(d6b_error-d6b_image_start)
        move    11,6                   ; literal words not yet copied
d6b_literal:
        jumpe   4,d6b_low_base+(d6b_need_input-d6b_image_start)
        move    6,11                   ; choose min(pending,available)
        camle   6,4
        move    6,4
        hrlz    0,3                    ; literal source from input window
        add     3,6                    ; update input pointer before BLT
        sub     4,6                    ; consume input window
        sub     11,6                   ; outstanding literal count
        jrst    d6b_low_base+(d6b_copy_set_dest-d6b_image_start)

        ; Byte pointer is part of the installed fixed-low-core image.
        ; LDB must not reference a Stage-1 literal-pool address.
        ; POINT 7,0,8 extracts bits 33..27 of AC0 (P=27, S=7).
d6b_length_pointer:
        .word   0330700000000

; Exclusive end of the fixed decoder image, including its inline length byte pointer.
d6b_image_end:
