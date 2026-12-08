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

## P1. RAM-first optimization and acceptance

Immediate priority: resolve V103 runtime failure before pursuing 8 KW.
595 raw words must be saved in the exact witness, not a sufficient
worst-case bound. Keep the 1024-word reserve and all resource limits.

- [ ] P1.4 Scoped temporary arena/lifetimes: instrument exact heap live
  and free extents, allocator holes, persistent variables/aliases,
  command/ARGV and SOURCE/AST lifetimes. Reuse temporary storage and
  trim safely; preserve ancestor pointers, failure atomicity and
  allocation refusal. Reproduce V103 with native GCC/KCC and real guest.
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
- [ ] Reduce executor TEXT (4821 V102) and parser TEXT/window (1477/1480):
  shared C paths, bounded counters, common diagnostics, compact command
  state. Preserve detailed generic diagnostic API; private parser only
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
- [ ] Bounded VI subset e,r,cw/dw,C/D,history j/k, /,?,n and small undo;
  share EDCORE with ED/EX. No EMACS/registers/macros/marks/text objects/
  visual mode/terminal database. Shared EDCORE tasks in TODO.MD P5.
- [ ] Discardable history: multiprocess append, damaged-tail reboot,
  eviction and pressure; consider bounded list/clear/prefix recall.
  Provider-level crash-atomic S6REC append <=31 words using existing
  128-word transfer workspace, durable payload before EOF, explicit
  committed/uncommitted/unknown outcomes, no ambiguous retry/truncate.
  Inject allocation/data/FCB/commit failures and concurrent writers;
  verify reboot, seven inline extents, map/FCB writes, metadata cost.
  V1 shadow-write/redundant-generation idea not accepted protocol.
  Generic D6FS ordered-growth repair separate; no DSH-only journal.
- [ ] Run source-matched editor/history/LOGIN and CTY/DCS/GE/DPY checks.
- [ ] Deferred standard semantic completion: validated generated SIXMD
  option/operand metadata with stale/missing fallback, no manual parse
  on TAB. FILE,DIR,PATH,COMMAND,USER,DEVICE,PROCESS,NUMBER,STRING only;
  command completion follows actual lookup; variable/job deferred.
  Freeze metadata only with measured consumers; tape has none.

## Deferred language proposals (explicit approval required)

- EXEC, COMMAND/WHENCE, bounded GETOPTS, ${VAR}/:-/:=/:+/:?;
  native EXIT/INT/TERM/HUP traps, bounded local variables, BREAK/CONTINUE,
  multiple READ variables and EOF semantics.
- FD redirection 2>,2>>,2>&1,1>&2 and bounded here-documents; limited
  history substitution if justified. No full CSH/KSH language.
- Pipeline functions/builtins only with measured isolated worker state;
  retain external-only stages now. Advanced job refs %+/%-, LOCAL/
  TYPESET, exported functions, advanced globs and nested substitution
  not requirements. Traps use native events, no shell-local async system.

## Release gate

- [ ] Reconfirm current probe inventory and actual source-linked
  CAT/MAKE, CTY/DCS/GE dependencies; do not publish stale counts.
- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD;
  complete current-source host/guest/pressure/profile/tape and clean
  shutdown evidence. Intermediate checkpoint is not final acceptance.
