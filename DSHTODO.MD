# DSH TODO - open work only (2026-12-08, V104)

Authority: pdp10-doc/USER/DSH_DESIGN.MD and
DSH-TAPE-PROFILE-20261206-V7.MD. Completed evidence is in PROJECT-STATE.MD
and the versioned pdp10-doc reports; pre-consolidation detail is retained
in Git at d98cc543. Cross-project gates belong to TODO.MD and
kcore-todo.md; test fixtures belong to daimos-testkit.

## Current checkpoint and constraints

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

C first: new handwritten ASM only when >=50 percent savings in affected
code versus optimized equivalent C including helpers, positive net
linked saving, and semantic/speed qualification. Reuse existing native
helpers. Compiler/assembler bugs precede optimization; no workarounds.
RAM first, speed parity sufficient; compare linked TEXT/DATA/BSS,
heap, stack, actual rounded VM and whole-machine physical cost.
Preserve the frozen language, one compact executor, builtin-first
lookup, shell/script $0, all record and argument limits. No feature creep.

## P0. Correctness dependencies and release blockers

- [ ] Recheck native CAT/MAKE and KCC self-hosting image limit with the
  current source-linked shell; keep DSH_IMAGE_LIMIT=036000. Do not raise
  it to hide a compiler/folder defect. CAT/MAKE acceptance: TODO.MD P0/P5.
- [ ] DSH-facing pipeline/MM/PI and DCS qualification under pressure,
  alternate roots and simultaneous CTY/DCS/GE. Kernel ownership:
  kcore-todo.md P0 and TODO.MD P3. Repair stale K01 test anchors
  v1688/v1704. V91 reproduced root-HALT fix is closed in its scope;
  use matched simulator. Test completion of input while STOPped,
  CONT, reap, FD/PID ownership, all four job slots and failed launch.
- [ ] Source-matched compiler regression gate: installed GCC V322 is
  current, exact V99 rebind proved; full-system and native compact KCC
  acceptance remain. Toolchain ownership: TODO.MD P0/P5.
- [ ] Requalify V90 regular READ repair in standard/tape, cooked partial
  line EOF, error/pressure. Preserve S6REC shared stdin/no read-ahead,
  private buffered SOURCE, READCHAR and actual TTY mode semantics.
- [ ] Integrate V102 compact sources in the regular build with proper
  script owner, alias and counted-state types, identical state layout
  across TUs, native helpers and library ownership. One executor/IR,
  retain portable generic parser diagnostics, standard/minimal switches.
  Qualify both full native GCC and KCC compact builds; no dead-entry
  assembly surgery as production source policy. Verify image/overlay
  manifests, worker compatibility and canonical frame validation.

## Feature phase (2026-12-08, V115)

Implement the approved pending features before the next size-optimization
phase. Compiler/assembler correctness remains P0. Keep existing limits and
measure each feature against the preceding source-matched baseline. The 12/16
KW release gates remain; intermediate feature builds may exceed them.
Semantic SIXMD completion is now approved for the standard profile and
part of this feature phase, before the next size-optimization phase.

- [ ] V115 dynamic PS1/PS2: implemented in regular source and private
  V114-derived minimal candidate. Single-pass parameter expansion, virtual
  prompt-only PWD, empty/escaped templates, default fallback on failure.
  Minimal +101 TEXT total, initial10278 (+98), interactive429 (+3), no
  added BSS; standard completion redraw adds one state word. Exact V114
  object controls, normal/STRIP links, 18 host prompt cases, 16/16 GCC
  disk guest probes, 126016 ordinary expansion differential, regular GCC
  minimal/standard links and host PS2 redraw PASS. Remaining acceptance:
  full native KCC, standard guest and final tape/pressure/no-reload suite.

## P1. RAM-first optimization and acceptance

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

## P2. Regular boot media and overlay lifetimes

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

## P3. Standard-profile interactive functions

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
  database. Shared EDCORE tasks in TODO.MD P5.
- [ ] Discardable history: multiprocess append, damaged-tail reboot,
  eviction and pressure; consider bounded list/clear/prefix recall.
  Provider-level crash-atomic S6REC append <=31 words using existing
  128-word transfer workspace, durable payload before EOF, explicit
  committed/uncommitted/unknown outcomes, no ambiguous retry/truncate.
  Inject allocation/data/FCB/commit failures and concurrent writers;
  verify reboot, seven inline extents, map/FCB writes, metadata cost.
  V1 shadow-write/redundant-generation idea not accepted protocol.
  Generic D6FS ordered-growth repair separate; no DSH-only journal.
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
  SIXMD remains the sole authoritative command-interface source. Extend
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
  falls back safely to existing completion. Structurally valid stale
  metadata is advisory and tolerated. Prefer 4-bit class codes;
  freeze the actual descriptor layout only after measuring consumers.
  Standard interactive profile only; minimal/tape and script workers
  carry no semantic-completion code/data. No code reload on TAB (metadata
  reads allowed). Test quote/escape and operator context, options and
  operands, ambiguity, failures and FD cleanup, GCC/KCC native execution,
  stack/RAM and TAB latency. Preserve 12/16KW release goals; integrate
  before the next size-optimization phase.

## Approved language extensions (feature phase; not yet implemented)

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

## Release gate

- [ ] Reconfirm current probe inventory and actual source-linked
  CAT/MAKE, CTY/DCS/GE dependencies; do not publish stale counts.
- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD;
  complete current-source host/guest/pressure/profile/tape and clean
  shutdown evidence. Intermediate checkpoint is not final acceptance.
