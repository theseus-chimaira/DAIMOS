# DAIMOS USERSPACE TODO - release 0.9 (2026-12-12, V15)

## Default DSH admission resolved (2026-12-14)

The GCC standard-101 build now passes the unchanged 16K initial VM and
036000 image gates at 16304 words (80 words below the VM limit).
Previous 16744 words; isolated strip-only 16573. Reuse the existing
native71 frame passes on the explicit standard C domain, excluding
dsh_exec with its inline DPB assembly. Retain the ordinary non-PURE
link, two-word folding floor, runtime archives, full packed reader,
editor/completion, 904-word heap reserve and 1024-word stack reserve.
Canonical frame helper names encode the saved-register count. Minimal
11596-word image remains byte-identical; KCC link recipe unchanged.
Current source-built host tools reproduce both GCC images byte-identically.

Existing frame ABI suites 20/20 PASS, host parser/executor/profile,
grammar, packed RUN/EXEC, completion/editor and manual checks PASS.
Fresh 96K PDP-6 standard guest: DCS0 ROOT login, ECHO, external TRUE,
orderly HALT and CLEAN media PASS. The earlier WCNSLS image build
blocker is resolved; after private host-tool and native KCC bootstrap
installation, the test boots and reaches its original OPEN assertion,
which fails for /DEV/WCNSLS (<O). Track the device failure separately,
not as a DSH admission failure.

Optional standard-111 (history enabled) remains above the VM limit:
17506 words, excess 1122. Full pressure, timing and interactive guest
acceptance, KCC standard and the 12KW memory goal remain open. Do not
increase the limits or disable features to qualify these profiles.
Evidence HOME/tmp/dsh-standard-fit.wdbvgq.

Single owner of open userspace implementation, optimization and acceptance
work. This roadmap supersedes the former userspace P5/P7 scheduling in
TODO.MD. Kernel, filesystem-provider and hardware work
remains in TODO.MD, kcore-todo.md and SIZEOPT.MD. Test code belongs in
daimos-testkit; completed evidence belongs in PROJECT-STATE.MD and
pdp10-doc; manuals remain in the DAIMOS source tree.

## Working order and rules

1. Optimize and qualify DSH until the image and runtime limits pass.
2. Finish small native tools one at a time.
3. Finish the editor and TERMCAP.
4. Finish DAS optimization and its native toolchain dependencies.
5. Optimize and port KCC as one native compiler with internal overlays;
   finish native self-hosting.
6. Implement or finish the larger tools.
7. Implement the separate UUCP package, including mailing.
8. Complete native installation and maintenance tools.
9. Release DAIMOS 0.9 with rudimentary KA10 support.

Phases 1 and 2 may proceed concurrently (operator decision 2026-12-12).
DSH optimization and acceptance remain active release requirements, not
a scheduling gate for individual small utilities. Preserve the remaining
phase order and actual technical dependencies; compiler/assembler/kernel
defects take precedence over feature or size work. If a dependency would
change the order, explain it and ask before extending scope.

During phase 2, and for individual programs in later phases, work on
exactly ONE program at a time: inspect the present source, manuals and
accepted tests; discuss missing functionality and interfaces with the
user; implement the agreed functionality, optimize, test, and report
the result before moving to the next program. Ask when behavior, policy,
scope or a design decision is unclear; do not silently invent contracts.
Agree the next tool and its scope with the user before starting it.
Before implementing a potential verification scheme, ask whether the
existing Policy mechanism can do the job. No bulk ports, parallel
implementation of different tools or feature creep. Actual defects in
shared libraries/toolchain may be fixed as prerequisites to the current
tool; measure net linked RAM cost and check affected clients.

### Mandatory per-utility development cycle

Apply this cycle to every native utility, including existing utilities,
new implementations, extensions and separately installed packages.
Only one utility is active at a time.

1. Inspect the current implementation, existing tests, relevant native
   interfaces and useful Unix reference functionality.
2. Before implementation or extension, present a short proposed command
   synopsis and discuss it with the user: supported options, operands,
   defaults, native units, input/output behavior and exit status. Explain
   meaningful deviations from Unix. Agree the interface and scope before
   changing code. Standardization and simplicity take priority.
3. Define the expected behavior and per-utility regression cases from
   the agreed interface. Review and reuse existing tests; add missing
   coverage in daimos-testkit. Do not silently change test expectations
   to match a defective implementation.
4. Implement the agreed functionality, reuse shared libraries, then
   optimize for RAM first and execution speed second.
5. Execute the relevant tests against current source-matched native
   binaries, measure resource use and report results, remaining defects
   and unsupported cases. Update manuals and completed documentation.
6. Only after acceptance, close the utility task and discuss the next
   utility. An unresolved blocker is not a completed task.

Every utility must have individually identifiable automated regression
coverage in daimos-testkit, even when it shares an implementation or a
test driver with other utilities. Cover each agreed option and operand,
default invocation, useful option combinations, invalid/missing/extra
arguments, boundary values, expected output and exit status, applicable
I/O and permission failures, and pipe/redirection behavior. Include
native record/word semantics and resource limits where relevant. Test
only meaningful supported behavior, not arbitrary Unix compatibility.
Existing utilities with incomplete coverage must acquire the missing
tests during their own review. Maintain per-utility test evidence and
the release regression inventory; successful compilation alone is not
functional acceptance. Tests are a development/release requirement,
not an executable admission or SIXMD metadata requirement.

Per-tool acceptance: documented interface and error semantics; existing
functional regressions retained; focused positive/negative, boundary,
failure, redirection/pipe and resource tests where applicable; native
GCC/KCC compilation where supported, GCC-only for size-critical
configurations, and source-matched emulator execution; measure TEXT,
DATA, BSS, stack, heap, peak rounded VM and speed; update SIXMD and
pdp10-doc only to match tested behavior. RAM consumption is the primary
optimization target, execution speed second, disk size secondary.
Reuse existing bounded/packed library primitives. Never bypass a
size, correctness, permission or relocation check. Record blockers
explicitly; host build alone is not native runtime acceptance.

### C-first implementation and measured assembly exceptions

Small utilities are normally written in C. Reuse shared library
functions before considering utility-private assembly. Handwritten ASM
in a utility is allowed only for a function/module that cannot usefully
be factored into a reusable library and for which optimized C generates
very inefficient code. Require approximately 50 percent reduction in
the affected code size, including necessary helper code, with positive
net linked RAM benefit. Otherwise retain C. Fix compiler/assembler
defects first; no assembly workaround for incorrect code generation.
Libraries are also C-first, but measured execution-time savings as well
as code and RAM savings can justify assembly for reusable hot paths.
The utility-private 50 percent code-size threshold is not a mandatory
library threshold. Compare equivalent optimized C and ASM, including
call overhead, linked footprint, stack, heap and native timing; preserve
ABI, readability, documentation and regression coverage. No blanket
assembly rewrite. DSH has the explicit measured hot-path exception below; its size,
semantic and native acceptance gates remain in force.

The no-physical-hardware verification policy in TODO.MD applies to
this entire roadmap, including historic references to physical testing.

Userland policy (2026-12-09): English is the only supported human
language. No translated catalogs, gettext, regional date/number formats,
or runtime locale selection. Preserve the fixed C locale semantics
required by C and the existing SIXBIT/ASCII7 source encodings. Markdown
and native SIXMD/S6REC are the standard documentation formats; no
nroff/troff/groff, roff macro packages or parallel manual format.

Native SIXBIT has no TAB character. Text utilities use native spaces,
record boundaries and explicitly agreed delimiters. Do not port EXPAND,
UNEXPAND, VIS or UNVIS, or introduce a TAB representation just to emulate
Unix text tools. Preserve the existing ASCII7 import/export contracts.
No user/process accounting subsystem or filesystem quotas (AC,
LASTCOMM, QUOTA and related tools). Existing authentication/event logs
and LAST's bounded login-history view are not accounting databases.
Functionality, not compatibility, is the design goal. Historical Unix,
ITS, TENEX, TOPS-10/20 and VMS utilities are functional references, not
mandatory command-line, file-format or behavioral specifications. Use
native 36-bit words, SIXBIT/S6REC, existing DAIMOS interfaces and agreed
native options. Standardization and simplification of the native
command-line interface take precedence over Unix option compatibility.
Use OpenBSD utilities as the usual functional reference, with short
options only and native SIXBIT/S6REC text semantics. Explicit encoding
conversion and agreed external formats remain exceptions. Generally
follow familiar Unix utility options and operands where they
fit the native functionality and common DAIMOS conventions. Prefer
consistent option meanings, operand ordering, defaults, error handling
and shared argument-parsing libraries across tools over exact imitation
of individual Unix utilities. Omit redundant or unnecessary options;
adapt units and semantics to native word and record formats. Agree and
document deviations during each tool's individual review. Extend the
appropriate existing program where possible;
do not add alternate executable names, basename-selected compatibility
modes, alias binaries or compatibility wrappers merely to reproduce
foreign commands. Review existing command aliases in their own tool
cycle; no unrelated removals. Explicitly required external data/protocol
formats (e.g. IFPLAY story formats and UUCP) remain distinct requirements.
No SCCS, standalone DB utility or ITS DIRED port.
The final POSIX utility review adds useful functionality to existing
owners, not new compatibility commands. No standalone HASH command
or resident command cache without demonstrated benefit. ASA-style
printer carriage control may be considered with post-0.9 FORTRAN and
printing. No TABS, ICONV, PAX, LINK/UNLINK, COMPRESS/UNCOMPRESS/ZCAT,
AR/CC/SH, LP or MAILX compatibility aliases or duplicate implementations.
Use the native conversion, archive, file, codec, toolchain, shell,
printing and UUCP facilities instead.
Do not port COL/UL/DEROFF, ELF-specific CTFDUMP, LIBTOOL, PKGCONF,
LOCATE, DC or separate GETOPT/GETCONF/PAGESIZE tools: use the existing
native alternatives where applicable. No SHA256SUM command.

SIXMD documentation and derived command descriptors are optional metadata,
not executable admission requirements. Minimal DXRs with no manual or
descriptor must build, install and run normally, both directly and under
DSH. Missing, invalid or unsupported descriptors disable the corresponding
metadata-driven completion/features; ordinary command execution, argument
passing and independent path/name lookup remain available. MAN and HELP
report that the undocumented topic is unavailable; APROPOS does not index
it. Do not synthesize manuals or require empty placeholder records.
Keep documentation checks for documented commands and shipped release
manuals, not for arbitrary user programs. No new executable dependency,
mandatory descriptor scan or freshness verification on RUN/EXEC.

- [ ] **Compiler/assembler regression gate:** rerun current PDP-6
  codegen/ABI/relocation and native KCC phase tests after each fix;
  correctly rebuild and install a current source-matched host toolchain
  before judging native KCPP/KPARSE/KOPT/KGEN. Never accept stale
  binaries or paper over compiler errors in the kernel.

## 1. DSH - independent release gate

### V196/V206 agreed minimal-profile contract (2026-12-09)

- GCC only for minimal/tape size-critical configurations; KCC builds
  are not a size-critical acceptance requirement. KCC remains supported
  for non-size-critical configurations and toolchain development.
- Retain shell functions, LOCAL, TRAP, ALIAS/UNALIAS, GETOPTS, simple
  parameter expansion, command substitution, ordinary job control,
  top-level background groups and external/builtin/function pipelines.
- Omit editor, history, completion, dynamic prompts, here documents and
  background jobs within a background group or pipeline worker. Retain
  extended parameter operators (:-, :=, :+, :?) are standard-only.
  V206 removes SET in both profiles; keep NAME=VALUE and existing
  EXPORT/ALIAS assignment forms. No CAPTURE builtin.
  Retain other standard-profile functionality. Larger standard here documents remain
  deferred until the minimal size/runtime gate, not a larger pipe ring.
- Primary optimization goal revised 2026-12-12: reduce physically
  retained private user RAM after PURE TEXT DROP to <=1 KW (1024
  words), replacing the earlier 2 KW goal. Report kernel-owned U-area
  and other process overhead separately; do not omit them from total
  physical cost. Active logical VM <=12 KW remains a separate goal.
  Establish actual DROP/restore measurements, not merely DATA+BSS or
  sector-rounded geometry. Account for live heap, stack, slack and
  all cost moved into TEXT or kernel/MRES. Scope of the 1 KW goal
  across ordinary idle and maximum live-variable workloads remains
  to be established. No implicit reduction of admitted resource limits
  or of the active 1024-word stack reserve. Reuse existing PURE
  lifecycle, MM accounting, Policy and zero-tail facilities where
  appropriate; establish applicability before extending them.
- [ ] Optional future PURE extension (operator 2026-12-12):
  evaluate partial zero-tail omission for a contiguous trailing
  zero-filled region, including unused stack capacity where applicable.
  Preserve logical VM, addresses and active stack capacity; reconstruct
  omitted words as zero before resume. Reuse existing RAW/Zero-Tail
  lifecycle and MM ownership contracts. First quantify actual savings
  at blocked/idle states and account for resident kernel/MRES cost.
  Heap above the stack may prevent useful suffix omission. Assess
  existing Policy coverage before proposing any new verification.
  No general mutable compression, implementation approval or default
  enablement implied. Retain the existing complete zero-tail case.
- Active VM target revised 2026-12-10: peak DSH logical VM <=12 KW
  (12288 words); two further 1024-word pages from V287 suffice.
  This supersedes the earlier strict-below-12KW requirement. Operator
  decision 2026-12-11 retires the 10 KW DSH TEXT/image-size guide.
  Optimize actual RAM and execution cost without a fixed TEXT target. Retain
  all other admitted resource limits and the 1024-word stack reserve.
  V235 rebuilt with current installed GCC V845 (6684256d), all link
  objects and DXR identical; initial13205, PS sample14336, peak unknown.

### Structural consolidation before further local size changes

- [x] V197 regular source emits and evaluates one packed length-coded
  postfix IR for functions, traps, SOURCE and worker bodies. Remove
  AST lower/lift and clone paths from the production build. Preserve
  parser and execution budgets. Old AST parser remains unlinked as the
  independent regression oracle; complete native release/pressure
  qualification remains open.
- [x] V198 flatten lexer/source collection, removing the token pointer
  index. Preserve exact count/fill, allocation refusal, here document
  tail ownership and direct postfix input. No resource-limit changes.
- [x] V199 integrate V97 one-word live heap header and bounded native
  arithmetic. Existing layout/boundary fixtures pass against actual
  production source; preserve cache policy and all admission limits.
- [x] V200 integrate V98 packed alias pairs and shared SIXBIT slice/output
  operations; preserve allocation-free replacement and V140 wire.
- [x] V201 integrate direct counted numeric/job/CD builtin operands,
  retaining fixed variable/alias objects only where required. Reuse
  u_s6_uint; preserve existing operand bounds and native semantics.
- [x] V202 integrate V65 native RUN/EXEC record and environment leaves;
  share RUN header/map completion and fd presence with worker launch.
  Existing packet formats, limits and failure semantics retained.
- [x] V203 directly serialize packed snapshot variables and fill short
  worker requests once; incrementally track wire chunks. Exact wide
  allocations and all previous packet bounds remain unchanged.
- [x] V204 integrate V108 completed-source arena reuse and V87 native
  argv storage operations; existing repeated/distinct wide pressure
  fixtures functionally pass. No current high-water improvement proven.
- [x] V205 measure current V204 code attribution and document structural
  research in pdp10-doc/USER/DSH-STRUCTURAL-ARCHITECTURE.MD.
  Target at least3000 structural TEXT words as first milestone; 10 KW
  TEXT requires3441 words removed from the V204 DOBJ total13681.
  Compiler/folding gains supplementary, not assumed. No frequent
  overlay switching or resource-limit reduction.
- [x] V206 remove redundant SET builtin (both profiles); retain
  NAME=VALUE, EXPORT NAME=VALUE and ALIAS NAME=VALUE. Minimal omits
  extended parameter operators; standard retains them. No CAPTURE.
  Initial GCC minimal14520 vs14919 (-399); standard-00015372 vs15445.
  Bare SET listing is removed. Long independent names/values can use
  READ; versioned pressure witnesses preserve the original load.
- [x] V207 isolated whole-word wildcard quoting experiment: 104 TEXT
  words saved, expansion frame67->20, but three native mixed-pattern
  regressions. Rejected; production V206 unchanged.
- [ ] V205-G: investigate fragment/sparse quoting only with existing
  semantics, including mixed literal/active wildcards, escape/expansion
  ordering, empty operands and CASE. No production language change
  before measurement and review. Common state primitives take priority.
- [x] V208 first V205-A integration: remove unused fixed positional view;
  share native slot lookup and allocate/copy/publish between ordinary
  variables and LOCAL, and name validation for READ/GETOPTS/LOCAL.
  Preserve local restore/export/OPTIND and V140 wire. GCC minimal
  initial14319 vs14520; TEXT13082 vs13282. Native and host tests pass.
- [x] V209 remove global fixed variable scratch and unused production
  iteration entry; borrow raw values for expansion and GETOPTS, share
  packed append primitive. Initial14230 vs14319, TEXT13008 vs13082,
  BSS213 vs225. Preserve heap layout, visibility and mutation semantics.
- [ ] V205-A continued: assess further direct PATH/EXPORT mutation
  and remaining fixed snapshots; avoid extending borrow lifetime across
  state changes. Reassess >=30 percent reduction of affected code
  including helpers, then prioritize common process executor.
- [x] V210 first V205-B integration: share wait-event handling for fresh
  external commands, foreground pipelines, JOBS polling and WAIT/FG.
  Publish one four-word progress record; preserve full blocking WAIT
  status and existing packed job layout. Initial14181 vs14230.
- [x] V211 share ordinary lookup/launch candidate, reuse packed PATH
  append, eliminate redundant launch flag and pipeline PID state.
  Initial14096 vs14181, TEXT12879 vs12964. Native and host tests pass.
- [ ] V205-B continued: common single-stage command and pipeline launch,
  TTY/FD ownership and cancellation; reuse V210 event engine where
  contracts match. Preserve exact-child vs group waits, concurrent
  pipelines and status.
- [x] V212 isolated V205-D operations interpreter experiment:
  nine-bit stream +33 words, fused descriptors +12, factored native
  dispatcher -47 vs V211. Native builtin probes pass all three.
  Reject interpreters for size; integrate common numeric admission
  and native dispatch. Initial14049, TEXT12832. The 40-percent
  interpreter target not achieved. One completed comparison, counter0.
- [x] V213 first V205-C integration: shared function storage, direct
  counted variable/alias import and bounded vector reader. Initial
  14022 vs14049, TEXT12800 vs12832, receive frame91->67. Preserve both
  transport formats and limits; no weakening of admission.
- [x] V214 compact V140 chunks in native writable contiguous startup
  records, after validating all extents; remove receive heap copy.
  Initial14007 vs14022, TEXT12785 vs12800, frame64 vs67.
  No wire/limit changes; peak saving not yet measured.
- [ ] V205-C: common logical worker request, preserving streamed group
  capacity, bounded atomic RUN admission and all validation; direct
  external capture only with equivalent semantics. Measure concurrent
  parent/worker RAM. Then investigate secondary parser/alias/argv paths.
- [ ] V205-F: exceptional measured DSH hot-path ASM after structural
  simplification and shared-library reuse. No fixed 50 percent threshold
  for DSH; evaluate absolute net TEXT/RAM savings, native speed, ABI and
  maintenance cost against equivalent optimized C. Retain C unless
  benefit is compelling. No whole-shell ASM rewrite or toolchain bug
  workaround. Existing general utility rule remains unchanged.
- [x] V215 FUZIX source comparison (V205-H), explicitly advanced by
  user before plateau trigger. See pdp10-doc/USER/
  DSH-FUZIX-COMPARISON.MD. V214 reference unchanged.
- [x] V216 first isolated pull parser comparison: replay admitted
  raw lines into PF62 with one lookahead. A initial13936 (-71), B
  initial13945 (-62); B emits redirects directly into the body tail.
  Both parser and native profile/pipeline tests pass. Reject both
  for raw-source/output lifetime overlap; the31-token case has384
  live heap words vs211 for successful V214 in-place growth.
  Calculated extent, not measured high water. Accepted saving0;
  plateau counter1/2. Production V214 unchanged.
- [x] V217 true reader-driven pull prototype: no full raw/token staging,
  incremental PF62, preserve depth-based admission and failure drain.
  A initial13822/TEXT12600, B initial13830/TEXT12608, vs V214
  initial14007/TEXT12785. B's line-bounded reserve costs8 more TEXT
  than A and reduces modeled grow calls35->7; modeled live extent
  208/389 vs V214 calculated211/406 in-place/relocation. Parser
  differential both PASS, A native profile and LOCAL/SOURCE pass;
  B native multiline and TTY differential21/21 against V214.
  Viable candidate, not production; accepted experimental saving177,
  plateau counter0/2.
- [x] V218 single-pass admission/pull comparison. A uses cumulative
  admitted prefix reserve; B rounds output extent to eight words.
  A initial13784/TEXT12565; B initial13773/TEXT12554 (-57/-54
  vs V217-B, -234/-231 vs V214). Both parser matrices and native
  91-probe suites pass; B pressure18/18 and TRAP20/20 CLEAN.
  Modeled31-token heap A211/407, B201/386 vs V217-B208/389
  in-place/relocation, grow calls11/18 vs7. Prefer B for RAM/TEXT,
  not measured speed. Viable private candidate, counter0/2.
- [x] V219 profile boundary audit and private scope variants:
  actual standard-101/111 initial17845/19095 (image gate fails);
  minimal14007. Large comfort modules already gated. Identified
  uncalled minimal syscall/library entries for targeted pruning.
  No-TRAP initial13683, EXIT-only13767; native focused tests pass.
  Two-job13648 and one-job13580 with no TRAP (size only).
  Production unchanged; profile decision open.
- [x] V220 user-selected minimal profile combined private experiment:
  EXIT-only, two fixed compact job records with recent slot index,
  six-character labels, single-pass V218-B, five unused entries
  pruned in private link. Initial13455 vs14007, TEXT12228 vs12785;
  BSS221 vs213. Fixed job storage and pre-RUN admission prevent
  STOP publication allocation/full-table loss. New independent
  external RUN refused when both slots are occupied; reclaim with
  JOBS/WAIT/FG. Native pipeline35/35, EXIT14/14, reader21/21 and
  corrected V92 BG/device STOP/CONT pass CLEAN. Candidate only.
- [x] V221 resident library comparison: remove absent-history heap
  retries/hook, reuse shared native puts/uint/octal/uint-s6 output.
  Signed sink arithmetic rejected (+3 TEXT); final TEXT12132,
  initial13357 (-96/-98 vs V220), DATA8/BSS221 unchanged.
  Heap model SIMH/AAP2/2, native profile35/35, EXIT14/14,
  builtin36/36 CLEAN. All remaining public entries appear
  referenced except entry roots, free alias and history stub;
  not a complete relocation reachability proof. Counter0/2.
- [x] V222 relocation reachability census of V221 monolith: all27
  objects and388 conservative named/section ranges reachable from
  _start,3542 relocations resolved; all103 non-root public TEXT
  addresses have exact references. No-archive relink byte-identical.
  No confirmed additional dead code. Not a path-sensitive proof,
  standard/overlay scope separate. No size change, counter0/2.
  General resident pruning exhausted; prioritize V215-D1/A next.
- [ ] V238 production port (includes V235/V234/V233/V232/V228/V224/V221/V220/V218-B): share
  lexer/parser and reader with standard without duplicate grammar;
  profile gate EXIT-only, compact jobs, history heap paths and link
  pruning; reuse native output library and packed builtin metadata. Preserve
  full standard TRAP, job table and labels, HERE, interactive
  features, overlays and shared libc APIs. Review full-table
  admission UX and foreground ownership; preserve scoped waits.
  Re-run combined pressure, LOCAL, job/EXIT/reader, standard,
  current-root/tape, KCC where supported, and native 32K/peak/timing
  gates. No raw staging or second lexer pass in minimal candidate.
  No assumed additive saving beyond measured V220.
- [x] V223 ITS/TENEX historical source comparison, see pdp10-doc/
  USER/DSH-ITS-TENEX-COMPARISON.MD. No size change.
- [x] V224/V223-A packed builtin descriptor comparison: paired
  TEXT12117/initial13342 (-15 vs V221), counted-record12136/13361,
  separate mask12122/13347. All three host name12522/mask26 PASS;
  paired native profile35/35 and builtin36/36 CLEAN. Accept paired
  as private baseline; no arity table or interpreter. Counter0/2.
- [x] V226/V223-B direct final RUN packet reuse: contiguous heap
  argv grow/move/restore, unchanged short scratch and fallback.
  A TEXT12280/initial13505, B12261/13486 vs V224 12117/13342.
  Both host V202 matrix plus416 direct checks PASS, corrected native
  wide-argument/PATH tests14/14 each CLEAN. Modeled heap185 vs354
  with grow/fallback; B144 extra resident words and fallback
  unchanged. Reject both for footprint and worst-case RAM.
  Counter2/2; change direction to V215-A temporary lifetimes.
- [x] V228/V223-C common worker RUN launch and packet builder:
  A TEXT12088/initial13313, B12059/13284 vs V224 12117/13342.
  Same wire/limits, worker error vs ordinary path status; both
  host V214 snapshot and V202 RUN/EXEC PASS. B native profile35,
  LOCAL35, group23, substitution10 CLEAN. B accepted privately,
  net58 words saved, counter0/2. Deeper frames; actual peak open.
- [x] V229/V223-D common FD cleanup: shared -S/-IR pipe launch,
  optional pipeline close and single launch call. A12075/13300,
  B12070/13295, C12068/13293 vs V228 TEXT12059/initial13284.
  All larger; C host FD8 patterns/48 worker cases/full table,
  existing scoped WAIT16/16, native profile38/group23/subst10
  CLEAN. Reject comparison, counter1/2. No blanket FD sweep.
  Next V215-C1 tagged expansion/matcher.
- [x] V230/V215-C1 post-expansion tagged matcher: packed7-bit
  TEXT12187/initial13412, on-demand tags12069/13294, tag-bit
  12066/13291 vs V228 12059/13284. All host12192/SIMH612
  oracle checks, native glob/alias/quote31/31 each CLEAN.
  Lexical masks/wire unchanged; no measured RAM or timing gain.
  Reject comparison, counter2/2. Switch to V215-E2 PATH suffix
  reuse; shared environment, D2/C2 and diagnostics remain open.
- [x] V225/V215-D1 append-only final argv comparison: shared index
  of pending/final offsets, lazy compaction by slot search or private
  header tags. A TEXT12134/initial13361, B12137/13364 vs V224
  12117/13342. Both native glob/alias/quote31/31 and bounds13/13
  CLEAN. Rejected for footprint, no demonstrated peak benefit.
  Native V87 retained. One attempt saving0, counter1/2.
- [x] V227/V215-A mark/rewind temporary lifetime comparison:
  full argv/packet arena TEXT12233/initial13459, packet-only
  12203/13429 vs V224 12117/13342. Native heap model SIMH/AAP2/2,
  each pipeline35/35, LOCAL35/35, glob31/31; V224/full pressure
  repeated/distinct9/9 each CLEAN. Modeled adjacent argv+RUN
  extent275 vs274; no demonstrated native peak saving. Reject
  both, one comparison saving0. New-direction counter1/2.
  Next V223-C shared worker/resource lifecycle.
- [x] V233/V215-D2 borrowed glob ranges/shared prefix:
  A TEXT12025/initial13250, B12021/13243, C12025/13247
  vs V232 12039/13264. C recursive frame14 vs93, caller76
  vs38, fixed stack unchanged. All native glob31/31 and adapted
  SIMH V99 fixture PASS; V232/B/C bounds13/13 CLEAN. Prefer C
  despite4 extra resident words vs B for lower recursive stack;
  net17 initial/14 TEXT, counter0/2. Next C2 and diagnostics.
- [x] V231/V215-E2 scoped PATH packet reuse: short-only
  TEXT12198/initial13423, short+wide12195/13420 vs V228
  12059/13284. Both host1404 path/FD/ABI and V202/V228
  matrices PASS, native EXEC/PATH23/23 and wide argv14/14
  each CLEAN. Reject both for footprint; new direction counter1/2.
- [x] V232/V215-E shared raw environment/assignment split:
  A TEXT12052/initial13277, B12046/13271, C12039/13264
  vs V228 12059/13284. All three native SIMH4356 length pairs,
  104 missing separators and startup/ownership tests PASS.
  C guest profile35, builtin36, LOCAL35, EXEC/PATH23 CLEAN.
  Accept C privately, net20 words, counter0/2. Next D2 glob
  component ranges/shared prefix. Ownership/ABI unchanged.
- [x] V234/V215-C2 packed character classification:
  shared SIXBIT operator/name/digit table TEXT11993/initial13215,
  separate name/digit bitmap12044/13266 vs V233 12025/13247.
  Both host lexer266146/expansion63008, SIMH class129 PASS.
  A guest profile35, builtin36, LOCAL35, glob31 CLEAN.
  Accept A privately, net32 words, counter0/2. Timing open.
- [x] V235/V223-D common diagnostic output: A plain shared
  line TEXT11983/initial13205, B optional suffix11986/13208
  vs V234 11993/13215. Both host packed2145, diagnostic550/1650,
  targeted native14/14 CLEAN. A profile35, builtin36, reader21
  CLEAN. Accept A privately, net10 words, counter0/2.
  All12 historical ideas tested, six accepted, six rejected.
  Net152 initial/149 TEXT vs V221. Remaining1743 TEXT to10KW,
  initial917 above12KW peak target. Review budget and production
  integration next; no additional scope reduction authorized.
- [x] V236 renewed V235 size census,28/28 objects,396/396
  conservative regions reachable,3423 relocations resolved,
  no libgcc.a contribution. No confirmed dead code.
  Exclusive TEXT groups: parser/IR/control2460, variables/
  builtins2448, process/I/O2275, command preparation1290,
  worker1010, startup955, SIXBIT/heap820, other libraries628,
  executor pool97. Total11983. V235 initial13205, peak unknown;
  remaining1743 TEXT and at least917 initial to12KW peak.
  No code candidate, no plateau attempt. See V205 document V236.
- [x] V237 fresh/resumed progress comparison: shared WAIT A
  TEXT12008/initial13230, pause B11988/13210, direct slots C
  12017/13237 vs V235 11983/13205; C BSS219 vs221. Reject all.
  Each host1153 lifecycle traces and V210 cleanup/WAIT16,
  native profile38 and BG/STOP fixtures PASS, CLEAN on rerun.
  V235 baseline retained, counter1/2. Next V238 counted operands.
### Active RAM optimization order (2026-12-09)

User priority (revised 2026-12-12): physically retained private user
RAM after PURE TEXT DROP <=1 KW. Active logical VM <=12 KW is a
separate goal. Do not select a smaller BSS or larger immutable prefix
in isolation; compare actual retained and active physical memory.
Continue structural C optimization, overlay/library research and
compiler-generated ASM analysis with current-image peak/regressions.
User permits less restrictive ASM-conversion rules for genuinely
reusable libraries; DSH-private C-to-ASM remains deferred until
explicit approval. Compiler improvements preserve C sources.
Tape boot qualification and execution-speed benchmarking are
deferred until the RAM target has been demonstrated. Compiler and
assembler correctness fixes retain their existing priority. These
scheduling rules override older worklist entries, without dropping
the deferred acceptance requirements or changing resource limits.

- [x] V238 counted operands for READ/LOCAL/GETOPTS: A
  TEXT11960/initial13183, B/C11961/13184, D11964/13187
  vs V235 11983/13205. Prefer C, net21 initial words, LOCAL
  frame30->6, READ46->35, GETOPTS64->42. Native V209 fixture,
  READ37, GETOPTS24, LOCAL35, profile35, builtin36 PASS/CLEAN;
  baseline/C pressure repeated/distinct9 each CLEAN, PS15360
  unchanged. Fixed stack reserve unchanged. Native layout/aliasing
  contract must be reviewed on production port. Counter0/2.
- [x] V239 common bounded worker prefix/count admission, initial
  13157 (-27 vs V238), existing native and host tests PASS.
  V240 direct GCC state clear: initial13119 (-38), frame29 unchanged;
  aggregate temp variant rejected (111 extra stack words). V240
  pressure9+9, profile33, startup28 CLEAN; PS15360/14336 unchanged.
  Fresh current GCC rebuild exact. Private baseline commit1d10cfd7;
  update production port scope to include V239/V240. Counter0/2.
- [x] V241 trim/release parser cache comparison: initial13125/13120/
  13126 vs13119, all pressure runs CLEAN at15360 sampled VM. Reject
  for footprint/no demonstrated rounded VM benefit.
- [x] V242 consolidate cursor state and remove dead parser count:
  initial13108 (-11), parser frame33->30. V218 matrix PASS, reader21
  and pressure9+9 CLEAN. Private baseline3dc14b9c; counter0/2.
- [ ] Optimize dynamic memory consumption explicitly (user priority
  2026-12-10). Measure and reduce live heap payloads, allocator overhead,
  internal/external fragmentation, overlapping temporary lifetimes and
  BRK/VM page growth under legal worst-case loads. Preserve all frozen
  resource limits, failure atomicity and ownership. Evaluate dynamic
  and resident costs together; distinguish raw BRK, live/free heap,
  rounded logical VM, stack and physical RAM. Reuse existing tests
  and Policy/observer evidence; ask before adding a new verifier.
- [x] V243 dynamic placement comparison: upper first-fit selected,
  initial13103 (-5), native allocator model peak355->327 words,
  refusal80->74, no added metadata. Best/bestupper/tail larger;
  all pressure90/90, selected additional85 native checks CLEAN.
  PS15360 unchanged; current-shell raw peak remains unmeasured.
  Baseline9797cf93, counter1/2. Keep dynamic optimization open.
- [ ] Continue structural RAM research on V287 after the measured 14KW milestone. Refresh exclusive
  executor budget, target larger common operations/record lifetimes;
  avoid repeating rejected generic arenas or cache variants. Include
  V239/V240/V242/V243/V247/V248/V250/V251/V252/V253/V254/V255/V256/V257/V259/V262/V263/V264/V265/V267/V269/V271/V272/V274/V275/V276/V277/V281/V282/V283/V284/V285/V286/V287 in eventual common-source port. Preserve bounds.
- [x] V244 reuse V105 observer for monolithic DXR (user approved):
  existing PROCINFO/MEMINFO lack historical BRK/heap peaks. V242/V243
  both raw BRK15122, dynamic1810, peak live1800/free10, VM15360,
  SP13066; four V206 pressure runs36/36 CLEAN,500 heap returns each,
  wrong-image negative control9/9 with zero matches. Testkit1c90d82.
  No demonstrated whole-shell dynamic peak reduction in V243.
- [x] V245 independent persistent pressure:55 distinct names/values,
  verify each, repeated/distinct argv, V244 observed10/10 each image.
  Adjacent equal expanded records: initial13134 vs13103, repeated raw
  BRK14833 (-289), distinct15122 unchanged; VM15360 both. Additional
  regression34/34 each CLEAN. Reject as baseline; counter2/2.
- [x] V246 refresh V243 exclusive size census: TEXT11880, DATA8,
  BSS222;28 objects/396 regions reachable,3405 relocations resolved,
  no archive contribution. First3 groups7148 words; gap1640 TEXT.
- [x] V247 new direction: combine WAIT/FG/BG selection/CONT and
  borrow counted variable/alias operands, common assignment split.
  Initial13049 (-54), TEXT11822 (-58), frame43->32; candidate131
  native checks CLEAN, BRK15122/VM15360 unchanged. Private93e0e8d5,
  counter0/2. Current GCC rebuild exact after compiler update.
- [x] V248 counted worker prefix and path, initial13035 (-14);
  V249 vector/payload emission rejected; V250 shared launch request
  initial13021 (-14), TEXT11796/DATA6/BSS222. V228/V202 PASS,
  each candidate81 clean guest checks incl independent pressure.
  Two initial parallel DCS timeouts; unchanged-timeout reruns PASS,
  cause not established. BRK15122/VM15360 unchanged. Private
  ec30fb81/f8171969, testkit faf9d11, counter0/2.
- [x] V251 common FOR/WHILE/UNTIL driver, OPTIND publication,
  redundant script reset removal: initial13001 (-20), TEXT11776.
  Scope helper rejected. Control observed SP12817->12796; independent
  BRK15122/VM15360 unchanged. Candidate162 successful native checks
  CLEAN; initial standard-only parameter test mismatch16 on both,
  corrected minimal suite PASS. GCC rebind byte-identical. Private
  a452af65, testkit57062f9, counter0/2.
- [x] V252 counted job labels: initial12985 vs13001; new GCC rebind
  12974 vs12990, TEXT11749/DATA6/BSS222. Source saves16, GCC11.
  Pipeline frame46->34, group22->9; alias helper rejected. Each compiler
  candidate93 successful guest checks CLEAN, BRK15122/VM15360 unchanged.
  Reference DCS startup timed out twice, rebound candidate once; candidate
  unchanged-timeout rerun PASS. Cause open. Private eaaea1b9, testkit
  1902dea, counter0/2. Remaining686 resident words to14KW intermediate.
- [x] V253 identity pointer removal (-4 initial), V254 parser-local
  counters and compact owner (-14): initial12956, TEXT11732/DATA6/
  BSS221; intermediate b5fb4041, selected65b2ad4f. Original old SET
  probe fails both; corrected V254 tests97 CLEAN, reference login
  timeout. Adapted V218/V242 oracle168550/365693 PASS. Pressure
  BRK15122/VM15360 unchanged, SP13066->13062. Testkit fd5e888,
  counter0/2. Remaining668 resident words to14KW intermediate.
- [x] V255 packed comparisons, single assignment admission, compact
  startup plan: initial12943 (-13), TEXT11719/DATA6/BSS221. 194 native
  checks PASS/CLEAN incl fresh repeats after startup/login timeouts.
  GCC rebind exact. BRK15122/VM15360 unchanged, SP13052. Private
  e0a8b13e, testkit88cf470, counter0/2;655 resident words to14KW.
- [x] V256 borrowed PATH and native SIXBIT search: initial12866 (-77),
  TEXT11642/DATA6/BSS221. Launch frame34->24. Matched70 checks each
  plus20 candidate pressure PASS/CLEAN; BRK15122/VM15360/SP13052.
  Initial missing EXEC fixtures and overlong boundary probes corrected.
  Private95383a21, testkit3b18f86/95286f0, counter0/2;578 resident
  words to14KW intermediate. Exact census406/408 reachable, two
  apparently unused SIXBIT helpers50 TEXT words; removal not proven.
- [x] V257 isolate two optional SIXBIT routines and use existing V76
  linker reachability for monolithic minimal only. Initial12816 (-50),
  retained TEXT11592/DATA6/BSS221. Standard000 builds +1, both symbols
  retained; KCC optional modules compile and V44 host completion21
  PASS each. Full standard completion fails missing dsys_seek on
  both V256/V257; full standard/KCC/overlay qualification still open.
  Minimal104 native checks CLEAN, BRK15122/VM15360 unchanged. Private
  c7910d21, testkit80158db, counter0/2;528 resident words to14KW.
- [x] V258 alias scanner/borrow comparison rejected (+17/-2/+12).
  V259 reuse record copy and borrow native SOURCE path: initial12795
  (-21), retained TEXT11570/DATA6/BSS221. Preserve native66-char
  storage bound and portable packing. Candidate141 native checks CLEAN,
  including matched25 redirect checks after updating three obsolete
  shared-cursor refusal expectations on both versions. Pressure
  BRK15122/VM15360 unchanged. Private b8fbb1ec, testkit a9e3c07,
  counter0/2;507 resident words to14KW intermediate.
- [x] V260 prefix/vector and V261 startup variants rejected; plateau
  2/2, direction change. V262 RUN scratch31/36/40 compared against48.
  31/36 rejected (+28 heap peak);40 initial12787 (-8), retained
  TEXT11570/DATA6/BSS213, BRK15122/VM15360 unchanged but55 more
  allocations. 182 native candidate checks CLEAN, matched V228/V202
  host fixtures adapted and pass. Private733a38f7, testkit2685ec9,
  counter1/2 after direction change. 499 resident words to14KW.
- [x] V263 share non-evaluating glob scratch with existing RUN/input
  union. Initial12787 unchanged, glob frame76->39, matched SP
  12650->12613, pressure13052->13028. Heap/VM and allocations unchanged.
  119 candidate native checks CLEAN and finite VFS fixture PASS both.
  Private63d08fcc, testkitff0acf1, resident plateau2/2.
- [x] V264 reuse packed variable-name slice and existing decimal
  formatter, share name scan. Initial12708 (-79), retained TEXT11491/
  DATA6/BSS213. Native137 CLEAN; V209 host standard/minimal parameter
  25/12 plus positional both PASS. Correct old fixture lexer/identity
  links. BRK15122/VM15360 unchanged, SP13028->13026. Private0ce3527e,
  testkit647d356, plateau0/2;420 resident words to14KW.
- [x] V265 reuse packed decimal publication for OPTIND, common option
  value and native READ separator search. Initial12673 (-35), retained
  TEXT11456/DATA6/BSS213; matched65 native checks each, candidate
  profile33 and pressure20 CLEAN (118). BRK15122/VM15360/SP13026
  unchanged. Private ac910ff7, testkit ba8e7d3, plateau0/2;385 resident
  words to14KW.
- [x] V266 borrowed WHENCE/packed glob rejected (+1/0/+1). V267
  canonical packed diagnostic join initial12645 (-28), retained
  TEXT11428/DATA6/BSS213. Native135 checks CLEAN, matched diagnostic
  and boundary/observer suites, existing V67 join PASS. Diagnostic
  frame29->37; observed SP12565 and pressure13026 unchanged, heap
  and VM unchanged. Private fcb3abe2, testkit1b35df0, plateau0/2;
  357 resident words to14KW.
- [x] V268/V269 retain stable LOCAL slot pointer and shared name
  predicate, initial12635 (-10), retained TEXT11418/DATA6/BSS213.
  Alternative restore/function/first-character variants rejected.
  Matched86 state checks each, candidate45 profile/quote and20 pressure
  CLEAN; parameter/positional host both profiles PASS. BRK15122/
  VM15360/SP13026 unchanged. Private 6b1c0537, testkit079125f,
  plateau0/2;347 initial words to14KW.
- [x] V270/V271 share snapshot writer bound check and remove unused
  minimal call arguments. Initial12621 (-14), retained TEXT11404/
  DATA6/BSS213. Other chunk walks rejected. Existing V228/V202 host
  fixtures PASS both, native81 CLEAN, standard000 builds13328->13325.
  Pressure BRK15122/VM15360 unchanged, SP13026->13020. Initial LOGIN
  retries both pressure runs, no timeout. Private b47bb97a,
  testkit b4b619f, plateau0/2;333 initial words to14KW.
- [x] V272 reuse packed slice for startup line, initial12602 (-19),
  retained TEXT11385/DATA6/BSS213; common assignment variant rejected.
  Existing V71 GCC/KCC SIMH/AAP and extended180-character range PASS;
  native81 CLEAN, standard000 builds13325->13306. Pressure BRK15122/
  VM15360/SP13020 unchanged; login retries without timeout. Private
  cbd34e34, testkit aa4b02e, plateau0/2;314 resident words to14KW.
- [x] V273/V274 borrow canonical native glob prefix for OPEN/STAT and
  simplify root separator; initial12587 (-15), retained TEXT11369/
  DATA6/BSS213. Common wildcard scan rejected; memset variant missing
  library symbol. V263 finite VFS fixture PASS both native/portable
  branches; native86 CLEAN. Pressure BRK15122/VM15360/SP13020 unchanged.
  Private cb59015c, testkit a0fb0a4, plateau0/2;299 words to14KW.
- [x] V275 simplify pending capture separator and borrow native directory
  record. Initial12580 (-7), retained TEXT11362/DATA6/BSS213; matched
  capture9 and finite VFS fixture both PASS, candidate90 native CLEAN.
  Pressure BRK15122/VM15360/SP13020 unchanged; login retries remain.
  Private2d1a4a3e, testkit3e43854, plateau1/2;292 words to14KW.
- [x] V276 peak direction: new GCC6e1326a9 rebuilds V275 exact.
  Mapped BSS reserve512/640/680 builds all keep floor13312;512/680
  independent pressure BRK14614/14445 vs15122, dynamic1302/1133
  vs1810, VM15360 unchanged. Two-pool V243 model PASS both; selected
  680 native167 CLEAN including repeated startup. Initial13293,
  TEXT11394/DATA6/BSS894; no new assembly or limit change. WAIT timeout
  on V276 and unchanged V275; candidate repeat passes, cause open.
  Private45c0c50f, testkitf23921b;109 more raw peak words to14KW.
- [x] V277 unified address-ordered reserve/BRK free list:680 reserve
  initial13265 (-28),720 initial13305, TEXT11367/DATA6/BSS933.
  V276 model both PASS, native187 CLEAN, existing observer adapted.
  BRK14445 unchanged at680,14407 at720 (-38), VM15360/SP13020 unchanged.
  Private a057c30d, testkit54063cb,71 more raw peak words to14KW.
- [x] V278 compiler option matrix, V279 split argv C comparison.
  V277 exact rebuild with GCC6e1326a9. Best global flag saves4 initial
  words; per-object minima sum17 theoretical, no mixed link. C argv
  control13367 (+62), split13427 (+122); inline24 payload cannot offset
  resident cost at fixed floor. Reject these implementations, no new
  runtime peak measurements; testkit907174a. V277 remains reference.
- [x] V280 fixed22-word headerless class rejected (+68 initial vs at
  most32 saved). V281 coalescing saves4 TEXT;730 reserve initial13311,
  TEXT11363/DATA6/BSS943. Existing model PASS, native167 CLEAN including
  serial startup; two initial WAIT failures, serial V277/V281 PASS.
  BRK14399 (-8)/VM15360/SP13020. Private17f8bf6b, testkit7af7633.
- [x] V282 parser quantum4/2/exact and trim comparisons. q4 selected:
  initial13311 unchanged, pressure BRK14395 (-4), VM15360/SP13020;
  exact732 BRK14392 but relocation model393 vs q4 382/base386.
  V242 oracle all PASS, q4 native97 and exact41 CLEAN. GCC stable.
  Private caf576ca, testkit6f63b58;59 raw words to14KW.
- [x] V283 duplicate keyword bounds and packed dash checks save10 TEXT;
  reserve740, initial13311, TEXT11353/DATA6/BSS953. Oracle/model PASS,
  native99 CLEAN; pressure BRK14380 (-15)/VM15360/SP13020. Private
  688be5f5, testkit9fe6d1d;44 raw peak words to14KW.
- [x] V284 startup pointer walk and alias word scan save5 TEXT;
  reserve745, initial13311, TEXT11348/DATA6/BSS958. Model PASS,
  native109 CLEAN; BRK14380/VM15360/SP13020 unchanged. Private
  8e91839e, testkit8dcf1d2. No measured peak gain;44 words remain.
- [x] V285 startup capture comparison, builtin branch and environment
  pointer walk save5 TEXT; reserve750, initial13311, TEXT11343/
  DATA6/BSS963. Model PASS, native109 CLEAN; BRK14372 (-8),
  VM15360/SP13020 unchanged. Private cd29fefb, testkit07476fe.
- [x] V286 shared lexer escape append, cached quote, redundant fragment
  state removal, $@ error path and parser finish save21 TEXT; reserve771,
  initial13311, TEXT11322/DATA6/BSS984. Oracle/model PASS, native121
  CLEAN; BRK14349 (-23), VM15360/SP13020 unchanged. Private9ae903f4,
  testkit24ad239.13 raw peak words remain.
- [x] V287 common lexer append and quote-mask publication save14 TEXT;
  reserve785, initial13311, TEXT11308/DATA6/BSS998. V242 oracle/model
  PASS, native121 CLEAN; both independent pressure modes BRK14334/
  VM14336/SP13020. Intermediate14KW demonstrated with two raw words
  headroom. Private3cfc6944, testkit9a54c6f. No new assembly or limits.
- [x] V288 structural census on exact V287: 11308 retained raw TEXT;
  parser/IR/control2384, variables/builtins2162, process/I/O2136,
  command prep1237, worker966, startup/interaction882, SIXBIT/heap817,
  libraries624, executor pool100. Receiver-only intervals496 words.
  Revised <=12KW gate requires2046 BRK words vs measured14334.
  Unreserved initial12526 (arithmetic, not built); reserve785 plus
  external1022 bounds the pressure heap extent by1807. Accounting
  only; no candidate or new verifier. See V288 analysis in pdp10-doc.
- [ ] Structural C research on V287 toward <=12KW: first investigate
  receiver/start-role partition feasibility with common executor and
  all worker capabilities retained; measure both images, startup/wire
  contracts and concurrent footprint. No new resident supervisor or
  production role split authorized. In parallel inspect common parser/
  IR shape and process ownership paths; avoid repeating rejected generic
  interpreters, arenas or wait wrappers. Investigate argv/source lifetime
  reductions without reevaluation or weaker admission. Savings not
  additive until built. Retune fixed785 reserve at each page crossing.
  Preserve V98 alias replacement, all bounds, stack and standard features.
  Review40-word RUN threshold, native layout/aliasing, reserve ownership,
  full profile integration (dsys_seek), intermittent WAIT/DCS and terminal
  issue. Two words of BRK margin is not a full-workload guarantee.
- [ ] Qualify full workload native peak, worker/concurrent and physical
  memory with existing Policy/observer support. V244 measures fetched
  user instructions/stable allocator returns, not every kernel transient.
  HALT parent has no DSHEND physical summary. Do not lower fixed stack
  reserve without native bound evidence.
- [x] V289 overlay/library/compiler preliminary analysis. Old V8 build
  fails stale parser adapter (undefined dsh_parse_reader_v217); loader
  370 TEXT, dispatch176, window1626. tcsh 2.11BSD historical Makefile
  six nonempty overlays examined; not frequency evidence. GCC output
  75 MOVE/ADDI pairs confirmed in raw objects; testkit13f690c.
- [ ] Repair overlay build against pull-parser API and admitted syscall
  set. Compare startup-only/reusable window, worker decode, GETOPTS,
  RUN/EXEC/PATH and interactive role lifetimes; count loader, window,
  manifest, FD use, actual I/O and max concurrent allocations. No
  fixed-window accounting trick, no live-frame eviction or new loader
  without checking existing shared DOVL02 and Policy first.
- [ ] Extract only reusable packed-data/record, heap or launch helpers
  into versioned common libraries, reuse existing libc/DAS. Keep C
  reference, stable ABI and regressions; compare net linked/peak size.
  User allows less strict ASM-conversion criteria for true libraries;
  DSH-private C-to-ASM remains deferred pending explicit approval.
- [x] V290 existing p10super analysis on V287 lexer/env/heap: one
  reported shortening; whole-object-set analysis timed out after12s,
  three early peephole reports, no completed global plan. p10super
  currently reads DOBJ and reports candidates, does not rewrite files.
- [x] V291 user approves existing Policy reuse. Correct p10super
  pair admission for preceding skips, direct target and LH relocations;
  use existing CFG/entry checks. New --peephole-only report mode.
  Regression3 admitted,7 rejected; old analyzer9 reports. Whole V287
  DOBJ report3 candidates in0.07s, not realized savings. Private
  tools c44c2f6a, testkit ba06ee4. No install or emission.
- [x] V292 DSH-only optimizer census; user excludes KCORE and requires
  verification before implementation. Exact31 objects/13 C sources.
  Narrow pure-register census154 regions/151 independent,217 zero
  forms; six ordering/zero projections and baseline all21 folds/45
  planned words, reproduced. V291 three ADDI/JRST candidates not
  flag-qualified (PDP6 AOJA special carry);76 MOVE/ADDI pairs need
  address/flag proof. Existing full per-module12/13 completed, exec
  timed out, u.c match zero saving. Testkit 255e1b8. No emission.
- [x] V293 bounded register sum: 2 of76 MOVE/ADDI pairs locally
  range-qualified; exact heap guards,78 sequence comparisons each
  AAP/SIMH PASS including arithmetic flags and intervening AC.
  Report-only p10super38b10d8d,2 positive/6 negative admissions,
  V291 regression PASS; testkit0e54c74. Need complete source/global
  entry and async contract before emission; no measured RAM gain.
  Existing p10fold cold startup cross-domain analysis2 tails/5
  projected words on baseline and all six V292 projections. No plan.
- [x] V294 experimental closed-C pre-DAS emission for two V293 sums.
  Exact31 inputs,23 direct external heap calls, negative address/addend/
  indirect/duplicate and stale-map tests PASS. Tools2d79377a, testkit
  7c6dbe2. Image11271 (-2), initial13309, reserve785, fold45 unchanged.
  Native121 CLEAN; pressure BRK14334/VM14336 unchanged. Parallel candidate
  WAIT02 and serial V287 WAIT00 timeout; serial candidate passes.
  No normal build integration, no arbitrary-entry/async contract proof.
- [x] V295 expanded ordering census including symbolic EA, halfword,
  register logic, SP/static read projections and explicit terminator
  predecessors. Widest3194 instructions/376 regions/894 region words;
  all18 projections retain21 folds/45 planned words. Positive isolated
  tail control0->3 planned words. Reproduced, testkit032490f. No
  emission or extra DSH folds; excluding stripped objects produces
  identical V294 DXR. Separate reserve787 retune using V294 emitter
  initial13311, model and native20 CLEAN, BRK14334/VM14336 unchanged.
  Unoptimized reserve-only source initial13313; no standalone commit.
- [ ] Generalize reusable source binding and emit only proven compiler
  domains. Review typed compiler/address range facts for remaining74
  MOVE/ADDI sites; avoid blanket pointer assumptions. Compare matched
  reserve retuning and native peak. Keep closed input set and fail-closed
  checks; resolve intermittent WAIT independently. No KCORE optimization.
- [ ] Implement deterministic independent ordering only after proof and
  demonstrated benefit. Prioritize actual fold-eligible branch-entry
  tails, stable topological order keyed by relocation-aware semantics;
  preserve flag/EA/memory/skip/entry/ABI dependencies and source binding.
  Check existing Policy, no generic flag-blind scheduler or KCORE work.
- [ ] Bind pair equivalence to existing V128/V210/V245 policy domains
  and tests, including flags and entry/EA conditions. V245 printer and
  isolated machine samples alone do not prove rewrite equivalence.
  Reuse DAS symbolic handling or DOBJ-guided source mapping; only
  then implement general pre-DAS rewrite. Keep p10fold after DAS.
- [ ] Inspect GCC address formation MOVE/ADDI, call/frame and register
  codegen against existing backend and target tests. In addition or
  instead, extend p10super/p10fold as reusable optimizer pipeline.
  Prefer a symbolic ASM input/output phase before DAS for local legal
  rewrites; retain DOBJ analysis and relocation-aware p10fold/DLINK
  plan after assembly. Evaluate object-analysis-guided source rewrite
  if needed; no duplicate assembler/parser without inspecting reuse.
  Prove 18-bit address and status semantics before indexed MOVEI, not
  generic36-bit add. Preserve skip-entry, labels, relocation identities,
  ABI, volatile/memory and control flow. Ask whether existing Policy
  can cover validation before implementing new verification. Fix
  compiler/assembler defects first; compare matched baseline, compiler
  only, optimizer only, combined using existing p10testkit/DSH tests.
  No manual application-specific generated-ASM patching or install.
- [ ] After demonstrated peak <=12 KW: tape boot qualification
  and execution-speed benchmarking. Keep ordinary functional
  regression and RAM/pressure tests active.
- [ ] Retain V205 plateau rule for subsequent optimization series:
  two consecutive completed attempts with <10 net initial logical
  words saved in identical GCC minimal settings trigger a change
  of research direction. Rejected/no-gain attempts count zero;
  >=10 resets counter. Intermediate rebuilds and test reruns do
  not count. V225 and V226 rejected comparisons count as zero saving:
  counter2/2 reached; switch from argv/RUN materialization to
  temporary lifetime/resource research. V227 rejected comparison
  counts as zero saving; V228 saves58 and resets counter0/2.
  V229/V230 rejected comparisons count zero, counter2/2.
  Switch to PATH/environment processing; V231 rejected comparison
  counts zero, new-direction counter1/2. V232 saves20 and resets0/2;
  V233 saves17, V234 saves32, V235 saves10 initial words, counter0/2.
  Historical idea list complete; review remaining structural budget.
  production baseline remains V214 pending integration.
  FUZIX comparison already completed at user request. Keep separate
  TEXT/DATA/BSS measurements and 12 KW peak gate.
- [ ] Reconcile the current V167 scoped-lifetime semantics and V193
  standard features with compact IR; do not install an older private
  image or retain two production executors. V195 profile gates,
  selective snapshots and V197 common IR are integrated, but not fully
  qualified. V198 flat source collection, V199 heap and V200 alias
  pairs, V201 direct builtin operands, V202 native launch encoding
  and V203 direct snapshot encoding, V204 arena reuse/native argv
  integrated. V205 structural experiments take priority over further
  local changes. V114 pre-expansion sharing still needs a side-effect-safe
  contract. Full standard, actual tape/root packaging and native pressure
  are still open.
- [ ] Use a common counted-record/argument view, variable access and
  native launch writer. Evaluate direct packed builtins, shared
  RUN/EXEC/worker packet construction, direct external substitution
  where semantics permit, and actual lifetime-based arena reuse. Use
  the proven V97/V98/V108/V114 candidates as evidence, not additive
  savings. Do not retain dead snapshots or AST copies just for reuse.
- [ ] Split worker initialization from execution, load parser and
  interactive code only where necessary. Reuse the DAS overlay loader;
  retain active images, avoid hot-loop/tape reloads, consider priority
  only when more than one evictable region exists. Measure net RAM
  including overlay windows, manifests, allocator metadata and I/O.
- [ ] Qualify the GCC minimal/tape image and runtime gates. Reuse
  existing V103/V111 high-water and native regression fixtures, including
  distinct wide arguments, nested SOURCE, full tables and concurrent
  worker lifetimes. No new verification framework is selected.


- [ ] Optimize the current integrated standard and minimal/tape shell,
  including all approved features, without raising DSH_IMAGE_LIMIT
  (036000 octal) or reducing resource/stack limits. Retain the established
  <=12 KW minimal/tape runtime and <=16 KW standard runtime gates.
  Measure real peak VM, not merely image size. The eventual 8 KW goal
  remains an optimization goal, not an additional 0.9 release gate.
- [ ] Integrate and qualify the compact regular source/overlay build,
  root/media packaging, interpreter/script worker profiles and complete
  native shell regression/pressure matrix. No new shell language
  features before this gate.
- [ ] After the phase 1 size/runtime gate, review whether the existing
  history editor already provides useful FC-style command recall and
  editing. Assess ULIMIT-style native resource-limit control with the
  existing domain and Policy interfaces. Implement only agreed missing
  functionality, without changing frozen shell semantics or adding
  compatibility commands or reducing resource limits to meet RAM gates.
- [ ] Qualify ordinary execution of a minimal valid DXR with no SIXMD
  page, descriptor or manual bundle. Test direct RUN/EXEC and DSH,
  missing/malformed metadata, no metadata-driven completion in that case,
  and normal MAN/HELP/APROPOS absence handling. Treat any coupling of
  execution to documentation as a defect, not a feature extension.

Current known blocker: regular GCC V195 minimal links within the old
16 KW initial gate but exceeds the 12 KW runtime target; GCC standard
exceeds its image gate. KCC minimal builds are excluded by V196. The DTFS MRES-only V127 link fix is
already integrated; do not reopen it without a demonstrated defect.
Recheck all measurements against the current source/toolchain.
The full previously maintained DSH checklist is preserved below in
[Detailed DSH worklist](#detailed-dsh-worklist-phase-1); it owns the
individual shell requirements. Shell editor/history/completion are
part of this phase, not deferred to the standalone editor.

## 2. Small native tools - strictly one at a time

All entries below are review/implementation/optimization/test tasks,
not claims that already-existing tools need a rewrite. Select one tool,
confirm its actual missing functionality and acceptance scope, and
complete it before starting another. Do not re-port accepted code.
The order within this phase is to be agreed tool by tool, independently
of completion of phase 1.
No new kernel APIs solely to imitate Unix.

### System, session and configuration

- [ ] **INIT** - existing; audit current contract and evidence before changing.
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
- [ ] **MOUNTALL** - existing; audit current contract and evidence before changing.
- [ ] **CONFIGCTL** - existing; audit current contract and evidence before changing.
- [ ] **HALT** - existing; audit current contract and evidence before changing.
- [ ] **PS** - existing; audit current contract and evidence before changing.
- [ ] **KILL** - existing; audit current contract and evidence before changing.
- [ ] **FREE** - existing; audit current contract and evidence before changing.
- [ ] **MEMSTAT** - existing; audit current contract and evidence before changing.
- [ ] **MODS** - existing; audit current contract and evidence before changing.
- [ ] **DEVS** - existing; audit current contract and evidence before changing.
- [ ] **DEVSTAT** - check overlap with DEVS; agree whether a separate tool is needed.
- [x] **SYSCTL** - removed exact MEMSTAT compatibility alias (20261212 V1).
- [ ] **DATE** - existing; audit current contract and evidence before changing.
- [ ] **MOUNT** - existing; audit current contract and evidence before changing.
- [ ] **UNMOUNT** - existing; audit current contract and evidence before changing.
- [ ] **MOUNTS** - existing; audit current contract and evidence before changing.
- [ ] **DF** - existing; audit current contract and evidence before changing.
- [ ] **TSFSPROBE** - existing; audit current contract and evidence before changing.
- [ ] **DTFSPROBE** - existing; audit current contract and evidence before changing.
- [ ] **LOGD** - existing; audit current contract and evidence before changing.
- [ ] **LOGDUMP** - existing; audit current contract and evidence before changing.
- [ ] **LOGDRAIN** - existing; audit current contract and evidence before changing.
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

- [ ] **LS** - existing; audit current contract and evidence before changing.
- [ ] **CP** - existing; audit current contract and evidence before changing.
- [ ] **MV** - existing; audit current contract and evidence before changing.
- [ ] **RM** - existing; audit current contract and evidence before changing.
- [ ] **MKDIR** - existing; audit current contract and evidence before changing.
- [ ] **RMDIR** - existing; audit current contract and evidence before changing.
- [ ] **PWD** - existing; audit current contract and evidence before changing.
- [ ] **STAT** - existing; audit current contract and evidence before changing.
- [ ] **TOUCH** - existing; audit current contract and evidence before changing.
- [ ] **CHMOD** - existing; audit current contract and evidence before changing.
- [ ] **CHOWN** - existing; audit current contract and evidence before changing.
- [ ] **FIND** - existing; audit current contract and evidence before changing.
- [ ] **TREE** - existing; audit current contract and evidence before changing.
- [ ] **DU** - existing; audit current contract and evidence before changing.
- [ ] **BASENAME** - existing; audit current contract and evidence before changing.
- [ ] **DIRNAME** - existing; audit current contract and evidence before changing.
- [ ] **CHECK** - existing; audit current contract and evidence before changing.
- [ ] **LN** - source integrated, guest acceptance open (V2/V3).
- [ ] **MKFIFO** - source integrated, guest acceptance open (V2/V3).
- [ ] **MKTEMP** - create unique temporary files (and directories if
  supported) under the selected temporary directory. Require atomic
  exclusive creation; no check-then-create race. Establish provider
  prerequisites and permissions before implementing the command.
- [ ] **REALPATH** - resolve native paths with the actual VFS symbolic
  link, mount and directory semantics; reuse existing path resolution
  where available and preserve access restrictions and bounded paths.
- [ ] **FLOCK** - command-level native file locking using SYS_FLOCK and
  dsys_flock. Agree shared/exclusive acquisition, waiting/refusal,
  file/FD lifetime across RUN/EXEC and cleanup on failure or termination.
  Verify actual ownership and provider semantics; do not assume Unix
  flock compatibility or introduce a second lock manager.

### Text, streams and conversion

- [x] **CAT** - V20261212-1 functional implementation and native GCC/KCC
  acceptance complete. Raw 36-bit words are the file/pipe default; terminal
  output defaults to S6REC. -R explicit raw, -6 text, -B/-E/-N/-S formatting,
  '-' stdin operand, '--' ends options. Both native binaries pass all 21
  CAT DCS/D6FS probes on the qualified V385-shell fixture; 21 host cases
  and original V1814 streaming tests pass. GCC image1764/BSS45 versus
  baseline1564/45; KCC2326/45. No line-size buffer or utility heap.
  V20261212-2 matched resource profile: 19/19 PASS, all seven copies
  byte-for-word correct, CLEAN. GCC peak logical VM3072 (unchanged),
  KCC4096; observed stack maxima135/143, heap growth0. Raw GCC3567 vs
  old12387 user instruction samples (-71.2 percent); -6 GCC14243.
  Speed proxy excludes kernel/device time. Per-utility review complete
  on this fixture; full release integration and installation remain open.
  Evidence pdp10-doc/USER/COMPACT-STREAM-UTILITIES.MD#cat-stream-implementation-and-qualification.
  V20261212-3 compact stream library supersedes V2 sizes: GCC image982
  BSS24 VM2048; KCC1319/24/3072. Native26/26 each, profile19/19 CLEAN;
  host26 command/edge cases and112 packed alignment cases. GCC user
  samples raw/6/NE3557/11566/132191; KCC3829/14900/165499.
  Evidence pdp10-doc/USER/COMPACT-STREAM-UTILITIES.MD#compact-shared-stream-implementation.
- [x] **CMP** - V20261212-2 native raw word comparison, -L/-S, independent
  short reads, borrowed stdin, two optional full-word decimal skips, exit
  status 0/1/2. Host36/36, native GCC/KCC19/19 each, matched 96KW guest
  suite44/44 CLEAN. Shared numeric parser extraction: all seven affected
  tools link identically before/after with both compilers (14/14);
  existing 23-tool host suite PASS. GCC logical VM3072 vs old2048,
  KCC4096; stack149/154, heap growth0. Equal 1320-word comparison GCC
  17478 vs old15364 user instruction samples; V1 20365, V2 reduces
  overhead. Per-utility review complete; release integration/installation
  separate. Evidence pdp10-doc/USER/COMPACT-STREAM-UTILITIES.MD#cmp-word-comparison-and-qualification.
  V20261212-3 compact stream library supersedes V2 sizes: GCC image974
  BSS25 VM2048; KCC1298/24/3072. Host38/38, native44/44 CLEAN, equal
  1320-word user samples13757/17308. No heap growth. Evidence
  pdp10-doc/USER/COMPACT-STREAM-UTILITIES.MD#compact-shared-stream-implementation.
- [ ] **HEAD** - existing; audit current contract and evidence before changing.
- [ ] **GREP** - existing; audit current contract and evidence before changing.
- [ ] **WC** - existing; audit current contract and evidence before changing.
- [ ] **TEE** - existing; audit current contract and evidence before changing.
- [ ] **TAIL** - existing; audit current contract and evidence before changing.
- [ ] **CUT** - existing; audit current contract and evidence before changing.
- [ ] **SORT** - existing; audit current contract and evidence before changing.
- [ ] **DD** - existing; audit current contract and evidence before changing.
  Correct the documented copy-loop error-status defect: the current
  source can return success on a read/write failure with COUNT omitted
  or zero. Preserve native word counts and test short I/O, EOF, failures
  and destination integrity. Consider word-based SKIP/SEEK options when
  the tool's requirements are agreed.
- [ ] **STRINGS** - existing; audit current contract and evidence before changing.
- [ ] **HEXDUMP** - existing; audit current contract and evidence before changing.
- [ ] **TR** - source integrated, guest acceptance open (V2/V3).
- [ ] **UNIQ** - source integrated, guest acceptance open (V2/V3).
- [ ] **REV** - source integrated, guest acceptance open (V2/V3).
- [ ] **OD** - source integrated, guest acceptance open (V2/V3).
- [ ] **ASCII2SIX** - source integrated, guest acceptance open (V2/V3).
- [ ] **SIX2ASCII** - source integrated, guest acceptance open (V2/V3).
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

- [ ] **ECHO** - existing; audit current contract and evidence before changing.
- [ ] **TRUE** - existing; audit current contract and evidence before changing.
- [ ] **FALSE** - existing; audit current contract and evidence before changing.
- [ ] **TEST** - existing; audit current contract and evidence before changing.
- [ ] **BRACKET** - existing; audit current contract and evidence before changing.
- [ ] **ENV** - existing; audit current contract and evidence before changing.
- [ ] **WHICH** - existing; audit current contract and evidence before changing.
- [ ] **EXPR** - existing; audit current contract and evidence before changing.
- [ ] **BC** - existing; audit current contract and evidence before changing.
- [ ] **CAL** - existing; audit current contract and evidence before changing.
- [ ] **XARGS** - existing; audit current contract and evidence before changing.
- [ ] **ARGS** - source integrated, guest acceptance open (V2/V3).
- [ ] **SLEEP** - source integrated, guest acceptance open (V2/V3).
- [ ] **YES** - source integrated, guest acceptance open (V2/V3).
- [ ] **FACTOR** - source integrated, guest acceptance open (V2/V3).
- [ ] **PRIME** - source integrated, guest acceptance open (V2/V3).
- [ ] **RAND** - source integrated, guest acceptance open (V2/V3).
- [ ] **SUM** - source integrated, guest acceptance open (V2/V3).
- [ ] **CRC** - source integrated, guest acceptance open (V2/V3).
- [ ] **ID** - source integrated, guest acceptance open (V2/V3).
- [ ] **TTY** - source integrated, guest acceptance open (V2/V3).
- [ ] **SEQ** - source integrated, guest acceptance open (V2/V3).
- [ ] **BENCH** - source integrated, guest acceptance open (V2/V3).
- [ ] **CPUSPEED** - source integrated, guest acceptance open (V2/V3).
- [ ] **DIS** - source integrated, guest acceptance open (V2/V3).
- [ ] **DXRINFO** - source integrated, guest acceptance open (V2/V3).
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

- [ ] **MAN** - existing; audit current contract and evidence before changing.
- [ ] **HELP** - existing; audit current contract and evidence before changing.
- [ ] **APROPOS** - existing; audit current contract and evidence before changing.
- [ ] **CLEAR** - existing; audit current contract and evidence before changing.
- [ ] **TTYOUT** - existing; audit current contract and evidence before changing.
- [ ] **DPYVIEW** - existing; audit current contract and evidence before changing.
- [ ] **RESET** - restore the supported terminal input/output state
  through native TTY controls. Reuse STTY/CLEAR and later TERMCAP
  primitives; do not reset another session's terminal.
- [ ] **SCRIPT** - record a terminal session using existing terminal
  and process interfaces. Agree capture, privacy, echo and cleanup
  semantics before implementation; do not record hidden credentials.

### Missing small programs and pending port candidates

- [ ] **SIXMD-CHECK** - planned; check current source before starting.
- [ ] **CSIX** - planned; check current source before starting.
- [ ] **S6TEXT** - planned; check current source before starting.
- [ ] **DXRCHECK** - planned; check current source before starting.
- [ ] **WHOAMI** - planned; check current source before starting.
- [ ] **WHO** - planned; check current source before starting.
- [ ] **CHGRP** - planned; check current source before starting.
- [ ] **UNAME** - planned; check current source before starting.
- [ ] **UPTIME** - planned; check current source before starting.
- [ ] **STTY** - planned; check current source before starting.
- [ ] **NICE** - planned; check current source before starting.
- [ ] **TIME** - planned; check current source before starting.
- [ ] **SYNC** - planned; check current source before starting.
- [ ] **FILE** - planned; check current source before starting.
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
- [ ] **SPLIT** - planned; check current source before starting.
- [ ] **COMM** - planned; check current source before starting.
- [ ] **JOIN** - planned; check current source before starting.
- [ ] **PASTE** - planned; check current source before starting.
- [ ] **READLINK** - planned; check current source before starting.
- [ ] **NM** - planned; check current source before starting.
- [ ] **SIZE** - planned; check current source before starting.
- [ ] **STRIP** - planned; check current source before starting.
- [ ] **DIFF** - planned; check current source before starting.
- [ ] **PATCH** - planned; check current source before starting.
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
  PSTAT-style resource reporting and native system limits/kernel resource queries. No separate VMSTAT or PSTAT binaries.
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
- [ ] MEMSTAT: GETCONF/PAGESIZE-style native system limits and mapping
  granularity queries; no fictitious POSIX or hardware-page values.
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
- [ ] DD: extend the existing word-copy task with agreed source and
  destination word offsets, bounded block sizes and range handling.
  Preserve the documented error-status correction and test partial I/O.
  Use explicit native units, not compulsory Unix byte-count semantics.
- [ ] DXRINFO/DXRCHECK: detailed image, segment, memory requirements and
  relocation information. Assess safe resource declaration changes only
  if a real native format/loader contract supports them (CHMEM reference);
  never patch executable sizes to bypass admission or RAM limits.

### Cross-cutting requirements retained from the former backlog

These constraints apply only to the selected tool and its necessary
shared dependencies; they are not parallel implementation tranches.

**Core userspace commands:** complete the genuinely missing
  required ECHO/BASENAME/DIRNAME/TRUE/FALSE/EXPR/CAT/CP/CMP/GREP/
  HEAD/WC/TEE/STRINGS/LS/FIND/STAT/MKDIR/RM/MV/PWD/CHMOD/XARGS/
  TAIL/DD/CHOWN/RMDIR/TOUCH variants, checking current sources
  first. Do not re-port commands already accepted by the testkit.

**Mandatory native C utilities (2026-12-09):** source integration of TR, UNIQ,
  REV, OD, ASCII2SIX, SIX2ASCII, DIS, DXRINFO, BENCH, CPUSPEED, ARGS,
  SLEEP, YES, FACTOR, PRIME, RAND, SUM and CRC from ASMUTILS into the
  normal userland is implemented. Preserve documented interfaces and native word/S6REC
  semantics, use shared bounded-memory library primitives, and qualify
  GCC/KCC builds and guest execution. Duplicate assembler
  ECHO/FALSE/MKDIR/MV/RMDIR/SORT/TOUCH/TRUE and their package entries
  have been removed; the 18 C replacements still need guest qualification. Preserve useful test coverage in daimos-testkit. No
  separate optional ASMUTILS package in the final configuration.

**Native documentation and source tools:** SIXMD-CHECK (including
  validated descriptor/bundle generation using the same parser as the
  host and existing LIBHELP), CSIX (integrate the tested v1372 encoder,
  assess reverse conversion), S6TEXT (encode/decode/check; reuse
  ASCII2SIX/SIX2ASCII and assess merging S6FILTER), DXRCHECK (full
  structural validation, share DXRINFO decoding). Use native word
  streams, not host eight-byte word containers. Keep one format grammar.

**Small Unix-derived native utilities (first implementation tranche):**
  ID, WHOAMI, TTY, SEQ, MKFIFO, LN (symbolic links only), CHGRP, WHO,
  UNAME, UPTIME, STTY, NICE, TIME, SYNC, FILE, MORE, SPLIT, COMM, JOIN,
  PASTE, NM, SIZE and READLINK. Use the existing native ABI and word
  streams; do not add POSIX compatibility infrastructure. Implement only
  interfaces supported by the current providers; no fabricated data.
  ID/TTY/SEQ/MKFIFO/LN source and manuals integrated; GCC and KCC
  DXRs and host syscall-fixture regressions pass (small-tools V2).
  V3 extends SEQ to signed 36-bit integers and negative steps; both
  compiler builds, DXR validation and host regression pass.
  Guest acceptance remains open. Implement the remaining commands
  only after checking their existing provider and security contracts.

**MonitorFS administration:** complete PS/FREE/DEVSTAT/MEMSTAT,
  clock/media diagnostics and other native admin utilities without
  reviving obsolete DAIMOSv1 SYSCTL/DEVIO interfaces.

**CAT/MAKE remaining guest acceptance:** the historical v1814 host
  CAT and native MAKE frame checks passed. Later CAT V2 already passed
  long-record guest tests; see pdp10-doc/USER/COMPACT-STREAM-UTILITIES.MD.
  Preserve current CAT coverage and qualify remaining source-matched
  MAKE option/goal/build cases in phase 5. Original v1814 evidence:
  `1e657c319ba5c580e3fdf3fcb3feb9107dcee61d:design/cat-make-dirty-consolidation-v1814.md`.

**Source maintenance:** bounded DIFF/PATCH and STRIP with shared
DOBJ/DXR decoding where applicable. CTAGS belongs with the editor
in phase 3. If DIFF/PATCH requires a larger design, discuss its
placement with the user rather than starting multiple tools.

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
  decompression, including current compressed DXR format; assess a
  COMPRESS/UNCOMPRESS interface without duplicating codecs. Legacy D6LZ
  only if a remaining supported format needs it.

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

- [ ] **Native ED/EX/VI (Elvis reference):** EDCORE shared line editor
  and discardable history implemented. V169 adds reusable packed range
  erase/replace and VI e/r/cw/dw/C/D. Library-first: reuse and optimize
  shared primitives instead of adding private copies; preserve separate
  text mutation, VI action/motion and display/policy layers for ED/EX/VI.
  V171 adds pure shared one-change checkpoint/restore and optional
  transcript undo entry; DSH bounded VI implementation complete.
  DSH-specific editor/history acceptance and RAM limits are in the
  detailed phase 1 DSH worklist. Complete shared EDCORE acceptance,
  then ED/EX and disk-backed text
  management before fullscreen VI. Include spelling, folding and optional
  syntax highlighting via abstract attributes. Target serial, Type 340/342,
  III and Knight TV; no Tektronix or URL features. See the detailed
  phase 1 DSH worklist and
  pdp10-doc/USER/EDCORE-HISTORY-20261206-V5.MD.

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

- [ ] **v1817 DAS host expression fix native acceptance:**
  standalone DAS correctly rejects differences of independent DOBJ1
  relocation bases; source-linked PDP10-testkit DAS fast checks pass
  13/13. Commits `ed2d2e5` and `aa74f42` were pushed to the authorized
  DAS HTTPS remote in v1827 using the existing DAIMOS Git credential
  helper. Publication is closed; separately verify full native DAIMOS
  guest assembly behavior against matching images.

- [ ] **v1812 native linker acceptance (host fixed):** the recovered
  unused-EXTERN and P10RUN expiry defects now pass source-linked host
  and negative-control regressions in both host implementations.
  Native file-backed DLINK compiles and links from current sources
  with a bounded three-word reference bitmap and zero BSS growth.
  Execute actual guest-native selective-archive/missing-symbol and
  RH18/LH18 tests before claiming native runtime acceptance. See
  `design/toolchain-extern-expiry-v1812.md`.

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
- [ ] P10SUPER: lower priority, only if a native advisory implementation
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
  The archived v1413 proposal for staging DAS/MAKE C-SIX sources and
  native MAKEFILEs was never guest-accepted; re-evaluate that source
  before reusing it. Honor the phase 1 DSH image-limit gate.
  See v1823 in state.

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

- [ ] MAKE: complete the V1814 source-linked native MAKE option/goal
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

- [ ] AWK
- [ ] SED - existing native implementation; audit, extend, optimize and
  test it, not a new unconditional port.
- [ ] AT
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

- [ ] **INSTALL** - existing; audit current contract and evidence before changing.
- [ ] **MKFS.DTFS** - existing; audit current contract and evidence before changing.
- [ ] **FSCK.DTFS** - existing; audit current contract and evidence before changing.
- [ ] **MOUNT.DTFS** - existing; audit current contract and evidence before changing.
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
  unified TSFS before release and the agreed final KCORE size sweep.
  Use the existing kernel-only 32K and supported full-system profiles;
  a full 32K user system remains a separate deferred size goal.
- [ ] Freeze the release feature set, installed toolchain identities,
  manuals, versioned media and release/test evidence; publish 0.9 only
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
  The earlier common-window/BLT shared-state proposal is unapproved
  historical research, not a production VM contract. Its source is
  `1e657c319ba5c580e3fdf3fcb3feb9107dcee61d:design/user-overlay-shared-text-experiments-20261012-v1.md`. Preserve the existing process isolation
  policy; no new shared-area implementation is authorized here.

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

## Detailed DSH worklist (phase 1)

The detailed DSH checklist retains its versioned historical checkpoints;
recheck them against current source.
The phase 1 schedule above governs remaining DSH tasks, not phase 2.

Authority: pdp10-doc/USER/DSH_DESIGN.MD and
DSH-TAPE-PROFILE-20261206-V7.MD. Completed evidence is in PROJECT-STATE.MD
and the versioned pdp10-doc reports; pre-consolidation detail is retained
in Git at d98cc543. Cross-project kernel gates belong to TODO.MD and kcore-todo.md;
toolchain and userspace gates belong to the roadmap above. Test fixtures
belong to daimos-testkit.

### Current checkpoint and constraints

V102 (GCC V322/V325) is the user-approved installed intermediate:
10233 initial words (includes origin, pinned1480-word parser window,
1024-word stack); normal/STRIP equal;356/356 guest probes PASS.
Ordinary PS11264. V103 legal pressure witness raw BRK12883, rounded
VM13312, SP9962; runtime gate FAIL. V104 installed versioned disk-root
snapshot, not regular source integration or release acceptance.
V108 full356/356 guest probes CLEAN; V107 PROCINFO fix corrects
post-BRK COMM/HALT. V114 private candidate: initial10180, parser
1446/1449, repeated V103 raw12208/VM12288 (PASS), distinct V111
raw12497/VM13312 (FAIL209 raw), both PS12288; focused14/14 and
native8/8 PASS. Full V114 guest suite and source integration open.
Independent runtime target <=12288 words remains; standard <=16 KW,
tape <=12 KW, eventual8 KW. No resource/stack-limit reduction.
See DSH-10KW-EVALUATOR-PARSER-20261208-V102.MD and
DSH-RUNTIME-ACCEPTANCE-20261208-V103.MD.

DSH-specific exception (V205, 2026-12-09): C first. Selected hot paths
may use handwritten ASM where measured savings justify maintenance.
The general utility-private 50 percent threshold does not apply to DSH;
no replacement fixed percentage is imposed. Require meaningful absolute
net code/RAM savings for size-driven changes and native speed at least
comparable on representative workloads. Include dispatch, helpers,
call overhead, tables, stack and heap. Prefer reusable library leaves,
a documented ABI and equivalent C reference in daimos-testkit where
practical. No blanket conversion, no duplicate linked production path.
Compiler/assembler bugs precede optimization; no workarounds.
RAM first, speed parity sufficient; compare linked TEXT/DATA/BSS,
heap, stack, actual rounded VM and whole-machine physical cost.
Preserve the frozen language, one compact executor, builtin-first
lookup, shell/script $0, all record and argument limits. No feature creep.

### P0. Correctness dependencies and release blockers

- [ ] Recheck native CAT/MAKE and KCC self-hosting image limit with the
  current source-linked shell; keep DSH_IMAGE_LIMIT=036000. Do not raise
  it to hide a compiler/folder defect. CAT/MAKE acceptance: phases 2 and 5 above.
- [ ] DSH-facing pipeline/MM/PI and DCS qualification under pressure,
  alternate roots and simultaneous CTY/DCS/GE. Kernel ownership:
  kcore-todo.md P0 and TODO.MD P3. Repair stale K01 test anchors
  v1688/v1704. V91 reproduced root-HALT fix is closed in its scope;
  use matched simulator. Test completion of input while STOPped,
  CONT, reap, FD/PID ownership, all four job slots and failed launch.
- [ ] Source-matched compiler regression gate: historical installed GCC V322 had
  an exact V99 rebind; use the current qualified compiler; full-system
  GCC minimal and supported standard-profile acceptance remain. Toolchain ownership: phases 4 and 5 and the cross-project correctness gate.
- [ ] Requalify V90 regular READ repair in standard/tape, cooked partial
  line EOF, error/pressure. Preserve S6REC shared stdin/no read-ahead,
  private buffered SOURCE, READCHAR and actual TTY mode semantics.
- [ ] Integrate V102 compact sources in the regular build with proper
  script owner, alias and counted-state types, identical state layout
  across TUs, native helpers and library ownership. One executor/IR,
  retain portable generic parser diagnostics, standard/minimal switches.
  Qualify full native GCC compact builds; KCC only for supported
  non-size-critical configurations. No dead-entry
  assembly surgery as production source policy. Verify image/overlay
  manifests, worker compatibility and canonical frame validation.

### Feature phase (2026-12-08, V115)

Historical feature-phase checkpoint, superseded by the phase 1 order
above. Preserve all approved features already integrated through V193.
The active work is optimization and acceptance; do not add new language
features. Compiler/assembler correctness remains highest priority.
Keep all limits and the 12/16 KW release gates.

- [ ] V115 dynamic PS1/PS2: implemented in regular source and private
  V114-derived minimal candidate. Single-pass parameter expansion, virtual
  prompt-only PWD, empty/escaped templates, default fallback on failure.
  Minimal +101 TEXT total, initial10278 (+98), interactive429 (+3), no
  added BSS; standard completion redraw adds one state word. Exact V114
  object controls, normal/STRIP links, 18 host prompt cases, 16/16 GCC
  disk guest probes, 126016 ordinary expansion differential, regular GCC
  minimal/standard links and host PS2 redraw PASS. Remaining acceptance:
  full native KCC, standard guest and final tape/pressure/no-reload suite.

### P1. RAM-first optimization and acceptance

After the feature phase, resolve V111 distinct-operand runtime failure
before pursuing 8 KW. V114 passes repeated V103 but distinct V111
still exceeds raw ceiling by209 and rounded VM by1024. Keep both
witnesses, 1024 reserve and all resource limits. A 9 KW initial floor
(964 further linked words) is a proposed structural target, not a
substitute for independent runtime acceptance.

- [ ] P1.4 Scoped temporary arena/lifetimes: V108 dead parser-block
  reuse cuts free428->17 at peak; retain exact observer. Qualify cache
  growth, large-to-small lines, allocation failure, full occupancy,
  nested SOURCE and retained functions. Consider releasing dead capacity
  before failed-grow fallback. V106 upper split not combined; measure
  net effect before selection. Preserve ancestor pointers and atomicity.
  V114 reuses consecutive identical ordinary non-globbing IR tokens;
  do not reintroduce expensive full value search. Reduce distinct wide
  argv payload/lifetime (288-word growth in V111) without changing
  alias/glob/SHIFT/substitution semantics.
- [ ] P1.6 RUN staging: share dead ARGV storage for wide RUN, retain
  192-word wire limit and 48-word short scratch unless measured better.
  Capture text sink cannot overlap live RUN/input data. Avoid rerunning
  substitutions or losing expansion/alias/glob ordering.
- [ ] P1.2 Actual-length lexer/argument/path records: sparse quote masks
  (fixed48 words remain), compact unused capacity, preserve all64
  character codes, empty quote marker and32 tokens. Retain raw record
  format/canonical padding and direct packed primitives.
- [ ] P1.3 Type-dependent AST extent and P1.7 common compact IR: preserve
  V102 postfix representation, 16 active/8 stored nodes, exact function
  copies, direct offsets and one worker format. Improve reservation,
  compaction and shared decode/dispatch only for net RAM benefit.
  Prior rejected size trials are in PROJECT-STATE.MD; do not repeat
  without checking the underlying implementation/idea.
- [ ] Reduce executor TEXT (4877 V114) and parser TEXT/window (1446/1449):
  shared C paths, bounded counters, common diagnostics, compact command
  state. Direct pinned parser entries and INIT-only reservation in V114;
  investigate reclaiming remaining one-shot loader/dispatch code and
  consolidating command/job/TTY/RUN execution context. Preserve detailed generic diagnostic API; private parser only
  specializes the already-null diagnostic request. Review missing
  expected-command/redirect-target/unterminated quote context without
  compulsory catalogs or tape reads. Audit portable KCC SIXBIT compare.
- [ ] P1.5 General literal/data pooling and unused-library audit: retain
  correct immutable-object provenance, address identity and bytepointer/
  local/symbol relocations across DAS/DOBJ/P10FOLD/DLINK. General
  function GC only with proven linked saving and independent tests.
  Evaluate reusable libc/help/completion primitives; rejected V101
  sink variants regressed GCC speed, not selected.
- [ ] Whole-process high-water: raw BRK/live/free heap, VM rounding,
  physical MM, stack/overlay lifetime and instruction counts. Full64
  variables,8 aliases,4 jobs, wide24 argv/RUN, max SOURCE/function
  depth, branch/glob/loop/substitution and parser/resource exhaustion,
  32K/48K/64K pressure as supported. Verify no reload and real terminal
  regressions; keep 115 frozen-language probes plus current extensions.
  Measure line/child/prompt/wakeup latency and concurrent compiler/MAKE,
  swap, TEXT eviction, reclaim/compaction; use private test observers.
  V103 is a measured counterexample, not a worst-case bound.
- [ ] Prove <=12 KW minimal/tape runtime and <=16 KW standard incl.
  editor/history; then aim for8 KW. No initial-size-only release.
- [ ] Deferred full32K user system: measure DSH/LOGIN/ordinary command
  footprint and CTY-only boot after explicit lift of SIZEOPT.MD hold.
  Keep mandatory kernel-only tests separate; compute current total RAM
  deficit plus margin, not historic arithmetic estimates.

### P2. Regular boot media and overlay lifetimes

- [ ] Integrate matching DSH DXR/DSHOVL02 pair into regular D6FS,
  DTFS/TSFS boot packaging. Keep one-shot DSHINIT, pinned DSHPARSE,
  startup classification before environment import, no RAW on failed
  mandatory load. Script workers must not reserve interactive-only
  window. Preserve startup/continuation pointers and all manifest
  checks. V104 installed snapshot is not this source integration.
- [ ] Separate interactive-only prompt/input/editor/history/completion
  and login phase without duplicating engine; test minimal profile
  editor/history/completion off, profile switching and worker startup.
- [ ] Verify exact startup-only I/O in all final profiles, ordinary
  commands, repeated nested SOURCE/functions/loops and new -C/-S/file
  workers. Use V103 observer and v34 checker. Physical hardware/tape
  motion measurement not required; actual emulator DTFS/TSFS boots
  and scripts required. No writable scratch prerequisite.

### P3. Standard-profile interactive functions

- [ ] Integrate standard editor/completion pinned overlay after measuring
  multi-object TEXT/data/relocation, history ownership and discard hook
  (no-op until initialized); no optional pages for script workers.
  Login independent of terminal input, reserve/verify BRK before env,
  normal heap above pinned code, publish only after validation.
  No reload on TAB; standard completion stack/pressure qualification.
- [x] Bounded VI feature implementation: e,r,cw/dw,C/D in shared EDCORE V169;
  V170 shared EDCORE navigation actions j/k,/ ,?,n and DSH history
  literal search/recall integrated; one scan on disk miss, existing
  !PREFIX shares lookup, draft restored, no permanent state growth.
  Host14/14, cache and input regressions PASS, GCC/KCC SIMH/AAP line
  matrix PASS; GCC96K diagnostic DCS20/20 CLEAN. Standard initial19372
  fails unchanged gate, sampled20480; full standard acceptance open.
  V171 bounded u implemented via reusable pure checkpoint/restore in
  packed library, optional key_undo, grouped insert/cw/C, completion same
  path, history replacement invalidates, no redo. 34 caller stack words,
  DATA/BSS0; SIXBIT +227 TEXT, standard initial19607 gate rejected,
  diagnostic25/25 CLEAN, sampled21504. Packed/line native matrix and
  DSH input10/10, history19/19 PASS. Full release gates remain open.
  Reuse/optimize existing library
  primitives; do not copy private text operations into DSH or ED/EX/VI.
  Shared packed range erase/replace, single erase delegates to range,
  both formats, no new state/buffer. Host/GCC/KCC native matrix PASS,
  DSH input7/7. GCC SIXBIT library+line894 TEXT vs755 V168, DATA/BSS0;
  no full standard guest/overlay/size acceptance. Future fullscreen VI
  should reuse/extract terminal-independent motion/action logic.
  No EMACS/registers/macros/marks/text objects/visual mode/terminal
  database. Standalone editor and TERMCAP tasks are in phase 3 above.
- [ ] Discardable history: multiprocess append, damaged-tail reboot,
  eviction and pressure; consider bounded list/clear/prefix recall.
  Provider-level crash-atomic S6REC append <=31 words using existing
  128-word transfer workspace, durable payload before EOF, explicit
  committed/uncommitted/unknown outcomes, no ambiguous retry/truncate.
  Inject allocation/data/FCB/commit failures and concurrent writers;
  verify reboot, seven inline extents, map/FCB writes, metadata cost.
  V1 shadow-write/redundant-generation idea not accepted protocol.
  Generic regular-file growth is staged in the current D6FS source;
  its full failure/ordinary-write qualification is separate. No DSH-only
  journal. See pdp10-doc/KERNEL/D6FS.MD for the implemented contract.
  V172 private explicit WRITE_WORDS record mode reuses D6FS ordered
  growth, 1..31 words, full span and provider/FD validation, exact count
  committed/-1 unpublished/-2 FCB outcome unknown. GCC96K guest6/6 CLEAN,
  GCC native outcome injection12/12 on SIMH/AAP; +48 resident TEXT and
  +17 D6FS MRES TEXT, no permanent data. Existing whole-block contract,
  no torn-media claim. V174 repairs KCC foldplus live incoming ABI AC
  guard; V175 complete hosted phase gate, 48 matrix cells and KINIT/KCORE
  links PASS on V174. Additional direct optimizer tests expose SP,
  live VREG, nonadjacent swap and operand dependency errors. V177 uses
  common allocator-range/liveness/adjacency/dependency guards; 224/224
  direct controls, V173 4/4, V172 provider outcomes 48/48, 48 native
  matrix cells and V66X 130/130 PASS. V178 independent clean build,
  complete hosted phase gate, old/new matrix 48/48 each, 24 exact linked
  images and equal AAP step totals. KINIT/KCORE and regular minimal DSH
  exact to installed old KCC. V172 private KCC96K guest6/6 PASS CLEAN
  with explicit compact DSH fixture and GCC witness. Working host KCC
  V178 installed; native bootstrap unchanged. V179 KCC-native contract
  and two-process writer guest7/7 CLEAN, 64 records/1984 words exact.
  V182 seven CPU HALT cut/clone-repair/reboot cycles CLEAN (zero block,
  map, summary, stage, first/last payload, FCB). Original EOF124 before
  publish, new EOF155 after publish; original disks preserved. V183
  seven-extents rejection/within-capacity/contiguous extension PASS,
  exact927 words, final seven extents/last length2. V184 applies exact
  V172 patch; all342 compared kernel/boot/libc sources match qualified
  snapshot. Source integration only; not torn-media immunity or full
  regular system release. V185 uses one SYS_WRITE_RECORD_APPEND per
  S6REC, validates the initial file via the append descriptor, never
  retries unknown outcomes, preserves valid prefix and RAM recall.
  Existing 16-entry/512-word cache and no permanent data increase.
  Host outcome/eviction tests and VI19/19 PASS, GCC heap-pressure
  SIMH/AAP PASS. GCC/KCC diagnostic29/29 each, identical 558-word
  history. V186 damaged suffix exact over two boots each6/6 CLEAN.
  V187 two CTY/DCS sessions, eight concurrent rounds each compiler,
  16 appended commands exact and old prefix intact; reboot recall PASS.
  Three-session CTY/DCS/GE first-command stall reproduced with old DSH;
  root cause and full pressure/release acceptance open. Source adopted,
  no install. Standard size still exceeds gate. No list/clear extension.
- [ ] Run source-matched editor/history/LOGIN and CTY/DCS/GE/DPY checks.
- [ ] Approved standard semantic completion (V144 follow-up):
  V188: all110 native/optional/external SIXMD pages normalized; strict
  source validator installed, 32 controls and native libhelp4/4 PASS,
  exact standard boot80 pages/3295 records/103 commands. Nine explicit
  classes and canonical optional/repeated operands. Ordinary OPTIONS or
  OPERANDS means unsupported semantic V1 grammar: decline descriptor,
  not infer. HELP renders both. Source preparation complete, no runtime
  descriptor generation/consumption yet. Existing HEAD count0 and DD
  unlimited failure-return defects recorded separately in PROJECT-STATE.
  V189 experimental generator/decoder source integrated, 92/110 pages,
  171 words; 18 declined. Source oracle and host/native controls pass
  with private GCC V190 correction, installed GCC v429 local-array DSE
  defect blocks qualification. See PROJECT-STATE and GCC TODO. No runtime
  link, package or ABI freeze at V189. V191 compiler fix now qualified,
  committed and installed (see PROJECT-STATE). V192 user-approved
  basename lookup; tolerate stale valid hints, no executable binding.
  Single name-indexed bundle64 entries/442 words, bounded binary-search
  reader, 83 keys and I/O/structural fault controls GCC/KCC x SIMH/AAP
  PASS. Host checker installed; explicit Make target works. No DSH link
  or root packaging yet at V192. V193 consumer linked and tested:
  policy bits from SIXMD ONCE/ANYWHERE headings (descriptor version2),
  context/option/operand/quote/escape/redirect and FD host controls;
  native descriptor/bundle/HELP12/12, actual GCC/KCC shell27/27 each
  on 96K disk kernel, CLEAN. Standard disk bundle packaging exact,
  minimal metadata excluded. Initial GCC21138, sampled VM22528/27648,
  BSS unchanged. No release; actual high-water/latency/pressure, worker
  exclusion and tape/overlay qualification remain open. No new language
  features planned before RAM-first optimization.
  SIXMD remains the authoritative source for documented semantic
  command-interface metadata, not a requirement for an executable. Extend
  the build-time validator/generator to derive compact versioned option
  and operand descriptors from anchored manual headings. Audit current
  manuals for explicit classes, optional/repeated operands and option
  values; do not infer classes from prose. Reuse descriptors with HELP
  and common option parsing where appropriate, without requiring metadata
  for ordinary command execution.
  DSH uses the command basename, then reads only its descriptor on
  demand. No executable freshness verification; installation maintains
  metadata. Completion never validates or executes the command. Complete valid options, required option values, positional
  operands and repeated operands. FILE,DIR,PATH,COMMAND,USER,DEVICE,
  PROCESS,NUMBER,STRING only; NUMBER/STRING have no name completion.
  PROCESS uses visible native process identifiers; no separate shell-job
  or variable completion in this feature. Use existing candidate/path
  streaming and lookup rules, no full resident index or candidate list,
  no helper process, no runtime SIXMD parse, no command-specific executable
  completion hooks. Missing, malformed or unsupported metadata
  disables metadata-driven completion; ordinary independent command/path
  completion and execution remain available. Structurally valid stale
  metadata is advisory and tolerated. Prefer 4-bit class codes;
  freeze the actual descriptor layout only after measuring consumers.
  Standard interactive profile only; minimal/tape and script workers
  carry no semantic-completion code/data. No code reload on TAB (metadata
  reads allowed). Test quote/escape and operator context, options and
  operands, ambiguity, failures and FD cleanup, GCC/KCC native execution,
  stack/RAM and TAB latency. Preserve 12/16KW release goals; the V193
  integration is now subject to phase 1 optimization and acceptance.

### Approved language extensions - implementation checkpoints and open acceptance

- [ ] V117-V122 native EXEC: implemented in regular/compact source.
  V2 close-on-commit mask, shared RUN packing, V1 compatible. V119 traced
  the inherited VM_NONE executive-continuation deadlock; V120 retains the
  transaction hold and protects the replacement startup vector across
  provider sleep. Forced 256K V1/V2 plain and block-compressed replacements
  PASS; 18 selector cases + 2 mutants, V121 real dispatcher/close-loop
  boundary test including sleep clobber and refusal + unsafe mutant PASS.
  Kernel object TEXT delta +46 versus pre-V117, unchanged BSS.
  V122 reserves private FDs >=3, preserves originally closed stdio, retains
  saved FILE on refused restore and aborts evaluation, no extra BSS. All
  eight stdio patterns + inherited FD7 native PASS; compact initial10788
  (+122), executor5378. V120 kernel96K V122 guest18/18 EXEC and7/7 FD CLEAN.
  V125 RUN omits absent standard mappings using one presence snapshot;
  compact initial10838 (+50), executor5428, unchanged BSS. All 16 actual
  RUN child cases (8 stdio patterns with/without stdout redirection, inherited
  FD7 and live script reader) PASS, EXEC18/18 and FD7/7 CLEAN. Shared
  history/completion ownership and host close-refusal tests PASS. Regular
  GCC/KCC standard links PASS; history-on GCC initial14330, live test
  blocked at DCS LOGIN before shell start (no history acceptance).
  Remaining real provider-failure/terminal shutdown acceptance, native
  history retry, full native compact KCC/tape/pressure and final
  regular integration.
- [x] P0 V123/V124/V126 host DLINK MRES-only output and DATA extent guard.
  V124 qualified and installed; V126 closes a reproduced 18-bit package
  DATA-length overflow, twelve boundary cases PASS. Both rebinds preserve
  all 2700 image/map pairs and 612 dependency links, 378 DXR cases including
  72 rejects, 126 independent MRES-only and 126 paired cases, 9 negatives.
  V126 installed atomically, V338/V124 backups retained. Three package
  build rules migrated; normal GCC96K build works. Tape diagnostics read
  actual MRES1 package plus two-bit map; reader129/18 mutants PASS. Legacy
  fixed-address physical trace replays require original matching fixtures.
  KCC changed concurrently during second link audit; exact historical
  object/log anchors retained, no new KCC qualification inferred.
- [ ] V116 COMMAND/WHENCE implemented: prefix bypasses target alias/function,
  retains builtin-first resolution; WHENCE/COMMAND -V report alias, builtin,
  function or first existing path without RUN. No DXR admission claim from
  STAT alone. Supports --, nested prefixes and external pipeline stages.
  Private V115-derived executor4877->5086 TEXT, initial10487 (+209),
  normal/STRIP verified and four hashes replayed. Real GCC compact and
  regular KCC monolithic96K disk21/21 each CLEAN; 30 host name cases and
  packed RUN suite pass. Remaining full native compact KCC/standard/tape/
  pressure and regular integration acceptance.
- [ ] V127 bounded GETOPTS: common libc/s6_getopt-v1.c/.h scanner,
  also included as a separate libc archive member. Borrowed SIXBIT views,
  zero heap/globals, groups, required arguments, --, unknown/missing errors.
  DSH adapter owns OPTIND/OPTARG/name publication and one offset word;
  successful user assignment/unset of OPTIND resets cursor. Native GCC/KCC
  SIMH/AAP scanner23/23, host23/23, compact GCC96K guest24/24 CLEAN,
  builtin34, regular GCC/KCC links and independent libc archive build PASS.
  Exact V125 control: scanner198 TEXT, executor5428->5762, BSS+1,
  initial10838->11412 (+574); rounded initial12288, sampled PS13312.
  Regular monolithic GCC13302/KCC16954; KCC exceeds the 16K target.
  Full profile/tape/pressure and compact KCC acceptance pending. Static
  library reuse is not a shared-runtime or RAM reduction. No installation.
  On resource failure returns2; multiple variable publications are not
  atomic. Later generated utility descriptors can use same scanner.
- [ ] V128 extended parameter expansion implemented with existing SIXBIT
  bracket syntax $[NAME:-WORD], :=, :+, :?. Lazy operands share the packed
  expansion engine and its quote masks, four bracket levels, 64-char word
  limit unchanged. := preserves export and resets OPTIND cursor; :? fails
  the command with status2, not the entire shell. Prompts retain read-only
  V115 syntax. Compact repeated-token sharing excludes bracket expansion
  to preserve assignment order. Exact V127 controls env336->716 TEXT,
  executor5762->5795 TEXT, no DATA/BSS increase, initial11412->11825 (+413).
  Real GCC96K guest24/24 CLEAN, host25/25, six legacy host suites including
  126016 ordinary expansion comparisons and18 prompt checks PASS. Regular
  GCC/KCC minimal links PASS, initial13648/17326; KCC still above16K.
  Full native profile/tape/pressure and nested stack high-water open.
  Already completed assignments are not rolled back after later failure.
  No install. Next native events/traps, bounded locals, BREAK/CONTINUE.
- [ ] V129 BREAK/CONTINUE implemented in regular/compact executor, optional
  positive level bounded by active loop depth. FOR/WHILE/UNTIL share normal
  control-flow unwinding; LIST/IF/AND/OR/NOT respect pending control. Correct
  existing RETURN/EXIT handling in loop condition. Function/SOURCE isolate
  caller loop depth; invalid level/outside loop returns2. Two BSS words,
  executor5795->5892 TEXT; initial11825->11924 (+99), rounded12288 unchanged.
  Exact V128 control, both overlay pairs verified; compact, regular GCC,
  regular KCC each26/26 native guest probes CLEAN on GCC96K kernel, builtin
  classification38/38. Regular initial13734/17428, PS samples15360/19456;
  compact PS13312. Full pressure/profile/tape and compact KCC remain open.
- [ ] Native EXIT/INT/TERM/HUP traps using native events, no shell-local
  async system. Kernel prerequisite V130/V131 implemented: owner-only
  PROCCTL EVENTMASK055, mask0..7/query010 in CRED bits32..34, zero added
  process words. GETEVENTS drains caught and nonfatal only. Default and
  mandatory fatal delivery preserved; accepted fatal wakes job-stopped
  private continuations without discarding MM stops/active provider I/O.
  WAIT/PIPE/TTY/SLEEP interruption; undispatched FS lease refusal; RUN
  default, failed EXEC retains mask, successful EXEC resets mask and
  tests pending default-fatal events before entering replacement. GCC/KCC
  kernel96K DCS7/7 each CLEAN, actual Ctrl-C, forced HUP session test PASS.
  Exact assembly object sizes +122 TEXT, DATA/BSS unchanged (not final
  folded-link delta). Full swap/physical provider acceptance remains open;
  legacy extracted regressions need preexisting fixture dependency repairs.
  V132/V133 DSH adapter implemented: TRAP EVENT FUNCTION / TRAP EVENT -,
  stable function slots, three BSS words, deferred safe-boundary dispatch,
  native RAW+SIGNALS for caught INT, interrupted WAIT retains live job,
  READ preserves target, EXIT once on normal finalization. V132 20/20,
  V133 24/24 real GCC96K guest probes CLEAN. Initial11924->12317 (+393),
  sampled PS14336. Negative EVENTMASK argument check added to kernel.
  Recursive event/substitution interruption and full pressure/tape/KCC
  acceptance remain open. No install or runtime reload.
- [ ] V134/V135 bounded LOCAL NAME [VALUE]: four locals per function,
  empty default, initially unexported, dynamic scope including SOURCE,
  duplicate declaration in frame/outside function/fifth local status2.
  Original descriptor and payload retained; two spare descriptor bits
  mark reserved local and hidden-on-UNSET, excluded from get/list/export.
  Allocation-free LIFO restoration of original value/export/OPTIND cursor.
  13-word frame plus saved frame pointer on native stack; one BSS pointer.
  V135 also preserves last file/SOURCE status at EOF (previous empty
  finalization reset it to0). Exact V133->V134->V135 controls, compact
  initial12317->12620->12621; exec6254->6544 TEXT, var261->274 TEXT,
  BSS+1. Eight native full-table/forced-failure combinations PASS;
  V135 GCC96K DCS37/37 CLEAN; regular GCC/KCC minimal links PASS
  initial14437/18249. Sampled PS14336, not high water. Full native stack
  pressure/profile/tape/compact KCC qualification open. No install.
- [ ] V136 READ NAME [NAME ...] implemented, up to 23 destinations and
  existing 64-char input limit; one name retains the entire line, multiple
  names split on SIXBIT space with trimmed remainder in final name.
  Validate all names before consuming; missing fields empty, no assignment
  on empty EOF/invalid record/overflow/interruption. Nonempty TTY ^D
  assigns partial line and returns1. Drain overlong TTY line. Stores are
  left-to-right; earlier successful stores survive allocation failure.
  Shared stdin S6REC/no read-ahead unchanged; private SOURCE unchanged.
  Kernel READCHAR now retains one-shot empty READY EOF after final byte
  of partial ^D, no extra per-TTY storage. Exact V135 control; exec6544->6714,
  compact initial12621->12791 (+170), no DATA/BSS increase. GCC96K guest
  37/37 READ +24/24 trap regression CLEAN, actual raw/cooked ^D, multi-name
  caught TERM preserves targets; host22/22 and packed-reader regression
  2896 cases each in full and packed-only. Regular GCC/KCC minimal links
  PASS initial14609/18433. Sampled PS14336, no high-water proof. Full
  standard/tape/compact KCC/pressure qualification open; no install.
- [ ] V137-V145 ordered FD redirection: 2>, 2>>, 2>&1, 1>&2, at most
  three operations in source order. V144 shared-cursor patch integrated
  into five regular source files in V145, byte-identical tested source.
  Ordinary DUP/DUP2/RUN retain independent offsets unless explicitly
  promoted via SYS_DUP2_SHARE_CURSOR; same two-word FILE descriptor,
  three-word dynamic cursor, one MM extent, no permanent DATA/BSS.
  DSH promotes file redirections and explicit duplication sources.
  Integrated FILE baseline +29 cases each GCC/KCC x SIMH/AAP PASS;
  K02 v1722 actual commit/drop extraction and both mutants PASS.
  Fresh integrated GCC96K build; real MM/D6FS7/7 (160 reuse cycles),
  compact DSH31/31 CLEAN. Compact initial14531, sampled PS16384;
  FILE +142 TEXT. Native feature implemented; full regular DSH runtime,
  KCC kernel, pressure/STOP/CONT/physical refusal and release acceptance
  remain open. Other historical extraction fixtures not all requalified.
  No install or commit.
- [ ] V138 limited history substitution implemented when history enabled:
  whole primary-prompt line !!, !1..16 by recency, !PREFIX; one pass,
  prints and saves expanded line; no script or PS2 expansion. History-only
  GCC override with minimal harness12/12 CLEAN; all-profile qualification open.
- [ ] V139 bounded literal here-doc implemented: one per physical command
  line, last << DELIM, max8 S6REC words including headers (42 chars in a
  single line), prefill one native pipe, no additional writer or persistent
  state. Reject overflow, drain through delimiter. Compact GCC96K17/17 CLEAN.
  V147/V148 regular background group now uses the same validated postfix
  0137 wire as compact, preserving literal here bodies and export-only
  group state. Active subtree materialization preserves SOURCE budget.
  Both receivers drain the promised body on allocation refusal; host
  8/8 each. GCC96K regular diagnostic and compact 32/32 each CLEAN.
  V149 integrates explicit SYS_WRITE_PIPE_NOEVENT for control writes:
  broken reader returns -1, ordinary PIPE still fatal. Kernel +12 TEXT,
  compact +1 TEXT; no DATA/BSS/descriptor growth. Native7/7 CLEAN,
  compact regression32/32 CLEAN, V150 immediate receiver-death injection
  11/11 CLEAN; both exact host transport suites10/10. Regular V149 gate
  rejects16713 initial; regular diagnostic32/32 CLEAN with background
  SOURCE output redirected and checked after WAIT (first fixture suffered
  TTY output/input interleaving). General indirect descendant cancellation,
  full profile/KCC/pressure and terminal interleaving remain open.
- [ ] V140 builtins/functions in pipelines implemented with isolated native
  RUN snapshot (no extra control pipe or kernel ABI), includes visible vars,
  export, aliases, functions, positional view, status/option cursor. Counted
  full-word chunks, total existing 192-word RUN bound, reject oversize before
  launch. Worker ordinary child commands inherit process group, no inherited
  jobs/traps/locals restoration. V146 nested foreground stages inherit
  worker group, exact PID WAIT and direct child cancellation, 18/18 and
  12/12 native CLEAN plus 4 host cases. Background inside pipeline worker
  remains refused. V151 private connected-subtree TERM prototype:
  two-pass bounded parent walks, mandatory deferred TERM, native GCC96K
  7/7 CLEAN twice (stopped/catching leaf, sibling isolation, invalid root,
  atomic cross-domain refusal). +101 TEXT, no permanent state growth.
  V152 private replacement: explicit inherited SYS_RUN_SCOPED bit in
  CRED, defer EXIT until all direct children fully finalize (transitive),
  retain scoped parent for zombies, mandatory deferred TERM, old INIT
  adoption unchanged. Late RUN publication fatal gate before FD refs.
  Native GCC96K7/7 twice CLEAN including EXEC and unmarked adoption;
  SIMH/AAP actual RUN publication5/5 each and two detected mutants.
  +91 TEXT total, zero per-process/static words. Not integrated: need
  mandatory scoped-root cancellation, DSH background lifetime policy,
  scope permission review and real suspended RUN/pressure qualification.
  V153 private mandatory direct scoped-root cancel implemented (+43 TEXT),
  native7/7 twice CLEAN, explicit lifetime survives domain change while
  normal TERM remains denied. V154 private scoped stage/group DSH exact
  PID cleanup, normal compact45/45 + group12/12 CLEAN. V155 private local
  background supervisors inherit outer pgrp, atomic complete shell-state
  snapshot + validated postfix body, WAIT/JOBS/%slot, normal worker exit
  cancels unwaited jobs, FG/BG inside worker return126. Compact and regular
  native20/20 and22/22 each CLEAN, initial14734/16854; +134 kernel TEXT
  vs V149, no extra permanent state. 8-file integration patch checked,
  not applied. V156 refusal cleanup WAITs all accepted then refused
  exact PIDs, host8/8 PASS, +18 TEXT, initial14752; KCC96K kernel scope
  witness7/7 CLEAN with GCC compact fixture. V156 jobs22/22 CLEAN once,
  but unexpected ROOT HALT004370 reproduced in reduced V157 two-job
  probe; history proves DSK read PI5 CONI001105004020 (DRL), request
  event-1, return-5, D6FS block read failure. V158 reproduces on V155
  and V156; actual DRM PI2 DONE/wakeup delays DCT PI3 691 units. V160
  driver-only fix integrated: PDP6 DRM PI4 shared chain, active+PIA guard,
  +6 DRM TEXT, KCORE unchanged, native DMA/guard/AC/watchdog PASS;
  V155/V156 each18/18 CLEAN (24 pairs, no DRL); unguarded mutant fails.
  V159 unguarded intermediate timeout after four successful pairs open;
  independent live kernel/KCC/KA10 regression remains. Root fail-stop
  unchanged. V155 full jobs control22/22 CLEAN. Review pipeline scope/cross-domain policy,
  real late RUN, STOP/CONT, swap, physical close/MM refusal, pressure,
  full KCC DSH and release qualification still open. V156 private patch
  git apply --check PASS. V166 fresh GCC/KCC96K snapshot with V160 fix:
  actual MonitorFS SWAP state before normal EXIT and mandatory cancel,
  both7/7 CLEAN, descendant slots/pipe EOF/FILE and process counts,
  sibling isolation, EXEC, caught TERM, stopped leaf; actual parent BRK
  growth6144 normal,16384/18432 forced, three SWAP observations each.
  V167 exact eight-file V156 patch integrated, byte-identical to snapshot.
  Physical backstore/MM refusal and exact extent audit, actual late RUN,
  full profile/KCC DSH and release qualification remain open.
  Compact native GCC96K16/16 CLEAN, V138+V139 regressions34/34 CLEAN;
  V141 fixes compact alias pair serialization; final native bounds39/39
  CLEAN (aliases, nested functions, oversized snapshot and partial launch
  cleanup). Compact initial14530, sampled PS16384. V140 regular GCC size gate fails17016,
  KCC links above limit; regular functional and pressure/job-control tests
  remain open. No install. Planned language implementation complete in
  regular sources V167: worker-local background jobs and scoped cleanup;
  shared regular-file offsets V145; here group V148. Interactive editor,
  history and semantic completion next; full release gates unchanged.
  No optimization begun.
  Advanced job refs %+/%-, full LOCAL/TYPESET, exported functions, advanced
  globs, nested substitution and full CSH/KSH are still non-goals.

### Release gate

- [ ] Reconfirm current probe inventory and actual source-linked
  CAT/MAKE, CTY/DCS/GE dependencies; do not publish stale counts.
- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD;
  complete current-source host/guest/pressure/profile/tape and clean
  shutdown evidence. Intermediate checkpoint is not final acceptance.
