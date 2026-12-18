/**
 * @file stage1.s
 * @brief PDP-6 Type-236 drum DBOOT Stage-1 loader for compressed KINIT.
 *
 * Stage0 loads this read-in image at 000060. It scans drum units 0..3 for the
 * same DBC/DB0/DB1/DBX set metadata used by DSK, reconstructs one round-robin
 * stream across all members, skips bad runs, and stages the compressed payload
 * above the final image. The shared block LZ/RLE decoder is copied to 000060 and
 * expands KINIT at 030000 before entry.
 *
 * Type-236 media addresses are 16-word groups; DAIMOS DBOOT blocks are 128
 * words. Transfers use the Type-167 processor synchronously with bounded waits.
 * At KINIT handoff AC17 points just above the image, AC1=0, and AC2 is the
 * DBOOT member-count hint; other Stage-1 scratch registers are non-contractual.
 */
;
; This is the paper-tape/RIM Stage1 image.
; It scans DRM236 units 0..3, accepts
; compact DBC or DB0/DB1/DBX metadata,
; reconstructs a round-robin compressed
; image stream across one to four
; members, skips each member's bad-run
; table, stages the block LZ/RLE payload after
; its final image range, expands it at
; 030000, and jumps to the relative entry.
;
; Stream header:
;   0  SIXBIT DAIMON
;   1  uncompressed_words,,entry_offset
;   2  compressed_words,,0
;   3+ block LZ/RLE payload

        .text
        .globl __start
        .entry __start
; Drum loader entry; initialize the temporary stack and scan DBOOT member units.
__start:
        ; Keep the Stage1 pushdown list below the KINIT load window.
        ; Stage1 plus BSS occupies only low core, while KINIT always starts at
        ; 030000.  Starting at 020000 therefore leaves 4096 words of stack
        ; headroom and cannot be overwritten as KINIT grows toward top of core.
        movei 017,020000
        setom 000040
        setom 000041
        setzm any_read_ok
        setzm found_mask
        setzm member_mask
        setom current_unit
stage1_unit_loop:
        aos 02,current_unit
        cail 02,04
        jrst stage1_units_done
stage1_try_unit:
        pushj 017,locate_unit
        jumpe 01,stage1_next_unit
        move 02,03
        movei 03,01
        lsh 03,0(02)
        iorb 03,found_mask
        camn 03,member_mask
        jrst stage1_units_done
stage1_next_unit:
        jrst stage1_unit_loop

stage1_units_done:
        move 02,any_read_ok
        jumpe 02,fail_nodrm
        move 05,member_mask
        jumpe 05,fail_noset
        andcm 05,found_mask
        jumpn 05,fail_noset

stage1_have_set:
        setom stream_member
        pushj 017,read_next_stream_sector
        jumpe 01,fail_khead

        move 02,buffer
        came 02,daimon_magic
        jrst fail_khead
stage1_magic_ok:
        hlrz 03,buffer+000001
        hrrz 04,buffer+000001
        jumpe 03,fail_khead
        caml 04,03
        jrst fail_khead
        movei 05,030000
        add 05,03
        movem 05,kinit_stack_base
        movei 05,030000
        add 05,04
        movem 05,entry_addr

        hlrz 011,buffer+000002
        movem 011,compressed_words
        jumpn 011,stage1_compressed_stream
        ; LOWMEM raw stream: load the final image directly.  This avoids the
        ; image-plus-compressed-staging requirement, which cannot fit in 32K.
        hlrz 011,buffer+000001
        movei 010,030000
        jrst stage1_stream_begin
stage1_compressed_stream:
        ; Stage compressed words immediately after the final uncompressed image.
        ; The source is therefore disjoint from the destination during expansion.
        move 010,kinit_stack_base
stage1_stream_begin:
        movei 06,buffer+000003
        movei 07,0175
        pushj 017,copy_stream_words
        jumpe 01,load_image_done
load_image_loop:
        pushj 017,read_next_stream_sector
        jumpe 01,fail_read
        movei 06,buffer
        movei 07,0200
        pushj 017,copy_stream_words
        jumpn 01,load_image_loop
load_image_done:
        skipn compressed_words
        jrst stage1_enter_kinit
        ; The DRM read-in itself starts at 000060.  Install the fixed decoder
        ; only from the late handoff code, which lies above its destination.
        jrst stage1_handoff

; Locate DBOOT on current_unit.
; AC1 = 1 if a usable descriptor was stored.
locate_unit:
        setzm bad_count
        setom scan_sector
locate_scan_next:
        aos 02,scan_sector
        cail 02,0200
        jrst return_zero
        pushj 017,read_current_unit_block
        jumpe 01,locate_scan_next
        aos any_read_ok
        hlrz 02,buffer
        cain 02,0444243
        jrst locate_dbc
        caie 02,0444220
        jrst return_zero

locate_db0:
        move 02,scan_sector
        movem 02,boot_locator
        pushj 017,parse_db0_badmap
        jumpe 01,locate_scan_next
        skipn db1_count
        jrst locate_no_db1
        hrrz 02,buffer+000021
        movem 02,last_badmap_sector
        pushj 017,read_current_unit_block
        jumpe 01,locate_scan_next
        move 06,db1_count
        addm 06,bad_count
        movei 07,bad_words+000020
        hrli 07,buffer
        blt 07,bad_words+000217
locate_no_db1:
        aos 02,last_badmap_sector
        movei 05,bad_words
        move 04,bad_count
        pushj 017,bad_map_skip
        movem 02,located_dboot_loc
        pushj 017,read_current_unit_block
        jumpe 01,locate_scan_next
        hlrz 02,buffer
        caie 02,0444270
        jrst locate_scan_next

parse_descriptor:
        move 02,buffer+000005
        move 03,02
        lsh 03,-020
        andi 03,017
        cail 03,04
        jrst return_zero
parse_desc_index_ok:
        move 04,02
        lsh 04,-024
        move 05,02
        lsh 05,-014
        andi 05,017
        jumpe 05,return_zero
parse_desc_member_ok:
        movei 07,01
        lsh 07,0(03)
        tdnn 07,04
        jrst return_zero

        move 01,member_mask
        jumpe 01,parse_desc_first
        came 01,04
        jrst return_zero
parse_desc_mask_ok:
        move 01,member_count
        came 01,05
        jrst return_zero
        jrst parse_desc_store

parse_desc_first:
        movem 04,member_mask
        movem 05,member_count

parse_desc_store:
        move 05,current_unit
        movem 05,member_unit(03)
        lsh 05,020
        ior 05,located_dboot_loc
        move 06,03
        lsh 06,-01
        addi 06,000040
        trne 03,01
        jrst parse_desc_handoff_rh
        hrlm 05,0(06)
        jrst parse_desc_handoff_done
parse_desc_handoff_rh:
        hrrm 05,0(06)
parse_desc_handoff_done:
        move 05,located_dboot_loc
        aoj 05,
        movem 05,member_next_sector(03)
        move 05,bad_count
        movem 05,member_bad_count(03)
        move 07,03
        lsh 07,04
        move 06,03
        lsh 06,07
        add 07,06
        addi 07,member_bad_words
        movem 07,member_bad_ptr(03)
        movei 06,000217(07)
        hrli 07,bad_words
        blt 07,0(06)
        movei 01,01
        popj 017,
; DB0 RH: VERSION3 | DB0_RUN_COUNT6 | DB1_RUN_COUNT9.
; Bad runs are packed two 18-bit descriptors per word.
parse_db0_badmap:
        hrrz 03,buffer
        move 04,03
        andi 04,0777
        movem 04,db1_count
        move 06,03
        lsh 06,-011
        andi 06,077
        movem 06,bad_count
        movei 07,bad_words
        hrli 07,buffer+000001
        blt 07,bad_words+000017
        move 02,scan_sector
        movem 02,last_badmap_sector
        jrst return_one

; Advance AC2 past every bad run containing it.
; AC4 = run count, AC5 = packed bad-run table.
bad_map_skip:
        jumpe 04,bad_map_skip_done
bad_map_word_loop:
        hlrz 03,0(05)
        pushj 017,bad_half_skip
        soje 04,bad_map_skip_done
        hrrz 03,0(05)
        pushj 017,bad_half_skip
        aoj 05,
        sojg 04,bad_map_word_loop
bad_map_skip_done:
        popj 017,

; AC3 = START_SECTOR10 | RUN_LENGTH_MINUS_ONE8, AC2 = candidate.
bad_half_skip:
        move 07,03
        lsh 07,-010
        camge 02,07
        popj 017,
        andi 03,0377
        addi 03,01
        add 03,07
        caml 02,03
        popj 017,
        move 02,03
        popj 017,

locate_descriptor:
        movem 02,located_dboot_loc
        jrst parse_descriptor

locate_dbc:
        movei 02,000377
        movem 02,boot_locator
        skipn 02,scan_sector
        jrst locate_descriptor
return_zero:
        setz 01,
        popj 017,

read_next_stream_sector:
read_next_member:
        aos 06,stream_member
        andi 06,03
        movei 03,01
        lsh 03,0(06)
        tdnn 03,member_mask
        jrst read_next_member
        movem 06,stream_member
        move 02,member_next_sector(06)
        pushj 017,skip_member_bad_sectors
        movem 02,member_next_sector(06)
        aos member_next_sector(06)
        move 05,member_unit(06)
        jrst read_drm_block

skip_member_bad_sectors:
        move 05,member_bad_ptr(06)
        move 04,member_bad_count(06)
        jrst bad_map_skip

copy_stream_words:
        jumpe 011,copy_stream_done
copy_stream_loop:
        move 04,0(06)
        movem 04,0(010)
        aoj 06,
        aoj 010,
        soje 011,copy_stream_done
        sojg 07,copy_stream_loop
        jrst return_one
copy_stream_done:
        jrst return_zero

read_current_unit_block:
        move 05,current_unit
        ; Fall through: AC2 = member-local 128-word block, AC5 = unit.

read_drm_block:
        ; Type-236 address = unit<<16 | block<<3.  The drum controller
        ; addresses 16-word groups while DAIMOS uses 128-word blocks.
        lsh 05,020
        lsh 02,03
        ior 02,05

        ; Type-167 read list: -128 words,,buffer.  No PI bits are enabled in
        ; Stage1; completion is polled exactly as in the early kernel driver.
        cono 0010,0
        move 06,[-0200,,0]
        hrri 06,buffer
        datao 0010,06
        datao 0400,02
        cono 0400,0000260
        cono 0400,0000230

        ; A request may wait almost one complete drum revolution.  Use the
        ; kernel driver's bounded multi-pass wait so SIMH instruction-rate
        ; scaling and real hardware both have adequate completion time.
        movei 07,010
read_drm_dp_outer:
        movei 05,0777777
read_drm_dp_wait:
        coni 0010,06
        trne 06,0100060
        jrst read_drm_fail
        trne 06,0000010
        jrst read_drm_dp_done
        sojg 05,read_drm_dp_wait
        sojg 07,read_drm_dp_outer
        jrst read_drm_fail

read_drm_dp_done:
        cono 0010,0
        movei 07,010
read_drm_dr_outer:
        movei 05,0777777
read_drm_dr_wait:
        coni 0400,06
        trne 06,0001000
        jrst read_drm_fail
        trne 06,0000100
        jrst read_drm_success
        sojg 05,read_drm_dr_wait
        sojg 07,read_drm_dr_outer

read_drm_fail:
        cono 0010,0
        cono 0400,0200270
        jrst return_zero

read_drm_success:
        cono 0400,0000270
        jrst return_one

return_one:
        movei 01,01
        popj 017,

fail_nodrm:
        movei 01,01
        jrst stage1_fail_b1
fail_noset:
        movei 01,02
        jrst stage1_fail_b1
fail_khead:
        movei 01,03
        jrst stage1_fail_b1
fail_read:
        movei 01,04
        jrst stage1_fail_b1
fail_decompress:
        movei 01,05
        jrst stage1_fail_b1

stage1_handoff:
        movei 01,d6b_image_start
        hrl 01,01
        hrri 01,d6b_low_base
        blt 01,d6b_low_base+(d6b_image_end-d6b_image_start)-1

        ; Expand the opaque boot image into its normal KINIT load address.
        movei 012,030000
        move 013,kinit_stack_base
        subi 013,030000
        move 03,kinit_stack_base
        move 04,compressed_words
        move 014,012                  ; output base for match validation
        setz 011,                      ; force first control-word load
        pushj 017,d6b_low_base      ; execute installed low-core core
        jumpn 00,fail_decompress
        jumpn 04,fail_decompress        ; exact compressed payload required

        ; Compressed input is dead now; KINIT may reuse it as stack.
stage1_enter_kinit:
        move 017,kinit_stack_base
        setz 01,
        move 02,member_count
        jrst @entry_addr

daimon_magic: .word 0444151555756
        .include "../common/stage1-error.inc"
        .include "../common/block_decompressor.inc"
        .bss
any_read_ok: .block 01
current_unit: .block 01
scan_sector: .block 01
found_mask: .block 01
member_mask: .block 01
member_count: .block 01
located_dboot_loc: .block 01
boot_locator: .block 01
bad_count: .block 01
db1_count: .block 01
last_badmap_sector: .block 01
stream_member: .block 01
entry_addr: .block 01
kinit_stack_base: .block 01
compressed_words: .block 01
member_unit: .block 04
member_bad_count: .block 04
member_next_sector: .block 04
member_bad_ptr: .block 04
bad_words: .block 0220
member_bad_words: .block 01100
buffer: .block 0200
stage1_bss_end:
