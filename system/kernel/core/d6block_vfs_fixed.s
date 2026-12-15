/* Experimental fixed-low-core block LZ/RLE VFS adapter v1458.
 * Production v1459: calls the unique low-core decoder at 000062;
 * never installs or maintains a second decoder image.
 * Based on the existing compact legacy VFS refill calling convention:
 * AC11 is literal words pending, AC12 destination, AC13 remaining
 * output words, AC14 destination origin, AC15 unread VFS words.
 * The fixed-size refill window is 32 words. No static data or BSS.
 * AC10 is never modified by this adapter/core; the VFS provider must
 * preserve AC10 by the kernel ABI. Only AC11..AC15 need a save frame.
 * Untrusted codec words, compressed counts and decoded word budget are
 * validated; physical source/destination geometry and disjointness belong
 * to the trusted KCORE caller and MM, not this decoder. The core rejects
 * corrupt opcodes, reserved bits, illegal backreferences, length overruns,
 * truncated literals and non-exact bounded payload consumption.
 */
        .text
        .globl d6codec_decode_vfs
        .globl d6codec_decode_buffer
        .globl vfs_read_words

/** Number of compressed words fetched per VFS refill. */
        .equ D6B_VFS_WINDOW,040
/** Frame: five saved ACs (11..15), two locals, and 32 refill words. */
        .equ D6B_VFS_FRAME,D6B_VFS_WINDOW+07
        .equ D6B_VFS_SAVE_FIRST,1-D6B_VFS_FRAME
        .equ D6B_VFS_SAVE_LAST,5-D6B_VFS_FRAME
        .equ D6B_VFS_VNODE,6-D6B_VFS_FRAME
        .equ D6B_VFS_OFFSET,07-D6B_VFS_FRAME
        .equ D6B_VFS_INPUT,010-D6B_VFS_FRAME

/**
 * @brief Decode one exactly framed block v1421 payload into memory.
 *
 * C ABI input:
 *   AC1 = vnode
 *   AC2 = compressed payload word offset in the vnode
 *   AC3 = exact compressed payload length in words, or zero only when the
 *         caller already owns validated immutable backing and decoding may
 *         stop as soon as the requested output image is complete
 *   AC4 = output_word_count,,destination_address
 *
 * C ABI output:
 *   AC1 = 0 on success, -1 on malformed input, invalid length, premature
 *         EOF, VFS failure, or non-exact compressed-payload consumption in
 *         bounded mode.
 *
 * AC10..AC15 are callee-saved: AC10 stays untouched, AC11..AC15
 * are saved and restored in the smaller frame.  AC0..AC7 may be
 * clobbered according to the normal kernel ABI.  AC17 is the pushdown pointer;
 * this routine advances it by D6B_VFS_FRAME words for the complete frame and
 * restores it exactly before POPJ.
 *
 * The register-resident core owns resumable state in AC11..AC14. AC15 holds the
 * number of compressed words not yet fetched from VFS.  vfs_read_words() may
 * clobber caller-saved ACs, so vnode and file offset live in stack locals and
 * the source pointer is reconstructed after every refill.  The decoder's +1
 * NEED_INPUT result resumes the same state with the next window.  Normal
 * bounded calls accept zero only when the declared payload has been consumed
 * exactly; trusted immutable-backing calls use AC3=0 and accept completion as
 * soon as the requested output image is complete.
 */
d6codec_decode_vfs:
        ; Reserve the frame; AC10 is untouched, save AC11..AC15.
        add     17,[D6B_VFS_FRAME,,D6B_VFS_FRAME]
        movei   0,D6B_VFS_SAVE_FIRST(17)
        hrli    0,011
        blt     0,D6B_VFS_SAVE_LAST(17)
        movem   1,D6B_VFS_VNODE(17)    ; vnode
        movem   2,D6B_VFS_OFFSET(17)   ; current file offset
        hlrz    13,4                    ; output words remaining
        hrrz    12,4                    ; current output address
        move    14,12                   ; output base
        move    15,3                    ; compressed words not yet read
        ; Full LH check also rejects negative counts (sign bit set).
        tlne    15,0777777              ; reject >18-bit and signed counts
        jrst    d6b_vfs_error
        jumpn   15,d6b_vfs_bound_ready
        jumpe   1,d6b_vfs_error  ; zero direct count is not trusted
        seto    15,                     ; zero => trusted immutable backing
d6b_vfs_bound_ready:
        jumpe   13,d6b_vfs_error  ; empty decoded image is invalid
        ; AC12 is a validated kernel-owned destination. Its physical
        ; bounds and non-overlap with the stack/source are MM invariants.
        setz    11,                     ; zero => load a control word
        jumpe   1,d6b_buffer_start     ; zero vnode marks direct-buffer entry

d6b_vfs_refill:
        jumpe   15,d6b_vfs_error       ; core requested data past EOF
        move    1,D6B_VFS_VNODE(17)    ; vnode
        move    2,D6B_VFS_OFFSET(17)   ; file offset
        movei   3,D6B_VFS_INPUT(17)    ; refill window
        movei   4,D6B_VFS_WINDOW
        skipge  15                      ; trusted mode has no source bound
        jrst    d6b_vfs_read
        caige   15,D6B_VFS_WINDOW
        move    4,15                    ; final short window
d6b_vfs_read:
        pushj   17,vfs_read_words
        jumple  1,d6b_vfs_error        ; EOF or provider error
        skipl   15
        sub     15,1                    ; words still unread from file
d6b_vfs_refilled:
        addm    1,D6B_VFS_OFFSET(17)   ; advance file offset

        move    4,1                    ; source-window words returned
        movei   3,D6B_VFS_INPUT(17)
d6b_decode_window:
        pushj   17,000062            ; shared Stage-1/KCORE fixed core
        jumpe   0,d6b_vfs_success
        jumpl   0,d6b_vfs_error
        jrst    d6b_vfs_refill         ; +1 = NEED_INPUT

/**
 * @brief Decode one complete compressed buffer through the common runtime frame.
 * @param AC2 Address of the first compressed block-format word.
 * @param AC3 Exact compressed word count.
 * @param AC4 Output-word-count,,destination-address.
 * @return AC1 Zero on exact successful decode, or -1 on malformed/truncated
 *         input, invalid geometry, or trailing compressed words.
 *
 * This assembly-only entry shares the VFS frontend's AC10..AC15 save frame and
 * result checks. It does not copy the input into the refill window;
 * callers such as TSFS guarantee a stable and disjoint memory extent.
 */
d6codec_decode_buffer:
        setz    1,                      ; select direct source in common entry
        jrst    d6codec_decode_vfs

d6b_buffer_start:
        ; A direct-buffer caller supplies a disjoint, mapped source
        ; extent. KCORE/MM guarantees the physical bounds and ownership.
        move    3,2                     ; complete in-memory source
        move    4,15                    ; exact compressed word count
        setz    15,                     ; no unread VFS tail remains
        jrst    d6b_decode_window

d6b_vfs_success:
        skipge  15
        jrst    d6b_vfs_success_trusted
        jumpn   4,d6b_vfs_error        ; exact compressed payload required
        jumpn   15,d6b_vfs_error
d6b_vfs_success_trusted:
        setz    1,
        jrst    d6b_vfs_return

d6b_vfs_error:
        seto    1,
d6b_vfs_return:
        movei   0,D6B_VFS_SAVE_FIRST(17)
        hrl     0,0
        hrri    0,011
        blt     0,015                   ; restore AC11..AC15
        sub     17,[D6B_VFS_FRAME,,D6B_VFS_FRAME]
        popj    17,
