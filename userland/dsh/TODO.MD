# DSH TODO - open work only (2026-12-07)

Authority: pdp10-doc/USER/DSH_DESIGN.MD and the tape-profile contract
DSH-TAPE-PROFILE-20261206-V7.MD. Completed implementation evidence belongs
in PROJECT-STATE.MD and pdp10-doc, not in this checklist. Earlier versions
of this list are retained in Git history. Do not lower existing limits,
add workarounds for compiler defects, or introduce a second shell language.

## P0. Correctness and acceptance blockers

- [ ] Diagnose the reproducible pipeline root-I/O HALT 004545 on the
  older 96K diagnostic kernel, including the monolithic control. Preserve
  failing media and traces; classify kernel, device model and toolchain
  causes before changing code. Independently resolve full-GCC boot failure.
  V23 rejects empty launch-only argv; verify PID publication invariant
  and malformed-input rejection (host maybe-uninitialized warning remains).
- [ ] Qualify a source-matched GCC toolchain (installed aggregate-copy
  regression is known; private v236 passed). Compiler/assembler defects
  take priority over size optimization; no source-level bypasses.
- [ ] Rerun all 115 frozen-language target probes on the current DSH,
  both profiles as applicable. Include direct lexer/parser, compound
  status/deep nesting, CASE/glob native order and limits, variable/export
  capacity, positionals, SOURCE, function exhaustion/recursion/RETURN,
  substitution, redirection, RUN V2 argument/environment bounds, pipeline
  partial-launch cleanup and eight stages, login profile order and
  missing/failed profiles. The October 115/115 result is historical.
- [ ] Complete current job-control acceptance: four jobs, stable slots,
  most-recent default FG/BG, stopped-job raw/cooked TTY save/restore,
  foreground process-group handoff, multi-stage stop/continue, WAIT/BG
  re-stop, background groups and parent-state isolation, Ctrl-C/Ctrl-Z.
  Preserve existing state-changing builtin/function pipeline restrictions.
- [ ] Verify and reconcile documented versus implemented lookup order
  and function $0 behavior without silently changing existing semantics.

## P1. RAM-first optimization of the frozen language

Research authority: pdp10-doc/USER/DSH-SMALL-SHELL-RESEARCH-20261207-V1.MD.
Baseline v24: initial overlay 12531, rounded 13312, PS 14336 words.
V24 matched peak 15360; V26 matched peak 14336 in two suites.
Do not confuse initial size or PS with worst-case peak.
Order below is implementation priority, subject to P0 correctness.

- [x] P1.1 Actual-length SIXBIT argv and glob results (tcsh/FUZIX).
  V26 implements direct packed expansion, one-pass glob, counted
  function/SOURCE views and direct RUN packing. Matched 19/33-probe
  suites peak 15360 -> 14336; initial 12696 (+165 vs v24).
  Full pressure and tape acceptance remain in the common gates below.
  See DSH-DIRECT-PACKED-ARGV-20261207-V26.MD.
- [ ] P1.2 Actual-length lexer/AST argument and path payloads (ash/dash).
  Store only used SIXBIT words; omit masks when zero, retain empty-quote
  marker and all 64 character codes. Preserve in-place parse ownership
  and 32 tokens, exact stored function copies, no extra overlay reads.
  V27 implements and tests compact records, exact function copies,
  in-place growth and live payload compaction. Initial overlay 12953
  (+257), matched peak 14336 unchanged. Reduce encode/decode and
  compaction TEXT; measure raw BRK before accepting net RAM savings.
  See DSH-PACKED-TOKENS-20261207-V27.MD.
- [ ] P1.3 Type-dependent AST nodes (Bourne, tcsh unions, dash nodetypes).
  Direct word offsets/operands; account for index/dispatch cost. Keep
  16 active nodes, 8 stored function nodes, all grammar and diagnostics.
  V24 C bitfield trials were not retained because code growth offset
  payload savings; verify native typed records before further packing.
- [ ] P1.4 Scoped temporary arena marks (Bourne/ash/msh).
  Separate persistent state from command/evaluation lifetimes; reuse
  existing heap coalescing, in-place growth and BRK trim. Preserve
  ancestor pointers and atomic promotion/copy of retained records.
  Test nested SOURCE, RETURN, allocation failure and fragmentation.
- [ ] P1.5 Resident constant pooling and code sharing (tcsh xstr).
  Audit actual p10fold/dlink/GCC literal coverage. Deduplicate immutable
  text and common message fragments with correct pointer relocations;
  fix general toolchain defects at their source. Keep critical diagnostics
  resident. No compulsory error catalog or tape-based loop replay.
- [ ] P1.6 RUN staging lifetime. Evaluate exact-size request and reuse
  dead expansion storage, not merely moving the 192-word static block
  to the heap. Preserve complete RUN V2 capacity and syscall lifetime.
- [ ] P1.7 Compact bytecode only if typed AST still misses target.
  Compare total executor TEXT, DATA, BSS, heap and stack, with complete
  language semantics and no repeated overlay reads in loops/functions.
- [ ] Measure matched whole-process high-water for every accepted stage,
  using v23 observer with exact manifests. Include raw BRK, allocator
  fragmentation, 64 variables, full aliases/jobs, wide argv, recursion,
  nested SOURCE, glob fallback, long-lived loops and 32K/48K/64K pressure.
  Keep 1024-word stack reserve until a bounded worst-case result.
- [ ] Prove <=16K standard DSH (editor/history included) and <=12K tape
  logical runtime VM including stack, heap and window; then aim for 8K.
  Measure rounded physical and kernel-side costs separately. Preserve
  all existing resource limits and the pinned parser.

## P2. DTFS/TSFS integration and media cost

- [ ] Investigate stronger separation of interactive and script execution
  through overlays. Identify interactive-only prompt, terminal input,
  editor, history, completion and login/session code versus the shared
  lexer/parser/executor and script-required operations (including READ,
  SOURCE, functions, substitutions and job control). Compare a script
  resident core that never loads interactive-only code with a persistent
  interactive phase and one-shot startup/transition overlays. Measure
  actual resident/window/heap/stack savings and overlay reads on DTFS
  and TSFS; avoid per-command swapping and any repeated overlay reads
  inside translated scripts, loops or functions. Preserve all language
  semantics, limits and existing profile switches. Keep shared code
  common; no duplicated shell engine or premature implementation.

- [ ] Qualify and integrate matched DSH DXR/DSHOVL02 pair into regular
  boot-image packaging for DTFS/TSFS. DSHINIT is a one-shot overlay;
  DSHPARSE remains pinned. Keep startup/login continuation safe and
  do not leave pointers or return addresses in overwritten code.
- [ ] Use DSH_PROFILE=minimal: editor, history, completion off, no
  DSHCOMP/private index. Verify packaging and configuration switching.
- [ ] Measure logical reads, payload words, simulated media positioning,
  elapsed time, memory and new DSH -C/-S worker startup cost. No
  repeated overlay reads within already translated loops/functions;
  no writable scratch prerequisite. Compare against monolithic control.
- [ ] Qualify actual DTFS and TSFS boots/scripts, not only D6FS fixtures.
  Physical hardware is unavailable and is not an acceptance requirement.

## P3. Standard-profile interactive completion and history

- [ ] Complete bounded VI command subset (e, r, cw/dw, C/D, history j/k,
  search / and ?, n and small undo); share EDCORE with ED/EX. No EMACS,
  registers, macros, marks, text objects, visual mode or terminal database.
- [ ] Requalify current discardable history with multiprocess append,
  damaged-tail recall/reboot, eviction and pressure; consider bounded
  HISTORY list/clear and prefix recall without duplicating editor code.
- [ ] Crash-atomic S6REC append: provider-level bounded commit of <=31
  words, publish EOF only after durable payload; prove recoverable
  commit metadata, preserve old committed EOF on failure, no new
  resident per-file buffer (existing 128-word transfer workspace).
  Define committed/uncommitted/unknown outcomes, no ambiguous retry,
  no unlocked truncation. Inject allocation/data/FCB/commit failures;
  verify recovery, concurrent writers, size and no duplicate records.
- [ ] For standard profile only, retain optional SIXMD completion and
  advisory metadata; option/operand/variable/job completion extensions
  are deferred. Do not scan full manuals per TAB. Share option policy
  where it reduces duplication. Tape profile must not include completion.
- [ ] Run current editor/history/LOGIN/multi-TTY regressions with GCC.

## Deferred language additions (not part of the current shrink gate)

Retain these previous backlog proposals for later review; do not expand
scope before the frozen language is accepted and the RAM goal is met.

- [ ] EXEC process replacement; COMMAND/WHENCE lookup introspection;
  bounded GETOPTS; parameter expansion ${VAR}, :-, :=, :+, :?.
- [ ] Minimal EXIT/INT/TERM/HUP traps within actual kernel ABI; local
  variables using bounded existing frames; BREAK/CONTINUE; READ multiple
  variables and defined EOF behavior.
- [ ] FD redirection (2>, 2>>, 2>&1, 1>&2), bounded here-documents without
  unbounded resident data; no full KSH expansion or nested substitution.
- [ ] Optional small history substitution only if justified by size/use;
  no full CSH/KSH history language. No new editor or shell feature creep.

## Release gate

- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD with
  accepted behavior; complete source-matched host and guest matrices,
  clean shutdown/filesystem checks, budget and tape-I/O evidence.
  Keep current state and completed milestones in PROJECT-STATE.MD and
  versioned documentation. No release on image-size success alone.
