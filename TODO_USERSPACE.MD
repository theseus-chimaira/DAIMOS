# DAIMOS userspace TODO - release 0.9

Single owner of open userspace/native-toolchain work. Current measured
results: PROJECT-STATE.MD. Language and ABI contracts: pdp10-doc/USER
and TOOLCHAIN; native manuals: userland/manual. Kernel/provider work:
TODO.MD. Tests belong in daimos-testkit. No completed experiment diary.

## Work order

1. DSH optimization and acceptance.
2. Small native tools, one agreed program at a time.
3. Editor and TERMCAP.
4. DAS and native linker/archive toolchain.
5. KCC overlays and native self-hosting.
6. Larger tools.
7. Separate UUCP and mailing package.
8. Installation, media and storage tools.
9. Release 0.9, including scoped basic KA10.

Phases 1 and 2 may proceed concurrently; DSH remains a release gate,
not a scheduling gate for a small utility. Preserve the remaining order
and actual dependencies; compiler/assembler/kernel defects take priority.
Agree the next tool and scope with the operator before starting it.

## Binding utility development rules

One utility at a time. Inspect source, manuals, accepted tests and
functional references. Agree synopsis/options/operands/defaults/native
units/I/O/error and exit behavior before implementation. Define tests,
reuse shared primitives, implement and optimize, then run source-matched
native tests and report unresolved failures before starting another tool.
Each utility needs identifiable automated daimos-testkit coverage of
agreed options/operands, defaults, combinations, invalid/missing/extra
arguments, boundaries, output/status, relevant I/O/permission faults and
pipe/redirection behavior. Host build alone is not acceptance. Measure
TEXT/DATA/BSS, stack, heap and peak rounded VM; measure execution time only for performance-critical
algorithms and library routines, not ordinary utilities. Update SIXMD and
pdp10-doc for tested behavior. No scope expansion without discussion.
Ask whether existing Policy can do the job before new verification.

C first. Use assembly only for measured performance-critical algorithms
or primitives, such as sorting, searching and packed word processing.
Compare optimized C and assembly for speed, linked RAM, ABI and maintenance.
Do not convert trivial commands or ordinary routines to assembly solely
for size. Factor likely shared functionality into LIBC or the appropriate
native library; use OpenBSD library organization and algorithms as a
reference without importing Unix-only infrastructure. Keep archive members
and dependencies sufficiently granular to avoid linking unused code.
No workaround for compiler/assembler bugs. For userspace, execution
speed first, RAM second (resident image, stack, heap and peak VM),
disk third. Preserve mandatory memory bounds and release profiles.
Compare equivalent workloads using target logical execution costs,
not host wall-clock time or instruction count alone. Prefer existing
Policy timing and resource evidence; do not change compiler-mode
Policy gates merely to reflect userspace deployment priorities.
Register-spill elimination remains a goal, not a reason to slow code.

English only, fixed C locale semantics, SIXBIT/ASCII7 source encoding;
no locale catalogs or translated manuals. Markdown and native SIXMD/S6REC
only, no roff formats. SIXBIT has no TAB: use native spaces/records and
agreed delimiters. Preserve explicit ASCII7 conversion. OpenBSD is the
usual functional utility reference; historical Unix/ITS/TENEX/TOPS/VMS
are references, not compatibility specifications. Use short options,
consistent native word/record units, shared parsers and error semantics.
Extend existing tools rather than compatibility aliases, wrappers or
basename-selected duplicate modes. Required external formats (e.g.
UUCP and IFPLAY) are separate. No new kernel API solely to imitate Unix.

Excluded: user/process accounting and quotas (existing authentication
logs and bounded LAST are not accounting databases); SCCS, standalone DB,
ITS DIRED, HASH/resident command cache without measured benefit, EXPAND,
UNEXPAND, VIS, UNVIS, TABS, ICONV, PAX, LINK/UNLINK, COMPRESS/UNCOMPRESS/ZCAT,
AR/CC/SH, LP, MAILX compatibility aliases, COL/UL/DEROFF, ELF CTFDUMP,
LIBTOOL, PKGCONF, LOCATE, DC, standalone GETOPT/GETCONF/PAGESIZE or
SHA256SUM. Use native owners. ASA carriage control only with later
FORTRAN/printing review.

SIXMD and command descriptors are optional metadata, not executable
admission. Missing/invalid/unsupported descriptors disable hints, not
RUN/EXEC, argument passing or name/path lookup. MAN/HELP report absent
topics; APROPOS does not index them. No synthetic empty manuals, mandatory
scan or executable binding/freshness check. Qualify minimal metadata-free
DXR execution and absence handling directly and through DSH.

- [ ] Cross-project compiler/assembler correctness: source-matched
  PDP-6 codegen/ABI/relocation, native KCC phases and affected guest
  regression after each fix. Never use stale binaries or weaken oracles.

## Agreed libc consolidation

- [x] Resolve native-linked-exec failure: overlapping one-word
  realloc split corrupts the free-list link. Correct store order;
  negative host test, O0/O2 host, real-BRK GCC Os guest and all
  seven native-tools probes pass. No compiler or stack change.
- [ ] Continue bounded SIXBIT parsing, packed access/copy and path
  operations; then RUN/EXEC argument assembly, S6REC/word streams,
  calendar/TIME36 helpers and selective archive membership. Use
  existing library primitives, preserve contracts and measure both
  compilers; no blanket replacement that increases RAM.
- [ ] After that consolidation, re-examine the resulting common
  hand-written assembler functions for smaller code, lower live
  RAM and then execution time. Reuse existing assembler and guest
  benchmark Policy and keep one canonical implementation.
- [ ] Separately investigate the GCC opportunities from
  pdp10-doc/TOOLCHAIN/GCC-KCC-USERSPACE-COMPARISON.MD, without
  diverting the current consolidation. Match whole linked memory
  and observed stack/time before accepting a compiler change.

## 1. DSH - release gate

Use current integrated common source and pdp10-doc USER/DSH_DESIGN.MD.
Do not reinstall private intermediate images or create two executors.
Both GCC profiles build successfully. See PROJECT-STATE.MD for the
minimal release validation.

### Profile and resource constraints

- Minimal/tape GCC only for size-critical acceptance; KCC retained in
  supported non-size-critical and independent native toolchain profiles.
- Preserve functions, LOCAL, admitted TRAP, ALIAS/UNALIAS, GETOPTS,
  simple expansion/substitution, ordinary job control, top-level
  background groups and external/builtin/function pipelines. Standard
  includes editor/history/completion, dynamic prompts, extended parameter
  operators and bounded here-documents; minimal omits these. No SET or
  CAPTURE builtin. Both profiles reject nested background jobs inside
  pipeline/group workers with status 126; preserve nested foreground
  pipelines. Preserve standard full event/trap semantics and admitted
  minimal scope.
  Feature scope now includes independent bracket glob/CASE matching and
  standard REGEX BRE/ERE, captures, substitution and VI history search.
  Defer further feature expansion; optimize the full standard image
  without reducing functionality.
- Minimal profile only: initial logical VM <=12KW, including the EXEC stack.
  Record runtime VM during PS; no separate peak measurement required. Retain the 1024-word stack reserve.
  Standard has no release size gate or size measurement requirement.
  No separate image limit. Preserve functionality in both profiles.
- Physically retained private user RAM after PURE TEXT DROP <=1024 words;
  measure actual source lifetime, DROP/restore, live heap, slack and
  stack. Report kernel-owned u-area and other physical overhead separately.
  Scope across idle and maximum live-variable workloads remains open.
  RAW PURE stays opt-in; no mutable-process compression.

### Correctness and integration

- [ ] Qualify current common compact parser/executor, counted startup/
  alias/state layouts, worker format and C ABI on regular GCC minimal/
  standard/tape builds and supported KCC; no generated-ASM surgery.
  Keep scoped lifetimes, one IR, portable diagnostics, standard features,
  exact function copies, native RUN/EXEC/worker/FD ownership and all bounds.
- [ ] Recheck native CAT/MAKE and KCC build/install with current shell.
  Verify wide RUN, wait/CONT/STOP/reap, failed launch, exact child/group
  cancellation, all job slots and FD/PID ownership, pipeline/MM/PI and
  simultaneous CTY/DCS/GE pressure and alternate roots.
- [ ] Qualify READ repair: shared S6REC stdin without read-ahead, private
  buffered SOURCE, cooked partial EOF, READCHAR, native TTY modes, error
  and pressure. Preserve all earlier successful stores on allocation
  failure, no assignment on empty EOF/invalid input and drain overlong TTY.
- [ ] Requalify approved language extensions in all admitted profiles:
  dynamic PS1/PS2 (standard), native EXEC, COMMAND/WHENCE, GETOPTS,
  lazy extended expansion (standard), BREAK/CONTINUE, EXIT/INT/TERM/HUP
  traps through native events, bounded LOCAL, multi-name READ, ordered FD
  redirection, history substitution, literal here-doc and isolated builtin/
  function pipelines. Preserve exact language, status and resource
  semantics in USER/DSH_DESIGN.MD and DSH.SIXMD; do not add new features.
  Verify native event-mask ownership, RUN defaults, failed EXEC mask
  preservation, successful EXEC reset and pending fatal delivery.
- [ ] Complete regular D6FS and tape DTFS/TSFS packaging of matching shell
  and overlay assets; repair current pull-parser/loader interface where
  required. Preserve manifest/relocation checks, worker initialization,
  startup-before-environment ordering, no live-frame eviction or reload
  in ordinary commands/nested SOURCE/functions/loops. Exclude unused
  interactive windows from scripts; no writable scratch prerequisite.

### RAM and execution cost

- [ ] Reduce live heap payload, allocator overhead, fragmentation, overlap
  of argv/source/parser/expansion/RUN/worker temporaries and BRK growth.
  Retain failure atomicity, ancestor pointers, fixed capacity and exact
  argument/quote/expansion order. Compare actual high-water with existing
  observers; retune reserve at page crossings without reducing limits.
- [ ] Common counted record/variable/path/argument views; direct packed
  builtin operands and native launch writer; eliminate dead snapshots,
  redundant AST/materialization and duplicate single-stage/pipeline/
  worker paths. Preserve lazy evaluation and exact-child/group waits.
  Sparse quoting only with existing mixed wildcard/escape/empty/CASE
  semantics. Evaluate reusable arena lifetimes and cache-release on
  allocation failure; avoid repeating rejected generic arena/IR designs
  without checking the original implementation. PATH/WHENCE/TRAP and
  ordinary ALIAS/GLOB borrowing are qualified (see PROJECT-STATE.MD).
  Keep the copy for active wildcard patterns until an ownership change
  beats the measured resident and live-memory costs; the full detach/
  reattach candidate grew TEXT by 22/21 words. Shared immutable
  HOME/HISTFILE/PS1/PS2 and profile/history path records and shared
  profile STAT are qualified. Both measured builtin metadata layouts
  regressed one GCC profile; keep the single authoritative table.
  GETOPTS immutable names and direct diagnostic SIXBIT join are qualified;
  diagnostic frame 34 to 22 and GETOPTS frame 39 to 37 words (GCC PDP-6).
  The join ignores unused right padding but requires canonical left
  padding. Bounded signed expansion indices remove sign-bit bias;
  GCC TODO documents the compiler range information opportunity.
  Startup view normalization and raw-count comparison grew TEXT.
  Alias replacements share one cleared quote mask; the original tail
  masks remain stationary, and pointers move in one backward pass.
  Ctrl-P and VI history navigation share one path. The expansion frame
  remains 67 words (48 masks, 12 scratch, 7 saved ACs), the standard
  TTY frame 107 words; glob frame increases 33 to 34. TTY history
  draft/search/undo buffers have overlapping lifetimes. Moving masks
  to heap storage is not a fixed EXEC-stack saving; require a measured
  whole-process benefit before adopting a sparse representation.
  The pipeline-worker frame is 54 words with two simultaneously live
  vectors; neither can be overlaid safely. Its decoder now checks the
  maximum chunk count before iteration, copies admitted nonempty spans
  with native SOJN, and reuses bounded signed counts. The wire and
  stack reserve are unchanged. GCC TODO records loop rotation analysis.
  The RUN footer borrows the launch view, reducing its caller frame
  from 19 to 15 words and GCC TEXT by eight words in both profiles.
  Host and native PDP-6 launch/worker/FD regressions pass.
  Next inspect redundant conversions in state/record/path paths and
  other actual spills; preserve capacities and retain measured gains.
- [ ] Preserve 64-char/32-token lexical bounds, 16 active/8 stored nodes,
  192-word RUN wire and existing short scratch unless measured better.
  Capture sink must not overlap live RUN/input; no repeated substitution.
  Improve parser/executor/diagnostic sharing and literal/immutable data
  pooling only with relocation/address identity and native KCC behavior.
- [ ] Compare role/overlay separation (startup, parser, interactive,
  receiver) with one executor and all worker capabilities. Reuse DAS
  overlay support; count windows, manifests, FD/I/O, metadata, actual
  concurrent RAM and latency. No new resident supervisor or production
  split without approval; no fixed-window accounting trick.
- [ ] Reusable packed/heap/launch leaves and exceptional measured hot-path
  assembly only under the utility rules above. For GCC/DAS/P10OBJOPT/
  P10FOLD optimization, preserve typed 18-bit EA vs 36-bit arithmetic,
  ABI, flags/skip, relocation, volatile/memory and entry dependencies.
  Reuse existing Policy and symbolic/DOBJ handling; deterministic
  source ordering/rewrite only with proof and demonstrated benefit.
  Compare matched compiler-only/optimizer-only/combined configurations;
  no application-specific generated-ASM patching or KCORE campaign.
- [ ] Research plateau rule: two completed consecutive attempts saving
  <10 net initial logical words in identical GCC minimal settings
  trigger a different direction; rejection counts zero, >=10 resets.
  Intermediate builds/tests do not count. Do not assume additive savings.
- [ ] Measure actual whole-process peaks: raw BRK/live/free heap, rounded
  VM, stack, physical MM, overlay and concurrent workers. Exercise full
  64 variables/8 aliases/4 jobs, wide24 argv/RUN, nested SOURCE/functions,
  glob/loop/substitution, legal resource exhaustion, swap/PURE/compaction
  and supported pressure profiles. Preserve existing independent tests;
  instruction-sample observers do not measure every kernel transient.
- [ ] After <=12KW peak, qualify tape and native speed/latency; preserve
  all ordinary functional/pressure tests. Full 32K user system remains
  deferred, not a mandatory kernel-only test.
- [ ] Optional partial Zero-Tail: measure omission of contiguous trailing
  zero capacity (including unused stack if feasible), preserve logical
  VM/addresses/capacity and restore zeros. Reuse RAW/Zero-Tail and MM
  ownership; count kernel/MRES cost, assess heap-above-stack limitation.
  Ask about Policy before verification. No implementation/default
  approval or general mutable compression implied.

### Standard interactive acceptance

- [ ] Integrate and qualify pinned editor/completion role only when
  needed. Validate/BRK reserve before publication, no repeated TAB load;
  scripts do not reserve interactive state. Test LOGIN and CTY/DCS/GE/DPY,
  stack/pressure, prompt/redraw, keyboard and terminal modes.
- [ ] Discardable native history: retain existing record append contract
  (<=31 words, committed/unpublished/unknown outcome, no ambiguous retry),
  valid prefix/RAM recall and no DSH-only journal. Requalify concurrent
  append, damaged suffix, reboot, eviction, pressure, allocation/data/
  FCB/commit faults and three-terminal stall. List/clear/prefix extensions
  only after agreement. Provider growth/fault scope in TODO.MD.
- [ ] Semantic completion: SIXMD-derived optional hints, basename lookup,
  ONCE/ANYWHERE context and operand/option/quote/escape/FD handling.
  Decline unsupported grammar rather than infer; HELP still renders it.
  Preserve ordinary execution without valid descriptors, worker/minimal
  exclusion, standard packaging, real latency/peak/pressure and tape.
- [ ] After shell gates, review FC-style recall and ULIMIT-style native
  resource control with existing history editor, domain and Policy;
  only agreed missing functionality, no compatibility commands.
- [ ] Synchronize DSH.SIXMD and USER/DSH.MD/DSH_DESIGN.MD with accepted
  current source, complete native shell/pressure/profile/tape and clean
  shutdown release matrix. No new language features before acceptance.

## 2. Small native tools - strictly one at a time

Review/implementation/acceptance backlog, not a list of mandatory
rewrites. Apply the one-tool cycle above; do not re-port accepted code.
Completed scoped utility reviews (release integration remains open):

- [x] **CAT** - native stream utility review and qualification.
- [x] **CMP** - native stream utility review and qualification.

### Coreutils and baseutils review procedure

Use the existing inventory below as the single backlog. For each selected
utility, compare its current source and manual with the OpenBSD equivalent
(or identify that no direct equivalent exists). Present each option and
operand, default behavior, output, error and exit status, and classify it
as retain, adapt, omit or requiring an operator decision. Agree the scope
before implementation; do not assume OpenBSD compatibility.

Normal text is native SIXBIT S6REC, with record boundaries rather than
newline bytes. Binary data uses native 36-bit word streams. Explicitly
agree character, record and word units, padding, delimiters and conversion
behavior. Do not introduce Unix byte streams, filesystem or process
semantics merely to reproduce an option. Check whether existing Policy
suffices before introducing verification or authorization mechanisms.

Start with TRUE, FALSE, PWD, BASENAME, DIRNAME, ECHO, YES, SEQ, SLEEP,
TTY and CLEAR, then select progressively more complex existing utilities
from the inventory. This is a proposed review order, not approval of
individual command changes. CAT and CMP retain their scoped acceptance.
System-dependent base utilities follow their actual native dependencies.

### System, session and configuration

- [ ] **INIT** - review.
- [ ] **LOGIN** - replace cleartext password storage/comparison with
  versioned, salted password hashes and a suitable password KDF. Current
  LOGIN reads the password field of /CONFIG/PASSWD and compares plaintext;
  this is a 0.9 release blocker. Agree KDF, measured PDP-6 RAM/time budget,
  salt generation, account migration, empty/locked account policy and
  failed-login limits before implementation. Reuse one credential library
  with PASSWD; do not use a fast unsalted hash or retain silent plaintext
  fallback. Protect credential files, avoid logging secrets and test
  authentication, failure/refusal and interrupted password updates.
- [ ] **PASSWD** - required for 0.9 password-hash provisioning and changes;
  share LOGIN's agreed credential format and policy, safe restricted
  updates and rollback. Implement after LOGIN, one program at a time.
- [ ] **USERCTL** - bounded account creation, deletion, locking and
  modification, reusing LOGIN/PASSWD account parsing and credential
  update policy. Agree UID/GID allocation, home directory handling and
  active account restrictions first; no separate Unix useradd family.
- [ ] **MOUNTALL** - review.
- [ ] **CONFIGCTL** - review.
- [ ] **HALT** - review.
- [ ] **PS** - review.
- [ ] **KILL** - review.
- [ ] **FREE** - review.
- [ ] **MEMSTAT** - review.
- [ ] **MODS** - review.
- [ ] **DEVS** - review.
- [ ] **DEVSTAT** - check overlap with DEVS; agree whether a separate tool is needed.
- [ ] **DATE** - review.
- [ ] **MOUNT** - review.
- [ ] **UNMOUNT** - review.
- [ ] **MOUNTS** - review.
- [ ] **DF** - review.
- [ ] **TSFSPROBE** - review.
- [ ] **DTFSPROBE** - review.
- [ ] **LOGD** - review.
- [ ] **LOGDUMP** - review.
- [ ] **LOGDRAIN** - review.
- [ ] **LOGGER** - submit bounded messages through the existing native
  logevent/LOGSTORE interface, preserving severity, source identity and
  permission policy. No new daemon or unrestricted kernel-log injection.
- [ ] **LAST** - show login/session history from existing log records.
  Report only information actually retained; check LOGSTORE absence,
  rollover and access permissions. No duplicate accounting database.
- [ ] **FUSER** - identify visible processes using selected files or
  mounted volumes, subject to existing MonitorFS and access policy.
  Inspect provider ownership interfaces before proposing new APIs;
  do not implement automatic process killing without agreement.
- [ ] **FSTAT** - display visible open files and their owning processes;
  share the ownership-query implementation with FUSER. No unrestricted
  kernel memory access or duplicate resident tables.
- [ ] **IOSTAT** - report actual available device I/O counters and rates;
  inspect existing device/MonitorFS statistics and timer resolution.
  Do not invent counters or add permanent accounting solely for display.
- [ ] **PROCMAP** - display authorized process memory layout and actual
  allocation/region information; respect native PDP-6/KA10 mapping
  semantics, not a fictional Unix virtual-memory map.
- [ ] **DOAS** - controlled execution with an alternate authorized
  identity. First ask whether the existing Policy mechanism can provide
  the required authorization; agree authentication, identity transition,
  environment/FD handling and audit rules. No bypass of kernel/domain
  protection and no general-purpose privileged shell.
- [ ] **WATCH** - periodically execute a command and refresh output
  using native process/time/terminal primitives; no resident daemon.
- [ ] **LEAVE** - bounded timed reminder using existing time/sleep
  facilities and the user's terminal lifetime; no persistent scheduler
  dependency or new accounting state.
- [ ] **LOCK** - temporarily lock the current terminal session, using
  LOGIN/PASSWD credential verification and existing terminal policy;
  agree unlock/failure and disconnect behavior before implementation.

### Files and directories

- [ ] **LS** - review.
- [ ] **CP** - review.
- [ ] **MV** - review.
- [ ] **RM** - review.
- [ ] **MKDIR** - review.
- [ ] **RMDIR** - review.
- [ ] **PWD** - review.
- [ ] **STAT** - review.
- [ ] **TOUCH** - review.
- [ ] **CHMOD** - review.
- [ ] **CHOWN** - review.
- [ ] **FIND** - review.
- [ ] **TREE** - review.
- [ ] **DU** - review.
- [ ] **BASENAME** - review.
- [ ] **DIRNAME** - review.
- [ ] **CHECK** - review.
- [ ] **LN** - source integrated; native guest acceptance open.
- [ ] **MKFIFO** - source integrated; native guest acceptance open.
- [ ] **MKTEMP** - prerequisite for external SORT; prioritize atomic exclusive
  creation and a shared LIBC temporary-file helper before external sorting.
  Create unique temporary files (and directories if
  supported) under the selected temporary directory. Require atomic
  exclusive creation; no check-then-create race. Establish provider
  prerequisites and permissions before implementing the command.
- [x] **REALPATH** - native bounded path resolution using the shared VFS
  walker and formatter; GCC/KCC command acceptance 48/48 across PDP-6
  and KA10. Twelve target walker/credential checks passed; full guest
  mount traversal and unprivileged login remain open.
- [ ] **FLOCK** - DEFERRED: current file_lock only updates process-local
  descriptor state; interprocess conflict detection and acquisition
  semantics are prerequisites. Command-level native file locking using SYS_FLOCK and
  dsys_flock. Agree shared/exclusive acquisition, waiting/refusal,
  file/FD lifetime across RUN/EXEC and cleanup on failure or termination.
  Verify actual ownership and provider semantics; do not assume Unix
  flock compatibility or introduce a second lock manager.

### Text, streams and conversion

Support multiple input/output operands wherever the corresponding OpenBSD
utility supports them, subject to native descriptor limits and semantics.

- [x] **HEAD** - logical SIXBIT character count, historical count syntax,
  multiple-file headers and bounded prefix copying. GCC/KCC native
  acceptance 36/36 across PDP-6 and KA10; D6FS CLEAN.
- [ ] **REGEX library (LIBREGSIX)** - independent selective-link archive
  in userland/libregsix; shared prerequisite for GREP, ED, SED and AWK,
  and reusable by EX/VI. Reuse LIBC packed SIXBIT primitives where useful.
  Implement compact POSIX-style BRE and ERE subsets. Adopt C-SIX
  punctuation spellings @<, @>, @! for braces and alternation, with the
  conventional BRE backslash prefix; @@ represents literal @ and ordinary
  ! is literal. Do not apply C-SIX letter case conversion to regex input.

  Accepted design decisions (2026-12-30):

  - Support BRE/ERE grouping and repetition of grouped expressions.
    Grouping must work independently of capture tracking.
  - Support optional subexpression captures as half-open SIXBIT character
    offsets into the original input, using bounded caller-owned storage.
    GREP and standard AWK need grouping but not capture tracking; ED,
    EX, VI and SED need captures for substitutions.
  - Support replacement references (\1 through \9) in consuming
    utilities, not in the pattern matcher. Consumers own replacement
    expansion; reuse a common helper where appropriate.
  - Deliberately omit pattern backreferences: matching previously captured
    text inside the pattern is outside the supported language. Reject
    unsupported syntax explicitly rather than silently treating it as
    literal text. This is a deliberate POSIX BRE compatibility limitation;
    native SIXBIT punctuation also differs from POSIX spelling. Do not
    claim full POSIX regex compliance.
  - Prefer tagged NFA capture tracking over repeated match reconstruction
    if target timing confirms the benefit within required memory bounds.
  - Preserve a capture-free execution path with no capture-storage or
    capture-tracking overhead. Separate archive members where practical
    so capture-free consumers do not link capture-specific code. Reuse
    common compiler and matcher primitives rather than duplicate engines.
  - Keep compiled programs and execution workspace caller-owned and
    bounded; no unbounded recursive backtracking or hidden allocation.
    Report malformed patterns, unsupported features and insufficient
    storage distinctly. No allocation/free API is required for the
    current caller-owned program representation.
  - Prioritize execution speed, then resident RAM and stack usage. Keep
    C89 compatibility for GCC/KCC. Use existing Policy mechanisms for
    resident words, stack, register spills and execution cost wherever
    applicable; assess Policy coverage before proposing new verification.
  - Qualify host and native regressions in daimos-testkit before consumer
    integration, covering GCC/KCC on PDP-6 and KA10, capture-free and
    capture-enabled execution, nested/repeated groups, unmatched and
    empty captures, ambiguous alternatives, replacement references in
    consumers, rejected pattern backreferences, exact workspace bounds,
    and selective archive extraction. Define and test submatch selection
    semantics before declaring capture support complete.

  Current implementation: initial capture-free engine supports literal,
  wildcard, anchors, bracket classes, atom/group repetition, nested
  grouping and alternatives. All 56 host and native regression checks
  pass on PDP-6/KA10 with GCC/KCC, including selective archive linking
  (2026-12-30). Resource qualification remains pending. Compiler
  nesting is provisionally bounded
  at eight groups pending native stack measurements. Capture support is integrated in SED; word
  boundaries, named classes,
  optimized search and full qualification remain open. Pattern
  backreferences are excluded, not an outstanding implementation task.
  Final architecture/API documentation belongs in pdp10-doc after
  implementation and validation; this entry records the accepted design
  and outstanding work, not a claim of completed functionality.
- [x] **GREP** - REGSiX integration: BRE, ERE, fixed strings, inversion,
  counts, line numbers, quiet, whole-record and matching-input modes.
  Host 9/9 and native GCC/KCC PDP-6/KA10 20/20 scoped checks passed.
  Additional native option coverage remains part of release qualification.
- [x] **SED** - shared REGSiX compiler, executor and captures integrated;
  numeric substitution occurrence and input record numbering implemented.
  GCC/KCC native acceptance 160/160 across PDP-6 and KA10; D6FS CLEAN.
- [ ] **AWK** - DEFERRED until the shared REGEX library supports ERE.
- [ ] **WC** - add human-readable counts (-H); distinguish logical characters
  from physical storage words.
- [ ] **TEE** - transparent raw 36-bit stream duplication by default; append
  (-A), multiple outputs, stdout-only operation and independent errors.
- [ ] **TAIL** - record and raw SIXBIT character counts (-N/-C), start-relative
  counts, reverse records, multiple inputs, remove 31-record limit; follow
  descriptor/pathname (-F/-FF), detect truncation and replacement. Verify
  seek, identity and timed-wait prerequisites.
- [ ] **CUT** - multiple/open-ended column ranges, field selection (-F),
  configurable delimiter (-D), suppress undelimited records (-S), multiple inputs.
- [ ] **SORT** - numeric/reverse/unique sorting, keys, field delimiters,
  sorted-order verification, merge sorted inputs, multiple inputs and
  output selection. Implement bounded-memory external merge sorting after
  atomic temporary-file creation and shared LIBC helper are available.
- [x] **DD** - agreed functional scope accepted: BS/IBS/OBS,
  SKIP/SEEK, CONV NOTRUNC, checked numeric operands and offsets,
  non-seekable input, partial I/O accounting, word-transfer statistics
  and reliable error status. GCC/KCC builds and native PDP-6 DCS and
  KA10 CTY acceptance pass (16 DD probes per machine); host DD/CAT/CMP
  regressions pass. DD.SIXMD updated. Other conversions are out of scope.
- [x] DD register-spill elimination: GCC -Os PDP-6 zero, TEXT 530 to
  521 words, frame 48 to 46. KCC KA10 TEXT unchanged; frame +1 word.
  Host and native GCC/KCC functional acceptance pass.
- [x] DD review complete; separate execution-time measurement is not required.

- [x] DD BSD-only KEYWORD=VALUE syntax: separate keyword/value operands
  rejected. Host DD (13 cases), DSH grammar and native PDP-6 DCS
  and KA10 CTY pass (18 DD probes, GCC/KCC; 23 total per machine;
  D6FS CLEAN after orderly shutdown on both).
- [ ] **STRINGS** - review.
- [ ] **HEXDUMP** - review.
- [ ] **TR** - source integrated; native guest acceptance open.
- [ ] **UNIQ** - source integrated; native guest acceptance open.
- [ ] **REV** - source integrated; native guest acceptance open.
- [ ] **OD** - source integrated; native guest acceptance open.
- [ ] **ASCII2SIX** - source integrated; native guest acceptance open.
- [ ] **SIX2ASCII** - source integrated; native guest acceptance open.
- [ ] **NL** - bounded streaming line/record numbering using existing
  S6REC I/O and numeric formatting.
- [ ] **TSORT** - bounded topological sorting of dependency records,
  with cycle detection. Reuse MAKE graph primitives if appropriate;
  agree input/output grammar and memory bounds before implementation.
- [ ] **COLUMN** - space-aligned column output for native records;
  agree bounded row/column processing without requiring TAB.
- [ ] **COLRM** - remove selected character columns from records.
- [ ] **CSPLIT** - split a file by record number or supported pattern;
  reuse SPLIT and existing pattern-matching primitives.
- [ ] **FOLD** - wrap long native text records at a requested width.
- [ ] **LOOK** - search sorted text records using native collation and
  bounded file access; no compulsory dictionary installation.
- [ ] **RS** - reshape native text into rows and columns, using spaces
  and agreed record/field separators; measure storage requirements.

### Shell helpers, arithmetic and diagnostics

- [ ] **ECHO** - review.
- [ ] **TRUE** - review.
- [ ] **FALSE** - review.
- [ ] **TEST** - review.
- [ ] **BRACKET** - review.
- [ ] **ENV** - review.
- [ ] **WHICH** - review.
- [ ] **EXPR** - review.
- [ ] **BC** - review.
- [ ] **CAL** - review.
- [ ] **XARGS** - review.
- [ ] **ARGS** - source integrated; native guest acceptance open.
- [ ] **SLEEP** - source integrated; native guest acceptance open.
- [ ] **YES** - source integrated; native guest acceptance open.
- [ ] **FACTOR** - source integrated; native guest acceptance open.
- [ ] **PRIME** - source integrated; native guest acceptance open.
- [ ] **RAND** - source integrated; native guest acceptance open.
- [ ] **SUM** - source integrated; native guest acceptance open.
- [ ] **CRC** - source integrated; native guest acceptance open.
- [ ] **ID** - source integrated; native guest acceptance open.
- [ ] **TTY** - source integrated; native guest acceptance open.
- [ ] **SEQ** - source integrated; native guest acceptance open.
- [ ] **BENCH** - source integrated; native guest acceptance open.
- [ ] **CPUSPEED** - source integrated; native guest acceptance open.
- [ ] **DIS** - source integrated; native guest acceptance open.
- [ ] **DXRINFO** - source integrated; native guest acceptance open.
- [ ] **PRINTF** - bounded formatted command output for scripts, reusing
  appropriate native libc formatting primitives. Agree supported
  conversions, escapes and record semantics; no duplicate printf engine.
- [ ] **TIMEOUT** - run a command with a bounded deadline, using native
  RUN/WAIT, sleep and event/lifetime interfaces. Agree cancellation,
  child-tree cleanup and exit status; never signal an unrelated process.
- [ ] **NOHUP** - support an explicitly detached or hangup-tolerant
  command under the existing process lifetime, terminal and event
  policy. Check whether Policy or existing DSH facilities suffice
  before adding implementation; no change to default session cleanup.
- [ ] **DUMP** - inspect native process/memory diagnostic snapshots
  through existing authorized interfaces. Reuse OD, HEXDUMP, DIS and
  DXRINFO where appropriate. No unrestricted live memory reader;
  assess any missing diagnostic contract with the user first.
- [ ] **UNITS** - native unit conversion with a compact English unit
  table, bounded parsing and appropriate numeric precision; no locales.
- [ ] **CALENDAR** - optional lightweight date-based reminders from
  native text records. Reuse DATE/CAL and existing time semantics;
  keep independent of accounting and unnecessary background services.

### Documentation and terminal/display

- [ ] **MAN** - review.
- [ ] **HELP** - review.
- [ ] **APROPOS** - review.
- [ ] **CLEAR** - review.
- [ ] **TTYOUT** - review.
- [ ] **DPYVIEW** - review.
- [ ] **RESET** - restore the supported terminal input/output state
  through native TTY controls. Reuse STTY/CLEAR and later TERMCAP
  primitives; do not reset another session's terminal.
- [ ] **SCRIPT** - record a terminal session using existing terminal
  and process interfaces. Agree capture, privacy, echo and cleanup
  semantics before implementation; do not record hidden credentials.

### Missing small programs and pending port candidates

- [ ] **SIXMD-CHECK** - review/port.
- [ ] **CSIX** - native source exists; qualify current native converter.
- [ ] **S6TEXT** - review/port.
- [ ] **DXRCHECK** - review/port.
- [ ] **WHOAMI** - review/port.
- [ ] **WHO** - review/port.
- [ ] **CHGRP** - review/port.
- [ ] **UNAME** - review/port.
- [ ] **UPTIME** - review/port.
- [ ] **STTY** - review/port.
- [ ] **NICE** - review/port.
- [ ] **TIME** - review/port.
- [ ] **SYNC** - review/port.
- [ ] **FILE** - review/port.
- [ ] **LESS-like pager (MORE/LESS name to be agreed)** - one native
  pager, not two implementations. Forward/backward paging, line scrolling,
  search, quit and bounded file/record navigation. Accept files and pipes;
  for nonseekable input agree bounded history/spooling policy. Reuse the
  editor/terminal primitives where available; no full-file RAM buffer.
  Basic terminal mode now, reusable TERMCAP integration in phase 3.
- [ ] **TOP** - interactive process monitor using existing PS/MonitorFS
  and process/memory reporting interfaces. Bounded refresh, PID/state,
  command and memory columns; CPU accounting only if reliable counters
  exist. No polling daemon, full process-table copy or fabricated CPU
  percentages. Reuse terminal capability/display code when available.
- [ ] **SPLIT** - review/port.
- [ ] **COMM** - review/port.
- [ ] **JOIN** - review/port.
- [ ] **PASTE** - review/port.
- [ ] **READLINK** - review/port.
- [ ] **NM** - review/port.
- [ ] **SIZE** - review/port.
- [ ] **STRIP** - review/port.
- [ ] **DIFF** - review/port.
- [ ] **PATCH** - review/port.
- [ ] **UNIFDEF** - simplify conditional C preprocessor sections using
  existing C source encodings and parser primitives; preserve unknown
  conditions rather than silently deleting source.
- [ ] **WHAT** - extract version/identification markers from native
  text and executable/object data; reuse STRINGS and word-stream I/O.
- [ ] **CONVERT** (provisional name) - native data/word-format conversion
  inspired by FILEX, TAPCNV and VMS CONVERT. Inventory existing CSIX,
  S6TEXT, ASCII2SIX/SIX2ASCII and media converters first; consolidate or
  reuse their implementations instead of duplicating conversions.
  Agree concrete formats, packed byte sizes, record boundaries, padding,
  word ordering and failure behavior. Optional foreign-media exchange
  only for a demonstrated use case and supported device/format.

### Approved extensions to existing or already planned tools

These are part of the owning tool's individual implementation cycle,
not separate ports or parallel tasks. Confirm exact interfaces when
that tool is selected.

- [ ] DIFF: integrate SDIFF-style side-by-side comparison; space-based
  output and bounded memory. DIFF3 is a distinct larger tool in phase 6.
- [ ] PASTE: integrate LAM-style parallel record joining with native
  delimiters and existing field semantics.
- [ ] MEMSTAT: VMSTAT-style memory/process statistics and relevant
  PSTAT-style resource reporting, GETCONF/PAGESIZE-style native system
  limits and mapping granularity. No fictitious POSIX/hardware-page
  values or separate VMSTAT/PSTAT binaries.
- [ ] TOP: SYSTAT-style selectable process, memory and I/O views using
  common IOSTAT/MEMSTAT/FSTAT readers; no separate SYSTAT implementation.
- [ ] NICE: RENICE-style authorized changes to existing process
  priorities via the native ABI.
- [ ] PS and KILL: PGREP/PKILL-style process selection where useful;
  agree safe matching and permission semantics. No duplicate binaries.
- [ ] LOGDUMP: DMESG-style filtering/display of available kernel log
  events. LOGSTORE retains its existing ring policy; no NEWSYSLOG.
- [ ] INIT/CONFIGCTL: assess RCCTL-style service inspection/control
  within existing INIT and administrative policy; agree activation and
  privilege rules, no second service manager.
- [ ] WHO: W-style session and activity display from existing process
  and terminal data, without introducing accounting records.
- [ ] SEQ/RAND: JOT-style sequences and random output where useful;
  no separate JOT binary or cryptographic claims for RAND.
- [ ] XARGS: apply commands to agreed argument groups (APPLY-inspired);
  reuse the native RUN argument and resource-limit handling.
- [ ] CHECK: add native path validity checking (PATHCHK-inspired),
  distinct from existence checks. Use actual VFS/provider name, path
  and character limits, including D6FS; no POSIX portability claim.
- [ ] ID: report the original login identity if the actual session
  contract exposes it; distinguish it from effective UID/GID and
  untrusted environment text. No separate LOGNAME binary.
- [ ] USERCTL/Policy: assess authorized active-group selection
  (NEWGRP-inspired) using the existing native credential/domain model.
  Agree authorization and execution lifetime before implementation;
  do not introduce supplementary groups or bypass permissions solely
  for compatibility.
- [ ] PS/MEMSTAT/MonitorFS: expose useful native IPC ownership and
  resource information (IPCS-inspired) from existing state. Assess
  safe owner-authorized cleanup (IPCRM-inspired) through existing
  lifecycle/administrative operations and Policy. No SysV IPC ABI,
  new resource registry or unrestricted removal command.
- [ ] LS/STAT: useful detailed attributes and directory listings,
  including modification-time ordering, inspired by TOPS directory
  utilities. DU/DF: directory and volume usage detail from ITS DSKUSE;
  no quotas, per-user accounting or duplicate statistics database.
- [ ] MOUNT: assess safe changes to active mount attributes using the
  existing provider and administrative Policy, without assuming Unix
  remount semantics or disturbing live owners.
- [ ] MEMSTAT/IOSTAT: expose actual cache residency and device activity
  when already available (FINCORE-inspired). TOP: incorporate useful
  PEEK/WATCH/GWATCH/SYSTAT/MONITOR observations from the native data.
- [ ] WRITE/TALK: useful short-message delivery inspired by ITS QSEND;
  use existing terminal permissions and session interfaces.
- [ ] CMP: optional differing word offsets and halfword/bit differences;
  preserve exact native word comparison and distinguish I/O failures.
- [ ] OD: 36-bit octal, left/right halfwords, SIXBIT, packed ASCII7 and
  agreed byte-field views; support bounded ranges and full valid word
  offsets without silent truncation. TYPBIN is a reference, not a new
  executable name.
- [ ] S6TEXT: record-format inspection and statistics (lengths,
  boundaries, invalid records, padding and encoding); reuse one grammar
  for checking and conversion. No full-file resident buffer.
- [ ] SORT: native field/key selection, numeric comparison and merging
  sorted record streams; consider bounded external sorting where needed.
  No mandatory Unix collation, TAB handling or separate MERGE binary.
- [x] DD: source/destination offsets, block sizes, range handling and
  partial I/O accepted. Preserve traditional BSD KEYWORD=VALUE syntax
  and native word units. See the completed DD entry above.
- [ ] DXRINFO/DXRCHECK: detailed image, segment, memory requirements and
  relocation information. Assess safe resource declaration changes only
  if a real native format/loader contract supports them (CHMEM reference);
  never patch executable sizes to bypass admission or RAM limits.

### Cross-cutting implementation requirements

Apply these only to the selected utility and its shared dependencies.
Preserve the integrated C replacements for the 18 former ASMUTILS
commands; their native guest qualification is still open. No optional
ASMUTILS package or duplicate assembler implementations. ID, TTY, SEQ,
MKFIFO and symbolic-link-only LN have integrated source/manuals and host
checks; native guest acceptance remains open. SEQ includes signed 36-bit
values and negative steps.

SIXMD-CHECK, CSIX, S6TEXT and DXRCHECK must share existing host/native
parsers and bounded libraries where possible: descriptor/bundle generation
with LIBHELP, CSIX reverse conversion assessment, S6TEXT encode/decode/
check with ASCII2SIX/SIX2ASCII (assess merging S6FILTER), and structural
DXR validation with DXRINFO. Native word streams, not host eight-byte
containers. Use MonitorFS for native administration; no old SYSCTL/DEVIO
ABI. DIFF/PATCH and STRIP reuse existing native source/object readers;
CTAGS belongs to phase 3. CAT/CMP scoped acceptance is complete; native
MAKE acceptance belongs to phase 5. No second parallel tool project.

### Optional or policy-dependent candidates

- [ ] SU - agree identity-change and credential policy before work.
- [ ] WRITE - existing terminal/device contract required.
- [ ] WALL - existing terminal/device contract required.
- [ ] MESG - existing terminal access policy required.
- [ ] RX - serial file transfer; clarify relation to UUCP before work.
- [ ] SX - serial file transfer; clarify relation to UUCP before work.
- [ ] FMT - lower priority.
- [ ] SPELL - assess a standalone command interface to the shared
  English spelling checker in phase 3, not an independent engine.
  Defer the command until that library is available if necessary.
- [ ] PR - lower priority.
- [ ] BANNER - lower priority.
- [ ] UUENCODE - lower priority; check existing conversion tools.
- [ ] UUDECODE - lower priority; check existing conversion tools.
- [ ] CKSUM - lower priority; do not duplicate SUM/CRC without reason.
- [ ] KILLALL - process-control policy decision required.
- [ ] REBOOT - system-control policy decision required.

- [ ] **Dhrystone benchmark (optional):** assess a small native C port,
  using the existing clock interface and a documented reproducible
  workload. Account for 36-bit words, compiler optimization and timer
  resolution; keep it separate from BENCH/CPUSPEED. Implement only if
  meaningful results and a suitably small memory footprint are feasible.

- [ ] **Optional native graphics conversion:** assess a small IMG2DPIC
  variant for already prepared monochrome bitmaps and native Type-340
  words, without ImageMagick or general image-format support.

- [ ] **Native D6CODEC tools:** bounded-memory D6BLOCK compression and
  decompression, including current compressed DXR format; agree a single native interface without compatibility aliases or
  duplicate codecs. Use only the canonical D6 block format.

- [ ] **Native file archive (36-bit only):** define a small versioned
  word-stream archive for D6FS files and directories. Preserve exact
  logical 36-bit words, native paths and representable file metadata.
  Support creation, listing and extraction with bounded streaming
  storage and explicit destination/overwrite policy. Validate lengths
  and paths before extraction; do not extend D6FS merely for archiving.
  No TAR, CPIO or POSIX byte-stream archive compatibility at this stage.
  Keep the file archive distinct from DARC object-library archives;
  reuse existing word I/O and, if needed, the current D6CODEC separately.

### Shared native libraries

LIBC/LIBSYS/CRT0/LIBHELP and existing EDCORE are supporting code, not
separate parallel projects during the one-tool cycle. Audit missing
interfaces against the real native ABI, reuse packed SIXBIT/S6REC and
bounded word I/O, and preserve the C locale and PDP-6/KA10 integer ABI.
No blanket POSIX compatibility layer. The deferred optimization
candidate below remains optional.

- [ ] **LIBC assembly candidates (deferred):** profile bounded-RAM
  `qsort` and only then `strcpy`, `strncpy`, `strcat`, `strncat`,
  `strchr`, `strrchr`, with native timing, size, stack and semantic
  regressions; keep ordinary C unless measured benefit is clear.

## 3. Editor and TERMCAP

- [ ] **Native ED/EX/VI (Elvis reference):** finish shared EDCORE
  acceptance, ED/EX and disk-backed text management before fullscreen VI.
  Reuse implemented packed range editing, one-change checkpoint/restore,
  VI actions and discardable history; keep text mutation, motion/action
  and display/policy separate. DSH-specific acceptance is in phase 1.
  Include spelling, folding and optional syntax highlighting via abstract
  attributes; serial, Type 340/342, III and Knight TV. No Tektronix or
  URL features.

- [ ] TERMCAP: design one small native terminal-capability interface for
  the editor and reusable terminal clients. Agree the native data format,
  supported capabilities and terminal classes before implementation.
  Keep data in SIXBIT/S6REC where practical, avoid a second heavyweight
  terminal stack, and preserve the existing serial/Type 340/342/III/
  Knight TV targets. No assumed terminfo or Unix compatibility.
- [ ] TPUT: small command interface to the agreed TERMCAP capabilities;
  use the same library as ED/EX/VI, RESET and other terminal clients.
- [ ] CTAGS: implement bounded symbol-index generation compatible with
  native source encodings and ED/EX/VI navigation. Agree supported
  source languages and index format first.
- [ ] ED/EX/VI: consume structured native compiler/assembler diagnostics
  with source file, line and message navigation (BSD ERROR-inspired).
  Reuse one agreed diagnostics format; no separate ERROR command.

### VI document and language plugins

VI is the primary native text-processing and source-editing application.
Implement document processing as VI modes/plugins, not as a second
standalone word processor. Keep the base editor usable without plugins,
dictionaries, language runtimes or document metadata. Share EDCORE's
packed SIXBIT/ASCII7 editing and disk-backed text storage and the native
terminal abstraction. DSH's bounded line editor must not acquire these
dependencies.

- [ ] Define a compact, versioned VI plugin interface for mode selection,
  highlighting, indentation, folding, context-sensitive editing and
  diagnostics. Support explicit selection and useful file-type detection.
  Agree the loading mechanism and RAM budget; prefer bounded on-demand
  modules using existing facilities. No compulsory general plugin loader
  or resident scripting interpreter. Keep inactive modes out of RAM.
  Separate reusable language and document services from VI-specific
  commands, key bindings and editor state. Design the service boundary
  so the deferred Emacs-like editor can reuse the same plugins or their
  underlying libraries without requiring a Lisp runtime in VI.
- [ ] Markdown (MD): headings, lists, emphasis, links, code blocks,
  navigation, paragraph reflow and readable native preview. Preserve
  source records and code blocks; no HTML/browser requirement.
- [ ] SIXMD: manual-page structure, semantic headings, synopsis, options,
  operands, examples and exit-status editing/navigation. Reuse the
  authoritative SIXMD grammar, SIXMD-CHECK and LIBHELP. Support optional
  validation and preview of uninstalled source documents.
- [ ] C: native C/CSIX source encodings, syntax highlighting, indentation,
  delimiters, source/symbol navigation and KCC diagnostics.
- [ ] Assembler: DAS mnemonics, labels, operands, directives, expressions,
  indentation, symbol navigation and DAS diagnostics.
- [ ] DSH shell script: native quoting, expansions, control structures,
  indentation and syntax diagnostics. Use the actual DSH grammar; syntax
  checking must not execute scripts or perform their substitutions.
- [ ] AWK: patterns, actions, expressions and syntax diagnostics.
- [ ] LISP: forms, matching parentheses, indentation, definitions and
  diagnostics; coordinate with the deferred Lisp/MACLISP implementation.
- [ ] FORTRAN: source-form-aware editing, applicable statement fields,
  indentation and diagnostics for the agreed native dialect.
- [ ] BASIC: statement-aware editing, labels/line numbers where applicable,
  indentation and diagnostics for the agreed native dialect.
- [ ] LUA: highlighting, indentation, block/expression matching and syntax
  diagnostics for an agreed Lua version. This is editor support, not a
  commitment to port a general Lua interpreter before 0.9.

### Shared source and natural-language checking

- [ ] Provide actual programming-language syntax checking, not merely
  highlighting and delimiter matching. Reuse authoritative native
  parsers/validators via bounded, non-executing check interfaces where
  available. Emit structured file/record/column/severity diagnostics for
  VI navigation. Syntax checks must not run user code or produce programs.
  Distinguish syntax from semantic/compile errors and unsupported checks.
  Do not duplicate full language parsers or require a resident language
  server. Language modes and lightweight lexical checks belong in phase 3;
  qualify full checks against their respective tool implementations when
  available in later phases. Agree checker scope for languages whose native
  implementations are deferred past 0.9; do not silently advance those
  language runtimes or claim lexical checks are complete syntax checking.
- [ ] Shared English spelling checker: compact dictionary, bounded lookup,
  optional user word lists and suggestions subject to RAM. Reuse for VI
  and SPELL. Avoid loading the entire dictionary into RAM.
- [ ] English grammar and sentence-structure checking: bounded rule-based
  diagnostics for common grammatical errors, punctuation and sentence
  structure; evaluate accuracy and false positives against test texts.
  Distinguish grammar from spelling. Do not promise complete natural-
  language understanding. English only; no locale or translation system.
- [ ] Integrate checks with document modes and source comments where
  appropriate; distinguish prose from code, identifiers, literals and
  SIXMD markup. Support explicit check ranges, diagnostic navigation and
  optional incremental checking with measured RAM/latency. Do not modify
  source automatically. Agree individual checker functionality before
  implementation; preserve the one-tool-at-a-time development policy.

### SIXMD preview application

- [ ] Native SIXMD preview program (provisional name SIXVIEW), usable
  independently and from VI. Render uninstalled SIXMD source documents,
  including the document currently being edited when requested, on DEC
  Type 340 vector displays and ordinary TERMCAP terminals. Reuse one
  authoritative SIXMD parser/renderer and LIBHELP; share the display
  backend with other native applications where appropriate. Provide
  readable headings, emphasis, lists, code/examples and page/scroll
  navigation within actual device capabilities. Use native vector/text
  primitives on Type 340, no raster framebuffer or GUI toolkit. Bound
  layout and display-list storage; stream or page large documents.
  Agree preview refresh and temporary-file handling before coding.
  No duplicate MAN/HELP implementation or mandatory documentation
  dependency for minimal executables. Qualify both display backends and
  malformed/missing document handling in phase 3.

- [ ] Qualify editor file/record boundaries, large disk-backed editing,
  terminal input/output, failures, recovery and peak RAM on real
  emulator terminal/device models. DSH's bounded line editor remains
  independent of loading a full-screen editor.

## 4. DAS and native linker/archive toolchain

- [ ] Finish DAS RAM and speed optimization, including its existing
  DOVL02 overlay design and native self-hosting/assembly correctness.
  Preserve accepted semantics and object/relocation compatibility;
  requalify matching native GCC/KCC builds and real assembly workloads.

- [ ] **Native DAS expression acceptance:** preserve refusal of differences
  between independent DOBJ1 relocation bases; host fast checks pass.
  Qualify full native guest assembly against matching source/images.

- [ ] **Native DLINK:** extend current native capacity/host-native KCPP
  qualification to selective archive/missing-symbol and RH18/LH18
  behavior, including the accepted unused-EXTERN and expiry fixes.

- [ ] DLINK: complete native fold-plan validation/consumption and
  accepted native linker feature gaps; preserve strict RH18/LH18 and
  archive-resolution semantics. Work on one tool at a time.
- [ ] DARC: review missing functionality and optimize bounded object
  archive operations; preserve object-library format and native tests.
- [ ] DLINK/DARC: assess LORDER-style object dependency reporting as
  an extension using existing symbol/archive readers; add no redundant
  standalone dependency tool unless a real missing use case is agreed.
- [ ] OBJDUMP: review native inspection gaps and share DOBJ/DXR readers
  with the related small tools.
- [ ] CREF - bounded native symbol cross-reference tool for assembler
  and C source definitions and uses. Reuse DAS/KCC optional reference
  output and CTAGS/source-location primitives where applicable.
  Agree one compact reference record format, disk-backed grouping and
  scope/label identity. No permanent compiler state or separate CRSREF
  alias; TYPREL-style object inspection belongs to OBJDUMP.
  Qualify DAS-side output here, KCC-side output in phase 5.
  Include useful C call-graph/hierarchy analysis (CFLOW/CXREF-inspired)
  from KCC source references, with bounded traversal, recursion/cycle
  handling and explicit unresolved indirect calls. No separate binaries.
- [ ] P10FOLD: native bounded-memory port and qualified DLINK integration;
  use exact relocation-aware fold plans, no unsafe folding.
- [ ] P10OBJOPT: lower priority, only if a native advisory implementation
  is RAM-feasible. Do not make it a mandatory native optimizer.

## 5. KCC - one native compiler with internal overlays

- [ ] Optimize and port KCC from its separate native phase executables
  to one compiler invocation / process with bounded internal overlays.
  Retain phase semantics and canonical intermediate representations as
  required, but avoid separate process launch and redundant resident
  state. Agree overlay boundaries and peak RAM budgets before the
  architectural change. Measure code, data, overlay lifetimes, scratch
  and whole-process VM; do not keep all former phase images resident.
  Preserve the independent native KCC toolchain and supported target
  ABI. Do not interpret one-phase compiler as requiring all compiler
  passes to execute simultaneously or without internal passes.

- [ ] **Native KCC KPARSE correctness:** investigate the still-reported
  constant-expression overflow on ordinary IDENTWDS and array sizes,
  including the original CHKOVF/JFCL semantics, generated code and
  source/toolchain identity. Retest with current KCC; do not disable
  legitimate overflow detection. Capture native KPT4 progress.

- [ ] **Native KPARSE progress and RAM:** diagnose the KIR graph writer's
  linear FINDPTR lookup (captured 7679-entry scan, quadratic work),
  design/test a bounded-memory fix if still reproducible, and measure
  native runtime/RAM. Separately examine the event 050636 stalled
  storage-state observation before changing I/O wakeup behavior.

- [ ] **Finish native KCC self-hosting:** once compiler correctness blockers are
  fixed, run native MAKE ALL/INSTALL, measure KPARSE/phase RAM and
  time, rebuild kernel and one controlled userland component using
  native CPP/KCC/libc/CRT0/libsys, then test full native rebuilding.
  Qualify current DAS/MAKE C-SIX source staging and native Makefiles.
  Honor the phase 1 DSH image-limit gate; the complete two-generation
  transition and clean native rebuild remain open.

- [ ] Prepare the final native self-hosting source distribution with
  all source required to rebuild the shipped kernel, userspace, native
  toolchain, libraries and necessary native helper programs. Include
  headers, native Makefiles, required configuration/build inputs and
  sources for generated native components as needed. Use actual native
  SIXBIT/CSIX/word encodings and filesystem naming limits. Audit the
  existing /SYSTEM/SOURCE and /OPTION/SOURCE staging rather than
  introducing another source hierarchy without agreement. Exclude
  testkit/test sources, host-only utilities, host build products,
  intermediate/generated build artifacts and unrelated repository data
  from the source distribution. Required installed native executables,
  libraries and bootstrap inputs are distinct from unwanted build
  artifacts. Resolve native replacements for any host-only build steps.

- [ ] **Native MAKE large-graph correctness:** test graph limits above
  768 dependency/384 recipe links, sorted-index cost, actual KCC
  graph invalidation, suffix rule ordering, and the exact required
  recursive variable/MAKEFLAGS and recipe syntax. Keep SIXBIT-only
  uppercase input and serial execution; do not add parallel builds.

- [ ] **Native MAKEDEPEND (deferred within 0.9):** evaluate using
  native KCC preprocessing for dependency extraction; otherwise port
  a minimal conservative C89 recursive include scanner with cycle,
  -I and Makefile-output handling. Test on host and DAIMOS against
  the imported `userland/makedepend/PORT-STATUS.MD` reference.
  If the imported implementation is selected, inventory its file,
  directory and stdio dependencies; implement only actually needed
  native interfaces, not host-like stubs or a general POSIX layer.
  Preserve preprocessing logic, adapt path resolution and redirection
  to native SIXBIT/record semantics, bound parser memory and measure
  peak RAM. Build with KCC/DAS/DLINK and execute in DAIMOS. Compare
  conditional include graphs and dependencies against the host scan,
  and test incremental rebuilds.

- [ ] MAKE: complete the source-linked native MAKE option/goal
  and native build acceptance, using the current source-matched shell
  and toolchain. Preserve accepted tests and serial build policy.
- [ ] KCC: assess optional bounded static C diagnostics (LINT-inspired)
  within existing analysis passes and source locations. Share the
  structured diagnostic and CREF output contracts with DAS and ED/EX/VI.
  Do not add a separate lint executable or a duplicate parser.

## 6. Larger native tools

Implement or finish these programs sequentially after KCC and its
self-hosting prerequisites; confirm functionality and resource limits
for each before implementation.

Each larger application has its own scope/design review, RAM budget,
source/license selection and qualification. Do not treat these as a
bulk small-tool port or start them in phase 2. The user approves the
implementation scope before each begins.

- [ ] AWK - deferred pending shared REGEX ERE support.
- [ ] SED - deferred pending shared REGEX library; audit, extend, optimize and
  test it, not a new unconditional port.
- [ ] CRON
- [ ] PROF
- [ ] YACC
- [ ] LEX
- [ ] M4
- [ ] AT: include useful native batch submission/queue and job-status
  functionality inspired by TOPS BATCON/SUBMIT and VMS SUBMIT; reuse
  the agreed AT/CRON activation and process-lifetime policy. No separate
  batch subsystem or compatibility command names.
- [ ] RCS - feasibility review before committing to a native port.
  D6FS has 24-character SIXBIT names, no hard links and a documented
  cross-directory rename crash window. Check repository naming, locking,
  atomic publication/recovery, extent limits, native source encodings
  and bounded delta reconstruction against the actual provider.
  Reuse DIFF/PATCH. If traditional RCS does not fit, discuss a native
  revision-store design or defer it; do not extend D6FS solely for RCS.
  No RCS format compatibility claim or mandatory CVS/Git dependency.
  Agree feasibility and release scope before implementation.
- [ ] INDENT - native C source formatter, with CSIX-compatible source
  handling and preserved comments/literals. Agree formatting options
  and memory bounds; reuse existing lexer/parser where feasible.
- [ ] DIFF3 - three-way file comparison and agreed merge behavior;
  reuse DIFF primitives and bounded file-backed processing.
- [ ] TALK - local interactive user-to-user communication, using
  native terminal/session permissions and existing IPC. Agree consent,
  invitation, endpoint and disconnect semantics. No mandatory network
  talk daemon or new background service without approval.
- [ ] Universal interactive-fiction player (provisional name IFPLAY):
  one native program and invocation for the major adventure formats,
  with format detection and optional explicit format selection. Required
  engines: Z-machine (Z-code V1-V8, qualify each supported version),
  Level 9 A-code, and Glulx (Glulxe or a suitable compatible engine).
  Also assess Magnetic Scrolls, Scott Adams/ScottFree, AGT, AdvSys,
  ALAN 2/3, Hugo, TADS 2/3 and ADRIFT; agree exact version coverage and
  RAM-feasible release scope before porting. Research existing engines
  and their licenses; Gargoyle is a useful multi-format architecture
  reference (https://github.com/garglk/garglk), not a direct GUI port.
  One common text/Glk, file, input, save/restore and display layer;
  format-specific interpreter cores loaded as overlays, only one active
  at a time. Reuse native terminal, TERMCAP and DEC Type 340 primitives.
  Inspect TENEX DIS340 as a native display-library reference; do not
  port it as an additional compatibility command.
  Preserve native vector graphics where available; assess bounded offline
  bitmap-to-vector conversion for raster-only artwork separately, with
  text fallback. Do not claim full raster/graphics compatibility.
  Preserve exact guest word widths (including Glulx 32-bit arithmetic)
  on the 36-bit host, packed byte representation, bounded file-backed
  story data and measured peak RAM. Support Blorb containers where
  needed by Z-code/Glulx. Keep saves format-specific. No resident game
  service, duplicate UI per engine or mandatory dependency in the base
  system. Qualify engines sequentially within the single IFPLAY program;
  document unsupported format versions and features explicitly.

No additional mandatory interpreter, scheduler service or general POSIX
compatibility infrastructure. Define activation/service policy for AT
and CRON before adding daemons.

## 7. UUCP and mailing

- [ ] **CU** - interactive serial connection tool, using the common
  communications primitives needed by UUCP and RX/SX. Agree device
  ownership, terminal restoration and disconnect behavior. Qualify as
  one tool at a time; no mandatory communications daemon.

- [ ] Implement UUCP as a separately installable package, including
  mailing, using the supported native communications and file interfaces.
  Agree protocol, spool/queue, authentication, file ownership, retry
  and local delivery policy before coding; test bounded RAM and
  interrupted transfers. No standalone MAIL port, mandatory mail
  service, or dependency on UUCP in the base userland.
  Include native queue inspection, cancellation and status management
  (UUSTAT-inspired), and authorized remote job submission/execution
  (UUX-inspired). Agree allowlisted operations, peer authentication,
  least-privilege execution and spool ownership through Policy first;
  no unrestricted remote shell or compatibility command aliases.

## 8. Installation, media and storage tools

Complete the native installer and maintenance tools before release.
Kernel/provider operations remain owned by TODO.MD P4; no unrestricted
raw block access, no implicit destructive operations, no change to the
filesystem format solely for a convenience tool. Use one tool at a time.

- [ ] **INSTALL** - review.
- [ ] **MKFS.DTFS** - review.
- [ ] **FSCK.DTFS** - review.
- [ ] **MOUNT.DTFS** - review.
- [ ] **SWAPCTL** - inspect and control supported swap activation via
  existing AUXSTORE/INIT/storage policy. Keep formatting in MKSWAP;
  refuse unsafe changes with live owners. No independent swap manager.
- [ ] **MT** - native magnetic-tape positioning/status/control using
  the actual device interfaces; explicitly select unit and distinguish
  destructive operations. No Unix device ABI emulation.
- [ ] **TCOPY** - copy and compare magnetic-tape records and filemarks,
  inspired by TCOPY/MTACPY. Reuse native MT and word/block I/O;
  preserve actual media boundaries and report short reads, controller
  errors and verification results. Explicit source/target and write
  policy; ask whether existing Policy can handle the verification
  requirements before designing an additional mechanism.
- [ ] **MTREE** - describe and check native directory trees and
  representable metadata for installation/recovery. Reuse CHECK/STAT
  and native path traversal; use a compact format, no compulsory hashes.
- [ ] **FSDB.D6FS** - inspect native D6FS metadata with bounded shared
  filesystem decoding. Read-only inspection by default; agree any
  repair functionality separately with FSCK.D6FS and provider policy.

- [ ] **MKSWAP utility:** supply inspection/dry-run and explicit
  destructive confirmation for separately chosen DSK/DRM swap and
  optional LOGSTORE regions; reject existing formats and overlaps.
  Unattended boot never autoformats swap. The existing native DTFS
  raw-block and D6FS read interfaces do not provide safe DSK/DRM
  provisioning. Use the narrow privileged AUXSTORE maintenance
  operation tracked in TODO.MD P4, with live-owner exclusion and
  interruption/restart qualification. Do not export unrestricted raw
  writes or bypass provider ownership policy.

- [ ] **PACK.D6FS native front end (0.9):** use the provider operation
  tracked in TODO.MD P4 for safe online extent moves. Keep filesystem
  mutation, live ownership, reserved regions and crash recovery in the
  provider. The bounded userspace front end selects and controls the
  operation. Qualify interrupted moves and exact old/new data before
  release. Distinguish from offline packfs.

- [ ] **Native storage maintenance:** MKFS.D6FS (MKD6FS equivalent),
  FSCK.D6FS (D6FSCK equivalent), D6BAD and LOGSTORE maintenance not
  covered by LOGD/LOGDUMP/LOGDRAIN. Combine D6SWAP/MKAUXSTORE functions
  with MKSWAP where appropriate; online PACK.D6FS uses the provider
  operation in TODO.MD P4.
  Formatting and repair require explicit device selection, ownership
  exclusion and failure recovery. After unified TSFS, implement
  MKFS.TSFS and FSCK.TSFS (MKTSFS/TSFSCHECK equivalents). Existing
  MKFS.DTFS/FSCK.DTFS are not new ports. Names are provisional.
  D6BAD: bounded read-only media scan (READALL-inspired), shared device
  error reporting and existing bad-block policy. MKFS/FSCK: support
  useful volume identification/label operations only if the actual
  provider format supports them. FSDB.D6FS and existing install/media
  tools own useful DSKDMP/CHECKD disk inspection functions.

- [ ] MKSTREAM
- [ ] DXRCONVERT
- [ ] WORDS2PT
- [ ] MKBOOTBANNER
- [ ] Native boot-media installation equivalents of MKDSK, MKDT and
  MKTAP. Reuse native media/device interfaces, not simulator container
  formats. Assess a small shared installer front end.

- [ ] **Host image-tool regressions:** add target-source-format and
  roundtrip tests for MKDT, MKSTREAM and WORDS2PT; keep current
  production grouped-codec Stage-1/DXR/TSFS format fully matched.

- [ ] **Safe recovery mode and maintenance media:** design a small
  single-user/recovery DECtape with existing tools, separate from a
  new INITFS root; test cold boot and no-data-loss repair policy.

- [ ] ARCHIVE: assess BSD DUMP/RESTORE-style backup and recovery needs
  within the existing native 36-bit archive design; test exact file and
  representable metadata round trips. Do not introduce a second archive
  format, raw filesystem dump interface or overwrite the distinct DUMP
  diagnostic command.
  Include useful multi-volume streaming, media-boundary and recovery
  handling (VOL, TOPS BACKUP/DUMPER and VMS BACKUP references) within the
  same native archive format. Do not require multi-volume support to
  read ordinary single-volume archives. Agree continuation and recovery
  semantics before implementation; no separate VOL/DUMPER aliases.

- [ ] Define and test the installation/update/recovery sequence:
  fresh media, native executable/manual/descriptor packaging,
  configuration, explicit target selection, safe failed-install
  recovery and a subsequent clean boot. Discuss package/layout policy
  before implementing it.

- [ ] Integrate the complete native self-hosting source distribution
  and Makefiles into the final release image, including kernel sources
  and native helper sources. Agree image layout and media capacity;
  source files are disk/media contents, not resident kernel memory.
  Keep tests and host-only build tooling outside the shipped image.

Host-only tools remain host-only: P10RUN, P10JOB, P10PERF, DTA2DTR,
DTR2DTA, DAS2, emulator binaries, GCC cross tools and MKINITFS0.
No TAR/CPIO/PAX compatibility; the native ARCHIVE format is 36-bit only.

## 9. DAIMOS 0.9 release

- [ ] Complete phases 1-8 and explicitly agree any outstanding optional
  or policy-dependent items deferred from 0.9. No silent omissions.
- [ ] Run native end-to-end edit/build/link/install/run self-hosting
  and boot/login/shell/terminal, filesystem and package regressions
  with source-matched toolchain and media. Complete testkit acceptance,
  correct manuals and reproducible release images.
- [ ] From a clean final self-hosting release image, rebuild the kernel,
  native toolchain and shipped userspace using the included source,
  Makefiles and native helpers without importing missing host utilities
  or intermediate build artifacts. Check completeness and exclusion of
  tests/host-only material. Perform qualification through the external
  daimos-testkit. No release acceptance from source presence alone.
- [ ] Requalify the already accepted rudimentary KA10 K17 baseline
  (native 64K ONESEG scope, supported roots/terminals) on the final
  release sources; require no regression in that limited scope.
  Do not make full KA10 architecture, high segment, shared TEXT or
  wider controller support a 0.9 prerequisite.
- [ ] Confirm kernel release gates in TODO.MD/kcore-todo.md, including
  unified TSFS before release and the final live RAM accounting.
  Use the existing kernel-only 32K and supported full-system profiles;
  a full 32K user system remains a separate deferred size goal.
- [ ] Freeze the release feature set, installed toolchain identities,
  manuals, release media and test evidence; publish 0.9 only
  after accepted results.
- [ ] LOGIN password-hash and credential update acceptance; no plaintext
  production account credentials. Demonstrate minimal executables run
  without SIXMD or descriptor metadata.

- [ ] **Full GCC/KCC regression groups:** rerun only remaining failed
  disk-testkit groups and complete an end-to-end clean matrix after
  toolchain fixes; previously passed individual groups are not new
  implementation tasks.

### Suggestions to confirm before extending release scope

The roadmap also needs an explicit base-system acceptance pass
(INIT, LOGIN, account/permission policy, configuration and clean
shutdown), a minimal native libc/toolchain ABI contract, documentation
and complete installation/recovery tests. The relevant existing work
is assigned above. Do not introduce a new package manager, a new
security model, or additional applications without discussion.

## Deferred architecture (not required for 0.9 unless explicitly approved)

### Post-0.9 system and development tools

- [ ] CVS - evaluate a native project revision-control layer after the
  RCS feasibility decision and acceptance of a suitable revision store;
  no mandatory network transport.
- [ ] KTRACE/KDUMP - bounded native tracing and offline trace display;
  agree event selection, permissions and storage cost before adding
  instrumentation. No permanent always-on accounting infrastructure.
- [ ] CHROOT - evaluate a native restricted filesystem namespace after
  0.9. Review Policy/domain support first; kernel/VFS prerequisites and
  security semantics need separate approval, not a Unix compatibility
  promise.
- [ ] GROWFS - evaluate safe native filesystem expansion after 0.9,
  subject to D6FS/TSFS provider format and crash-recovery contracts.
- [ ] FINGER - local user-information lookup after 0.9; respect account
  visibility and do not require a network daemon.
- [ ] TMUX-like terminal multiplexer - post-0.9 design review; assess
  native terminal/session support and RAM, not an unconditional port of
  the modern Unix implementation.
- [ ] Session attachment/detachment: evaluate native process, domain
  and terminal lifetime support inspired by TOPS ATTACH/DETACH, in
  conjunction with the deferred terminal multiplexer where appropriate.
  No separate compatibility commands or default session-policy changes.

### Post-0.9 printing package

- [ ] Separate optional printing package (LPR), independently installed
  like UUCP. Reuse the native line-printer interface. Assess bounded
  spooling and LPQ/LPRM job inspection/cancellation only as part of this
  package; no mandatory spooler or printer dependency in base userland.

### Post-0.9 native debugging

- [ ] **DDT** - native symbolic PDP-6/PDP-10 debugger, reusing the
  DOBJ/DXR symbol and relocation readers, assembler/disassembler and
  terminal libraries. Agree process attachment, breakpoints, memory
  access and protection policy before implementation. Not a 0.9 gate.

### Post-0.9 applications and games

- [ ] ASTEROIDS - port for native DEC Type 340 vector graphics.
- [ ] SPACEWAR! - port with native vector display and suitable controls.
- [ ] BSDGames package: port the classic BSD games collection except
  ADVENTURE. Audit the selected upstream collection, per-game licenses,
  native terminal requirements, word sizes, data files and RAM limits.
  Reuse TERMCAP and bounded shared game support where useful; qualify
  individual games sequentially. Resolve duplicate non-game utilities
  against existing DAIMOS commands rather than shipping redundant ports.
  Keep the package optional and post-0.9; no base-system dependency.
- [ ] Consider one or two additional games only after discussion; avoid
  a general game framework and keep all games optional.
- [ ] EMACS-like editor with Lisp-based extension language, broadly
  modeled on GNU Emacs 18 or 19. Evaluate historic source, licensing,
  Lisp/runtime requirements, RAM and disk-backed buffer management;
  reuse native terminal and editor libraries where appropriate. Not a
  requirement for ED/EX/VI or the 0.9 release.
  Reuse VI's language/document plugins and shared checking services
  where feasible. Alternatively implement Emacs-specific plugins in
  MACLISP, binding to the common native parsers, renderers, spelling
  and grammar libraries rather than duplicating those engines.
  Decide plugin API adaptation and Lisp bindings during post-0.9 design;
  do not require GNU Emacs Lisp compatibility or burden the 0.9 editor.
- [ ] BASIC - separately scoped native language interpreter/compiler.
- [ ] LISP - evaluate a native Lisp implementation, including historical
  PDP-10 MACLISP as a reference/port candidate; coordinate reusable
  runtime with the Emacs-like editor. Do not require two Lisp runtimes.
- [ ] FORTRAN - separately scoped native compiler/runtime; assess
  historic PDP-10 implementations, numeric semantics and RAM.
- [ ] Optional Midnight Commander-like two-panel file manager; reuse
  native file operations, LESS, ED/EX/VI and TERMCAP. No DIRED port.
- [ ] Siag-like native spreadsheet - separately installable post-0.9
  application. Use Siag Office (https://www.siag.nu/) as a functional
  reference; assess reusable non-GUI code and licenses rather than
  committing to a direct port. Agree cells/ranges, formulas, numeric
  functions, relative/absolute references, dependency recalculation,
  cycle/error handling, native save/load and delimited data exchange.
  Prefer sparse or disk-backed cell storage, bounded formula evaluation
  and incremental recalculation. Reuse native numeric, TERMCAP and
  Type 340 display libraries where appropriate; assess display and
  charting scope separately. No X11, mandatory Lisp runtime or modern
  office-format compatibility. Text processing belongs to VI plugins
  in phase 3, not a separate office word processor. Do not expand this
  into a general office suite without agreement.

- [ ] **Optional userspace overlays and shared TEXT:** outside the
  explicitly required DSH, DAS and KCC overlay work; after working
  self-hosted programs and measured DSH/KCC/editor memory,
  experiment with safe opt-in overlays and PDP-6 shared execution
  areas without growing KCORE's permanent footprint.
  Preserve process isolation; the common-window/BLT proposal is not an
  approved production contract. No shared-area implementation authorized.

- [ ] **Runtime-selectable shared libraries (deferred):** design a
  common shared-library ABI with processor-specific implementations,
  initially the portable and optimized PDP-6 floating-point runtime.
  Select a compatible library at load time using trusted system CPU
  information (and the required integer ABI), then bind its exported
  symbols once. Keep only the selected implementation resident; do
  not link both bodies or add per-call CPU dispatch. Preserve the
  canonical DF representation and existing native71/raw72 ABI boundary.
  Reject incompatible libraries; permit an explicitly compatible
  portable variant when appropriate. Measure loader/binding overhead,
  shared code residency and per-process RAM before adoption; qualify
  selection, relocation, ABI compatibility and execution in emulators.
  Static architecture-specific linking remains the default until this
  optional facility is independently qualified. No new permanent
  KCORE machinery merely to support library selection.
