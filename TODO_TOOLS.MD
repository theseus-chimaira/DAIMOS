# Native utility implementation backlog

Status: planned, not implemented or validated. DevSpace2 source inspection succeeded; no technical blocker was established for the agreed WC and TEE scope. Earlier implementation attempts did not execute edits. TEE signal handling is deferred explicitly.

## WC

Current implementation: userland/exec/utility.c, util_cmd_wc. Manual: userland/manual/WC.SIXMD. Shared reader: userland/libc/text.c and text.h.

Problems: 256-character unpacked buffer rejects records longer than 255 characters; unnecessary SIXBIT decoding and unconditional counting; duplicated output formatting; missing human-readable and physical-word counts; borrowed STDIN is closed by u_text_close.

Agreed syntax: `WC [-LWCMPH] [--] [FILE ...]`.

- L: records; W: linguistic words; C/M: logical SIXBIT characters including one separator per record; P: physical 36-bit content words including record headers, excluding filesystem allocation overhead; H: human-readable binary units. H alone retains default LWC selection.
- Preserve existing default output and multiple-file totals. No operand or '-' means STDIN.
- For valid S6REC text, a record of n characters occupies 1 + ceil(n/6) words. Ignore padding when counting characters or words. P-only should count opaque stream words, including binary input; mixed text counts require valid S6REC. Confirm this binary-input detail before implementation.

### Implementation checklist

- [ ] Extend existing buffered LIBC record reader with reusable incremental record/payload access; share header validation, avoid duplicating format constants. No full-record buffer or allocation.
- [ ] Count directly from packed SIXBIT; retain word state across payload words and reset at record boundaries. Skip word scanning unless W is selected; consume and validate payload even when scanning is unnecessary.
- [ ] Add P and H options; distinguish count flags from formatting flags. Define overflow behavior and exact human-readable rounding/suffix conventions before coding; reuse a shared LIBC formatter.
- [ ] Unify per-input and total output; preserve column order L,W,C,P. Handle read/write/open/close failures; never close borrowed STDIN; continue other inputs where appropriate.
- [ ] Add daimos-testkit coverage: empty input/records; lengths 1,5,6,7,255,256 and long records; word boundaries and spaces; padding; physical counts; option combinations; unit boundaries; multiple inputs/totals; repeated STDIN; malformed/truncated records; I/O failures and overflow.
- [ ] Build GCC and KCC; native PDP-6 and KA10 validation; measure RAM, spills and execution speed using existing Policy where applicable.
- [ ] Update WC.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## TEE

Current implementation: userland/exec/utility.c, util_cmd_tee and util_write_s6rec_line. Manual: userland/manual/TEE.SIXMD.

Problems: text-only decoding/re-encoding, redundant buffers, bounded record length, exactly one output file, no append, first output failure aborts all outputs, borrowed STDIN closed.

Agreed syntax: `TEE [-A] [--] [FILE ...]`. Default truncates existing output files; no files means STDOUT only. Copy all 36 bits without interpreting records. A selects atomic append. I (BSD ignore SIGINT) is deferred: no suitable per-process signal disposition interface found; do not alter terminal signal mode or add a kernel feature solely for TEE.

Kernel prerequisites: SYS_O_APPEND exists (system/kernel/proc/syscall.h); D6FS and MEMFS implement append in their runtime paths. FILE_FD_MAX is 15 (16 descriptor slots). Use existing dsys_open, dsys_read_words, u_write_words_all and dsys_close. No seek-based append emulation. Check actual provider support and terminal raw-word behavior in native tests.

### Implementation checklist (small independent steps)

- [ ] Replace only the transfer loop with dsys_read_words and u_write_words_all for STDOUT and the existing single file. Use a fixed 16-word buffer; validate returned count; do not close STDIN.
- [ ] Remove obsolete TEE-specific record encoder and TEE-only inclusion of unused text helpers.
- [ ] Permit no file operands (STDOUT only).
- [ ] Add multiple outputs using bounded descriptor storage, with operand association for diagnostics. Respect kernel descriptor limit and existing open descriptors; report excess/open failures.
- [ ] Continue healthy outputs after an open/write failure; deactivate failed channels, close owned descriptors, preserve aggregate failure status. Never close borrowed STDOUT. Stop on input error; report close failures. Reuse existing complete-write helper for partial writes.
- [ ] Parse A and --; reject unsupported options with usage status 2. Open with WRONLY|CREAT and APPEND or TRUNC, never both. Success 0, I/O failure 1.
- [ ] Add daimos-testkit coverage: empty input; arbitrary 36-bit patterns; long S6REC records; 15/16/17-word and larger streams; stdout-only; one/multiple files; truncate/append existing/new files; open/write/read/close failures; partial writes; descriptor exhaustion; healthy output continuation; native terminal and pipe behavior.
- [ ] GCC build and validation.
- [ ] KCC build and validation.
- [ ] Native PDP-6 and KA10 validation, including D6FS/MEMFS append where available.
- [ ] Optimize RAM and speed; inspect spills using existing Policy.
- [ ] Update TEE.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## MKTEMP and shared LIBC temporary-file creation

Prerequisite for TAIL spooling and bounded-memory external SORT. No SYS_O_EXCL flag or mkstemp/mkdtemp helper was found in the current kernel syscall header and LIBC search. Existing CREAT/TRUNC alone cannot guarantee exclusive creation.

Proposed BSD-style scope: `MKTEMP [-D] [-Q] [-T] [TEMPLATE]`; create a file by default, D creates a directory, Q suppresses diagnostics, T selects the temporary directory. Confirm exact template/default-directory semantics against OpenBSD and DAIMOS environment support before implementation. Do not implement unsafe name-only generation (-U). Print the created pathname on success; return nonzero on failure.

### Implementation checklist

- [ ] Inspect VFS open/create locking and provider create semantics (D6FS, MEMFS and other writable providers). Add atomic exclusive creation flag and propagate through syscall/VFS/providers if absent; fail if the final name already exists, including symlinks. No separate existence check followed by create. Qualify atomicity under concurrent callers.
- [ ] Verify atomic exclusive directory creation and initial permissions. Files must be owner-only (0600), directories owner-only (0700), from creation, not chmod after exposure. Inspect open ABI and umask semantics; design minimal reusable changes if needed.
- [ ] Establish guest temporary-directory selection, environment support, path limits, writable directory policy and template validation. Host TMPDIR convention is separate from guest semantics. Verify safe handling of missing/unwritable directories and SIXBIT pathname constraints.
- [ ] Implement shared LIBC mkstemp-style helper returning an owned open descriptor and generated pathname; optional directory helper. Use bounded candidate generation with collision retries; inspect available randomness and avoid predictable names where possible. Exclusive creation is mandatory regardless of name generation. No truncation of existing objects.
- [ ] Implement MKTEMP command using the shared helper; close owned file descriptor, print pathname, report errors, clean up newly created object if command fails before successful publication. Successful command leaves the object for caller use.
- [ ] Internal TAIL/SORT callers retain the descriptor, reuse shared cleanup, and unlink immediately where supported and appropriate; otherwise remove owned temporary objects on all controlled exit paths. Verify unlink-while-open semantics; document crash cleanup limitations.
- [ ] Add daimos-testkit coverage: default/custom templates, directory selection, file/directory permissions, collisions, concurrent creation, existing files and symlinks untouched, malformed templates, full filesystem, permission failures, descriptor exhaustion, cleanup and output errors. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6 and KA10 qualification; verify writable provider semantics, bounded RAM and speed. Update manual, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## TAIL

Current implementation: userland/exec/utility.c, util_cmd_tail; manual: userland/manual/TAIL.SIXMD. Fixed 31-record ring of unpacked character arrays, silent count clamp, bounded record length, single input, full sequential scan, no follow mode, borrowed STDIN closed. Remove fixed limits and avoid unpacking entire records.

Target syntax: `TAIL [-N COUNT | -C COUNT] [-R] [-Q] [-F | -FF] [--] [FILE ...]`. Default last ten records. Explicit +COUNT selects a one-based start position; ordinary or negative count selects from end. N counts records, C counts logical SIXBIT characters, not physical words or padding. Define separator treatment consistently with WC. R reverses record order; Q suppresses multiple-file headers. Preserve legacy positional count syntax where unambiguous. Define incompatible combinations and zero-count semantics before coding.

### Approved prerequisites

- [ ] Implement MKTEMP and shared LIBC temporary-file helper before TAIL: atomic exclusive creation, restrictive permissions, safe directory selection, cleanup on all exit paths. No check-then-create race. Verify provider support; reuse for SORT. For nonseekable input, spool packed data to a temporary file when bounded RAM is insufficient. Never silently discard requested data.
- [ ] Provide reliable file identity before pathname follow (-FF): inspect VFS/provider identity and lifetime semantics; expose stable filesystem/object identity including reuse protection where needed, for both pathname and open descriptor. Current dsys_stat exposes size_words and mtime but no identity; no dsys_fstat veneer found. Compare actual opened object identity against pathname identity; size and mtime are insufficient. Design and qualify the smallest reusable interface, not a TAIL-specific workaround. Confirm policy can cover proposed verification before adding it. Test rename, unlink, replacement of equal size, identity reuse and mount/provider boundaries.

### Implementation checklist

- [ ] Reuse WC incremental packed S6REC reader and shared count parsing; validate headers and lengths; remove 31-record and fixed record-size limits.
- [ ] Implement start-relative streaming without buffering entire records; preserve valid output encoding when starting within a record.
- [ ] Implement end-relative seekable input: scan validated record boundaries, count and locate start in bounded RAM; use a second sequential pass when needed. Never search backward for apparent headers inside arbitrary payload. Use packed position indexes or temporary storage for reverse traversal; avoid quadratic rescanning.
- [ ] Implement nonseekable input with bounded packed buffering and secure temporary spooling; reuse MKTEMP helper. Handle allocation, storage and seek failures explicitly.
- [ ] Implement reverse record output, multiple input files, headers and Q; preserve borrowed descriptors and aggregate errors. Confirm exact header formatting and legacy syntax compatibility.
- [ ] Implement descriptor follow F using dsys_seek and dsys_sleep (60 Hz); qualify seek-at-EOF, growth visibility, truncation detection and partial-record handling. No busy waiting. Verify actual provider behavior, including pipes and terminals.
- [ ] Implement pathname follow FF using approved identity interface; drain old object as appropriate, reopen replacement safely, retry missing paths, detect truncation and reset reader state. Define polling interval, multiple-file scheduling and unsupported provider behavior. Do not infer identity from size or mtime.
- [ ] Add daimos-testkit coverage: empty input, zero/large counts, +1 and beyond EOF, 31/32 records, long records, SIXBIT boundaries/padding, reverse, multiple inputs/headers, nonseekable streams and spool cleanup, malformed records, I/O errors, append/truncate/rename/equal-size replacement, partial records and timed wait. Test GCC/KCC on PDP-6 and KA10; inspect RAM, spills and speed using existing Policy.
- [ ] Update TAIL.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## CUT

Current implementation: userland/exec/utility.c, util_cmd_cut; manual: userland/manual/CUT.SIXMD. One inclusive positional column range, one input, 256-character unpacked buffer (255-character record limit), per-character output, borrowed STDIN closed. No field mode, open-ended or multiple ranges.

Target syntax: `CUT -C LIST [--] [FILE ...]` or `CUT -F LIST [-D DELIMITER] [-S] [--] [FILE ...]`. C selects logical SIXBIT columns; F selects fields; D selects one representable delimiter; S suppresses records without delimiter. Preserve unambiguous legacy positional syntax. No separate byte mode. Confirm default delimiter (BSD TAB is not necessarily representable in native SIXBIT); do not silently substitute a character. No operands or '-' selects STDIN.

### Implementation checklist

- [ ] Implement reusable range-list parser for positive one-based positions, inclusive ranges, comma-separated ranges, open start/end. Reject zero, reversed ranges, malformed lists and overflow. Sort and merge overlapping/adjacent intervals; avoid per-column bitmaps and arbitrary small limits. Output in input order without duplicates.
- [ ] Reuse WC/TAIL incremental packed S6REC reader. Implement C selection with monotonic interval cursor and bounded output buffering; skip unselected payload where safe, validate record boundaries and ignore padding. Preserve empty output records and logical record separators. Reuse shared output encoder; avoid per-character syscalls. Verify S6REC length/header requirements before choosing streaming output; count selected columns from input length when possible.
- [ ] Implement F selection with field counter and delimiter detection, preserving empty fields and emitting delimiters only between selected existing fields. Undelimited records pass unchanged unless S is set. Delay output until delimiter presence is known where required; use bounded packed buffering, seek/replay or secure temporary spool for nonseekable long records. Reuse MKTEMP helper and TAIL buffering where appropriate. Account for output record length before emitting header; no arbitrary record limit.
- [ ] Validate option combinations (C versus F, D/S only with F), delimiter encoding, legacy compatibility, multiple inputs, aggregate errors and borrowed descriptor ownership. Return 0 success, 1 I/O failure, 2 invalid usage.
- [ ] Add daimos-testkit coverage: single/multiple/overlapping/unsorted/open ranges, invalid and overflowing positions, short/empty/long records, SIXBIT word boundaries, padding, empty fields, leading/trailing/consecutive delimiters, undelimited records with/without S, missing selected fields, multiple files, STDIN, nonseekable long records, spool cleanup, malformed records and I/O failures. Ask whether existing Policy covers any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6 and KA10 qualification; measure RAM, spills and speed; update CUT.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## SORT

Current implementation: userland/exec/utility.c, util_cmd_sort and util_strcpy; manual: userland/manual/SORT.SIXMD. Fixed 32 x 96 unpacked character array plus swap buffer; exactly 32 records incorrectly rejected, maximum 95 characters per record, quadratic insertion sort with three string copies per swap, one input, lexical comparison only, borrowed STDIN closed. No existing qsort/mergesort implementation found in LIBC search.

Target syntax: `SORT [-NRUCM] [-K KEY]... [-T DELIMITER] [-O FILE] [--] [FILE ...]`. N numeric, R reverse, U unique, C check order, M merge sorted inputs, K sort keys, T delimiter, O output file. Default lexical ordering; no files or '-' selects STDIN. Confirm BSD key grammar, tie-breaking/unique semantics, numeric grammar, default field splitting and incompatible options before coding. No separate locale or floating-point feature creep.

### Implementation checklist

- [ ] Reuse packed incremental S6REC reader/writer, CUT field/range helpers where applicable and shared option parsing. Preserve native lexical collation (verify current strcmp versus packed SIXBIT ordering). Implement reusable key comparator with multiple keys, field/character positions, reverse and numeric ordering. Compare arbitrary-length decimal magnitudes/sign/fraction without integer overflow or floating point; define malformed numeric handling and equal-key tie rules.
- [ ] Implement bounded packed record arena and compact position descriptors; sort descriptors, not payload. Evaluate in-place heapsort (worst-case O(n log n), constant auxiliary storage), insertion sort for small runs only if measurements justify it. Reuse generic LIBC sort helper if suitable; do not require stable sorting unless agreed semantics demand it. Establish explicit RAM budget and overflow-safe accounting.
- [ ] Use in-memory fast path for inputs fitting budget. Otherwise generate sorted temporary runs using MKTEMP shared atomic exclusive helper. Handle individual records larger than arena with disk-backed streaming comparison/copy; no hidden fixed record limit. Preserve S6REC encoding and padding rules. Bound metadata as well as payload memory.
- [ ] Implement bounded multiway merge with heap of run heads, limited by available descriptors and RAM; use multi-pass merging when necessary. Keep run bookkeeping bounded (no unbounded in-memory filename list); clean up consumed runs only after successful replacement. Benchmark merge fan-in and buffer size on native storage. Handle disk-full and partial I/O safely.
- [ ] Implement C as streaming adjacent-record order check (including U uniqueness if selected); M as direct merge of already sorted inputs; U suppresses equivalent records according to agreed comparator semantics. Long records may require bounded spooling even in check/merge mode. Define check failure status and diagnostics.
- [ ] Support multiple inputs and O output. Prevent truncation of any input alias before all needed input is consumed; use safe temporary output staging when necessary, qualify rename/provider semantics and preserve agreed output permissions. Never close borrowed STDIN/STDOUT. Handle open/read/write/close/seek/allocation failures and cleanup all owned temporary files on controlled exits.
- [ ] Add daimos-testkit coverage: empty input, 31/32/33 records, long and over-budget records, sorted/reverse/random data, duplicates and equal keys, signed/large/fractional numeric keys, multiple keys and delimiters, C disorder/duplicates, M multiway input, U across runs, O same input and aliases, multiple merge passes, descriptor exhaustion, disk-full, malformed records and partial I/O/cleanup. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6 and KA10 qualification; compare RAM, spills, CPU time and storage I/O across in-memory and external paths. Update SORT.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## LN

Current implementation: userland/exec/native_tools.c; manual: userland/manual/LN.SIXMD. Only `LN -S TARGET LINK`, directly calls dsys_symlink; dangling targets allowed, existing destinations not replaced. Hard links explicitly unsupported. Native acceptance outstanding. No hard-link syscall/veneer found in inspected headers.

### Proposed scope (operator approval pending)

- [ ] Qualify existing symbolic link behavior first on GCC/KCC PDP-6 and KA10, including provider support, dangling and relative targets, existing destinations, permissions, malformed paths and error status.
- [ ] Compare BSD operand forms: explicit destination, omitted destination (basename in current directory), multiple targets into existing destination directory. Reuse shared SIXBIT basename/path joining and directory checks; validate lengths, trailing separators and root cases. Preserve relative target text exactly, do not canonicalize it.
- [ ] Consider F force replacement, I interactive replacement, H/N destination-symlink no-follow aliases, optional V verbose output and --. Confirm exact option semantics before implementation; do not remove directories implicitly. Keep S mandatory while hard links unsupported.
- [ ] Inspect VFS no-follow metadata and destination replacement semantics; use actual object type and identity, not stat of followed target. Avoid destructive unlink-then-create on failure; investigate atomic symlink replacement via secure sibling creation and rename only if provider guarantees appropriate semantics. Do not invent a workaround or expand kernel scope without approval. Preserve existing destination on failed replacement where feasible; verify race and cleanup behavior.
- [ ] Hard links are a separate architectural decision, not an automatic LN prerequisite. If approved, investigate provider object identity, link counts, unlink/open lifetime, directory prohibition, cross-filesystem rejection, on-disk format and consistency/recovery before designing syscall. Do not implement as copied files or symbolic links.
- [ ] Add daimos-testkit coverage for agreed operand/options, destination directories, relative/dangling links, symlink-to-directory behavior, existing files/links, refusal to replace directories, permissions, path limits, multi-input errors and replacement failures. Ask whether existing Policy covers any proposed new verification scheme.
- [ ] Native GCC/KCC PDP-6/KA10 qualification; optimize path handling and RAM; update LN.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## MKFIFO

Current implementation: userland/exec/native_tools.c, NATIVE_MKFIFO; manual: userland/manual/MKFIFO.SIXMD. Existing syntax `MKFIFO [-M MODE] [--] PATH ...`, default 0666, octal modes 0000..0777, multiple paths, per-path diagnostics and aggregate failure. Kernel applies umask and directory access policy according to manual. Existing dsys_mkfifo, file_mkfifo, vfs_mkfifo and MEMFS implementation found; other provider support not established by this inspection. Native acceptance outstanding.

### Implementation checklist

- [ ] Qualify existing command before expanding scope. Verify provider support, default permissions, umask, explicit octal modes, existing paths, permission failures and multiple-path continuation on GCC/KCC PDP-6 and KA10.
- [ ] Compare OpenBSD explicit mode/umask semantics against DAIMOS kernel behavior. Establish desired semantics before changing anything; no create-then-chmod workaround or temporary permission exposure.
- [ ] Proposed extension: symbolic permission modes (e.g. U=RW,G=R,O=). Inspect CHMOD/MKDIR and existing mode parsers; implement or extend a shared LIBC parser only if needed. Define base mode, omitted classes, umask, +/-/= and supported permission letters consistently; reject unsupported special bits. Keep existing octal syntax. Operator approval pending for full symbolic grammar.
- [ ] Verify named FIFO lifecycle and actual I/O: reader/writer rendezvous, EOF, close/reopen, unlink while open, multiple endpoints, permissions and unsupported providers. Treat demonstrated kernel/provider defects as separate fixes, not utility workarounds. No new provider implementation solely for parity without approval.
- [ ] Add daimos-testkit coverage for agreed scope, malformed modes/options, zero permissions, multiple operands, existing objects unchanged, directory access policy and native FIFO transfer. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] Reuse existing helpers, avoid unnecessary allocations; measure native RAM/speed if code changes. Update MKFIFO.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## TR

Current implementation: userland/exec/native_tools.c, records() NATIVE_TR; manual: userland/manual/TR.SIXMD. Packed S6REC input, 120-character record limit, 64-entry unsigned-int translation map, quadratic duplicate-source scan, repeated digit/set_digit indexing. First source occurrence wins; unmatched source positions remain unchanged. Invalid arguments currently return 1. Native acceptance outstanding.

Proposed BSD-style scope: `TR [-C] [-S] SET1 SET2`, `TR [-C] -D SET1`, `TR [-C] -S SET1`, `TR [-C] -DS SET1 SET2`, with --. stdin/stdout filter, no file operands. Support ranges and representable named classes; confirm escape/repetition syntax, duplicate-source and short SET2 behavior (BSD repeats last destination, existing DAIMOS leaves unmatched unchanged) before changing compatibility. No separate unbuffered mode unless demonstrated need. SIXBIT has no distinct lowercase alphabet; define classes over native codes, not ASCII assumptions. Preserve record separators as structural boundaries unless explicitly designed otherwise.

### Implementation checklist

- [ ] Qualify existing translation first; add shared SIXBIT set parser and reuse LIBREGSIX character classification where compatible. Expand ordered ranges/classes with bounded storage; distinguish ordered translation sequence from membership set. Reject malformed or unrepresentable expressions; define complement order over all 64 native codes.
- [ ] Replace quadratic duplicate detection with two-word membership bitmap; retain first-occurrence behavior unless operator approves BSD compatibility change. Compare 64-entry direct map against 11-word packed map (64 x 6 bits); choose measured speed/RAM tradeoff. Use compact bitmaps for delete/squeeze membership.
- [ ] Reuse incremental packed S6REC reader/writer from WC/CUT. Process six digits per loaded word without repeated full-position indexing; mask final padding. Translation-only path preserves length and streams with bounded memory. No 120-character limit.
- [ ] Implement D deletion, S squeeze and C complement with correct combined-operation order and squeeze state across word/chunk boundaries. Reset state at structural record boundaries; preserve empty records. Define short/empty destination and repeated source semantics before implementation.
- [ ] For length-changing output, determine result length before emitting S6REC header using seek/replay or bounded packed buffering with secure temporary spooling on nonseekable input. Reuse MKTEMP and CUT helpers; no arbitrary record limit or invalid partial headers. Handle malformed records, I/O errors and cleanup; usage status 2, operation failure 1.
- [ ] Add daimos-testkit coverage: all 64 codes, duplicate sources, unequal/empty sets, ranges/classes/complement, delete/squeeze combinations, repeated characters across word boundaries, empty and long records, padding, malformed sets/records, nonseekable input and spool cleanup. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; compare table representations, RAM, spills and speed; update TR.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## UNIQ

Current implementation: userland/exec/native_tools.c, records() NATIVE_UNIQ; manual: userland/manual/UNIQ.SIXMD. Packed adjacent-record comparison ignores padding correctly; 120-character limit, two fixed buffers, copies each input into previous buffer, ignores argc/argv entirely, stdin/stdout only. Native acceptance outstanding.

Proposed BSD-style syntax: `UNIQ [-CDU] [-F N] [-S N] [--] [INPUT [OUTPUT]]`. C prefixes run count, D emits one representative of repeated runs, U emits singleton runs, F skips leading fields and S skips subsequent characters for comparison. Default emits one representative per adjacent equal run. No global deduplication (SORT -U). I case folding unnecessary for native SIXBIT. Confirm combined D/U/C behavior, field whitespace grammar and count formatting before coding. No multiple independent input operands; BSD input/output positional form instead.

### Implementation checklist

- [ ] Qualify existing packed comparison and padding semantics. Reuse shared incremental S6REC reader/writer, CUT field scanning and SORT packed comparison helpers where appropriate. Validate options, counts and operand arity; reject previously ignored arguments with usage status 2.
- [ ] Replace per-record copying with alternating packed buffers and pointer exchange; compare lengths and payload directly when no skip options. Retain first record as run representative even when skipped prefixes differ. For long records use bounded packed buffering or secure temporary spool with reusable comparison/copy helpers; no fixed record limit. Hash prefilter optional only if measured beneficial; exact comparison mandatory.
- [ ] Implement run state/count with overflow-safe arithmetic, flush at unequal record or EOF; support C/D/U without changing representative content except count prefix. Use shared numeric formatting and calculate S6REC output length including prefix before writing. Default path may emit first record immediately when safe; filtered/count modes delay until run ends.
- [ ] Implement F then S comparison offsets, handle empty/short records and skip beyond end, ignore padding. Preserve complete original representative in output. Support input/output operands and '-' for standard streams; never truncate input aliases prematurely, use shared safe output staging if necessary. Preserve borrowed descriptor ownership and report all I/O failures.
- [ ] Add daimos-testkit coverage: empty input/records, singleton/repeated/nonadjacent duplicates, long runs and count overflow, padding differences, long records, skipped fields/characters, differing prefixes with equal keys, C/D/U combinations, EOF flush, input/output alias, nonseekable spool cleanup, malformed records and I/O errors. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; measure RAM, spills and speed; update UNIQ.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## REV

Current implementation: userland/exec/native_tools.c, records() NATIVE_REV; manual: userland/manual/REV.SIXMD. In-place packed SIXBIT character swaps, 20-word payload buffer, 120-character record limit, repeated digit/set_digit division and modulo by six, argc/argv ignored, stdin/stdout only. Native acceptance outstanding.

Proposed BSD-style syntax: `REV [--] [FILE ...]`. Reverse characters within each S6REC record, not record order. No additional transformation options. Default stdin, support '-' as standard input.

### Implementation checklist

- [ ] Qualify existing behavior and inspect shared SIXBIT helpers before adding a reusable packed reversal routine. Compare existing character swaps against wordwise reversal of six 6-bit groups and reversed word order; handle partial final words with cross-word alignment, ignore input padding and zero output padding. Measure native generated code, spills and execution speed before selecting algorithm.
- [ ] Reuse incremental S6REC reader/writer. Keep bounded packed RAM fast path for short records. For larger records on seekable input, validate record extent and read payload backwards in bounded blocks, preserving forward position for next record. For nonseekable input, use shared secure MKTEMP spool and reverse block traversal. Avoid per-character seeks and arbitrary record limits. Output length equals input length; preserve empty records and record order.
- [ ] Support multiple input files and --, reject invalid options with usage status 2; report per-file errors, preserve borrowed descriptor ownership, handle read/write/seek/close failures and clean up owned spools. Confirm continuation behavior after input errors.
- [ ] Add daimos-testkit coverage: empty input and records, all 64 SIXBIT codes, lengths around every six-character boundary, 119/120/121 characters, over-budget records, nonzero padding, multiple files, pipes, malformed/truncated records, seek and spool failures, and double reversal restoring logical payload. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; compare RAM, spills, CPU time and I/O; update REV.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## OD

Current implementation: userland/exec/native_tools.c, word_file() NATIVE_OD, shared with DIS/SUM/DXRINFO; manual: userland/manual/OD.SIXMD. Raw 36-bit input, 16-word read buffer, one word per output line, six-digit octal offset masked to 18 bits (wraps after 262144 words), twelve-digit octal value, one optional file, extra operands ignored. Existing read/write/close error handling and borrowed stdin ownership. Native acceptance outstanding.

Proposed BSD-inspired syntax: `OD [-V] [-A BASE] [-J COUNT] [-N COUNT] [-T TYPE]... [--] [FILE ...]`. All offsets/counts are native 36-bit words, not host bytes. A selects octal/decimal/hex/no address; J skips words; N limits words; T selects one or more formats; V disables repeated-block suppression. Proposed formats: full-word octal (12 digits), hex (9 digits), signed/unsigned decimal, two 18-bit halves, six SIXBIT digits, five packed 7-bit ASCII characters (define spare-bit and nonprinting representation). Confirm format tokens, default row width, repeated-block suppression default and final offset convention before implementation; preserve legacy default output where compatible, except documented offset wrap correction.

### Implementation checklist

- [ ] Qualify existing native behavior; inspect shared LIBC numeric and output helpers, extend reusable formatting/buffering rather than duplicate DIS/SUM/DXRINFO code. Preserve other utilities' behavior. Parse options and counts with overflow checks; reject invalid arguments with usage status 2.
- [ ] Maintain full-width word offsets with checked arithmetic; never mask file offsets to 18 bits. Support multiple inputs as one logical word stream and '-' for stdin; preserve borrowed descriptors. Define errors and continuation across files. Implement J via seek only where provider semantics permit, otherwise bounded read/discard; N must not consume excess pipe input. Handle zero count, skip past EOF and partial reads.
- [ ] Retain bounded word buffers, assemble complete output rows across short reads and file boundaries. Format into bounded output buffer and use shared buffered writes; no heap or temporary files required. Handle signed 36-bit minimum safely, all 36 data bits, halfwords, native SIXBIT and explicit ASCII packing. Never interpret raw words as S6REC headers.
- [ ] Implement exact repeated-row comparison with bounded previous-row storage, emit suppression marker once per run; V bypasses comparison. Compare only equal-length rows; handle final partial row and offsets correctly. Keep existing one-word legacy default unless changed explicitly; benchmark row width and buffering.
- [ ] Add daimos-testkit coverage: empty input, zero/all-one words, sign boundaries, offsets around 0777777/01000000, all formats, ASCII spare bit and nonprinting codes, SIXBIT zero/space, repeated rows, V, short reads, partial final rows, multiple files, pipes, J/N boundaries, invalid options and I/O errors. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; measure RAM, spills, speed and output syscall count. Update OD.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## ASCII2SIX

Current implementation: userland/exec/native_tools.c, convert() NATIVE_ASCII2SIX; manual: userland/manual/ASCII2SIX.SIXMD. Character stdin via dsys_readchar, S6REC stdout, CR ignored, LF terminates record, final nonempty line emitted at EOF, empty LF records preserved. Silently truncates lines to 120 characters. Legacy mapping `(ch - 040) & 077` does not case-fold; lowercase a maps to !. Per-character syscall and indexed packing, clears entire payload buffer per line, ignores arguments. Native acceptance outstanding.

Proposed syntax: `ASCII2SIX [-U] [-S] [--]`, stdin/stdout filter. U folds ASCII lowercase to uppercase before mapping; S rejects unrepresentable characters after optional folding. Preserve legacy mapping by default unless operator approves change. Confirm option names, strict handling of controls and CR, high-bit masking, and whether character-file operands are meaningful before expanding scope. ASCII to SIXBIT is inherently lossy for unrepresentable characters; never promise arbitrary ASCII round-trip.

### Implementation checklist

- [ ] Qualify existing conversion including all ASCII codes, CR/LF and EOF semantics. Reuse shared SIXBIT conversion/packing helpers; separate character mapping from S6REC framing. Validate options and reject extra operands with usage status 2.
- [ ] Replace indexed per-character updates with shift/accumulate packing of six characters per word, flush partial word with zero padding; initialize only needed words. Investigate existing buffered character I/O and terminal/pipe semantics; do not substitute raw word reads unless equivalence is established. Benchmark syscall count and native code.
- [ ] Remove silent 120-character truncation. Reuse bounded packed record buffering and secure MKTEMP spool for longer lines; determine output length before S6REC header. Enforce actual S6REC format maximum with explicit error rather than wrap/truncate/split silently. Preserve empty records and final nonempty line. Handle read/write/spool failures and cleanup.
- [ ] Implement approved U/S modes with explicit representability checks; preserve default legacy behavior. Share mapping with SIX2ASCII where applicable, distinguish canonical inverse from lossy legacy mapping.
- [ ] Add daimos-testkit coverage: all 128 ASCII values and high-bit behavior, lowercase and controls, CR/LF/CRLF, empty input/lines, final unterminated line, lengths around six-character boundaries and 119/120/121, over-budget lines, format maximum, padding, strict rejection, terminal/pipe input, I/O and spool failures. Ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; measure RAM, spills, speed and syscall count; update ASCII2SIX.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## SIX2ASCII

Current implementation: userland/exec/native_tools.c, records() NATIVE_SIX2ASCII; manual: userland/manual/SIX2ASCII.SIXMD. S6REC stdin, character stdout via u_put_s6 and u_crlf, 20-word payload buffer, 120-character record limit, longer/malformed records fail, arguments ignored. Regular files store words rather than character streams. Native acceptance outstanding.

Proposed syntax: `SIX2ASCII [-L] [--]`, stdin/stdout filter. L selects LF-only output; default CRLF remains compatible. Confirm option and output stream semantics before implementation. No arbitrary ASCII round-trip promise: ASCII2SIX legacy mapping is lossy outside canonical SIXBIT repertoire.

### Implementation checklist

- [ ] Qualify existing conversion and inspect u_put_s6 and character output helpers. Reuse shared SIXBIT mapping with ASCII2SIX; canonical ASCII mapping is SIXBIT code plus octal 040. Reject invalid arguments with usage status 2.
- [ ] Reuse incremental S6REC reader, consume exactly the declared payload length in bounded packed blocks, decode up to six characters per word, ignore final padding, emit one approved line ending per record including empty records. Remove arbitrary 120-character limit. No heap or temporary spool needed for streaming conversion.
- [ ] Reuse existing character output buffering where available; do not substitute raw word writes without equivalent terminal/pipe semantics. Benchmark native code and syscall count. Preserve borrowed descriptor ownership and report read/write errors; document possible partial output on truncated records in streaming mode, rather than silently accepting malformed input.
- [ ] Add daimos-testkit coverage: all 64 SIXBIT codes, empty input and records, lengths around word boundaries and 119/120/121, over-budget records, nonzero padding, CRLF and approved LF mode, malformed/truncated records, terminal/pipe output and I/O failures. Test canonical SIXBIT -> ASCII -> SIXBIT round-trip; ask whether existing Policy can cover any proposed new verification scheme.
- [ ] GCC/KCC native PDP-6/KA10 qualification; measure RAM, spills, speed and syscall count. Update SIX2ASCII.SIXMD, TODO_USERSPACE.MD, PROJECT-STATE.MD and pdp10-doc after acceptance; commit and push.

## Shared constraints and order

WC was deferred at operator request; TEE is the current implementation target. Finish one utility at a time. Remaining agreed queue: WC (return to deferred work), MKTEMP and reliable file identity prerequisites, TAIL, CUT, SORT, LN, MKFIFO, TR, UNIQ, REV, OD, ASCII2SIX, SIX2ASCII. Confirm exact resumption point with operator if needed.

Use DevSpace2, existing libraries and daimos-testkit. No compiler or kernel changes without demonstrated need; prioritize actual compiler/assembler bugs. Ask whether existing Policy can cover any proposed new verification scheme before implementing it. Optimize userspace speed before code size, while keeping working memory bounded. No workarounds, feature creep or versioned names. DSH is outside scope. Do not mark any task accepted before actual tests pass. No unfinished handoff documents in pdp10-doc.
