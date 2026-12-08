# DSH TODO - open work only (2026-12-07)

Authority: pdp10-doc/USER/DSH_DESIGN.MD and the tape-profile contract
DSH-TAPE-PROFILE-20261206-V7.MD. Completed implementation evidence belongs
in PROJECT-STATE.MD and pdp10-doc, not in this checklist. Earlier versions
of this list are retained in Git history. Do not lower existing limits,
add workarounds for compiler defects, or introduce a second shell language.

## P0. Correctness and acceptance blockers

Cross-project MM/PI, DCS, compiler and shared EDCORE work remains owned
by TODO.MD and kcore-todo.md; this file owns the DSH-facing dependency
and acceptance checks. Compiler/assembler bugs precede RAM optimization.

- [ ] Verify the DSH image-limit dependency for native CAT/MAKE and KCC
  self-hosting (historical v1814/v1823): the fresh 256K MAKE guest build
  was blocked by DSH TEXT 036133 exceeding 036000. Recheck with the
  current source-matched shell and tools; minimize or fix any actual
  compiler/folder defect. Do not raise DSH_IMAGE_LIMIT from 036000 to
  037000 just to enable staging. CAT/MAKE semantics and self-hosting
  remain separate gates in TODO.MD. See design/cat-make-dirty-consolidation-v1814.md.

- [ ] Complete kernel/DSH pipeline qualification. V39 corrects v38
  mm_free global PI exclusion to PI6-only, without altering typed pin/
  owner checks. Fresh matched 96K control fails, corrected KCC 17/17
  and extended 16/16 incl. eight stages and failed-launch reap PASS;
  private GCC v260 full-system boot 17/17 PASS, all CLEAN. V42 standard
  language/pipeline suite PASS; pressure/DTFS/TSFS open. K01 matrix blocked by
  pre-existing v1688/v1704 stale injection anchors; repair them and
  complete remaining MM/PI and toolchain qualification. V50 validates launch PID after success and its regression passed.
- [ ] Complete DCS deployment and broader contention acceptance.
  V40 fixes HELP output loss in matched private PDP6 SIMH/driver
  builds: KCC/GCC exact 1858/1858, zero stalls/drops; bounded timeout,
  disconnected/invalid lines and PI-state controls PASS. Extended
  pipelines 16/16 PASS. Use matched private simulator for further
  PDP6 tests; installation, physical Type 630 and multiline stress
  qualification remain open.
- [ ] Qualify a source-matched GCC toolchain (V38 installed aggregate-copy
  fails on SIMH/AAP; private v260 r4 passes both, fresh chained v37 DSH
  and bundle byte-identical to v248). Compiler/assembler defects
  take priority over size optimization; no source-level bypasses.
- [ ] Requalify V90 READ repair in final standard/tape profiles and
  cooked partial-line EOF/pressure. The regular-file defect is repaired
  in the production source and private V90: exact S6REC shared stdin,
  no read-ahead across evaluation, buffered private SOURCE preserved.
  GCC/KCC SIMH/AAP reader tests, original240 baseline probes and
  corrected focused21/21 each private and regular GCC/KCC PASS.
  See DSH-SHARED-STDIN-READ-20261208-V90.MD and versioned probes.
- [x] Repair/requalify reproduced background SOURCE root-I/O HALT.
  V91 identifies DCS PI2 blocking Type-136 PI3 (DRL), moves PDP-6 DCS
  to PI4, keeps root fail-stop. Original and eight-repeat stress V54
  and V90, both GCC/KCC kernels, PASS CLEAN; 196 real nested DCT
  intervals, zero DRL. No shell size change. Wider multi-TTY,
  pressure and tape remain independent gates. See kernel report
  DCS-DCT-PRIORITY-20261208-V91.MD and kcore-todo.md.
- [x] Complete remaining focused job-control acceptance.
  V42/V50 foreground, pipeline, terminal-mode and signal tests retained.
  V92 native default BG with distinct exit codes, reused lower slot,
  older job preservation and reclamation PASS. External STOP of a
  real sleeping DCS canonical reader, RAW/COOKED extent retirement,
  CONT/continued SLEEP and exact resumed S6REC PASS. V54/V90 and
  regular GCC/KCC minimal shells,12/12 focused guest sessions CLEAN.
  No implementation changes. See DSH-BG-DEVICE-STOP-20261208-V92.MD.
  Wider pressure/tape/multi-TTY and input completion during STOP remain
  separate qualification scope. Preserve builtin/function restrictions.
- [x] Reconcile builtin-first lookup and shell/script $0 contract.
  V93 follows the frozen design, correcting both regular and private
  executors. No new namespace restriction; functions cannot shadow
  builtins and $0 is unchanged across calls. Native collision, nested
  SHIFT/RETURN/SOURCE tests18/18 each private and regular GCC/KCC;
  V90 negative14/18, full V93 extended149/149 each. Manual and design
  reconciled. See DSH-BUILTIN-POSITIONAL-CONTRACT-20261208-V93.MD.

## P1. RAM-first optimization of the frozen language

Research authority: pdp10-doc/USER/DSH-SMALL-SHELL-RESEARCH-20261207-V1.MD.
Baseline v24: initial overlay 12531, rounded 13312, PS 14336 words.
V24 matched peak 15360; V26 matched peak 14336 in two suites.
Do not confuse initial size or PS with worst-case peak.
Target (user decision 2026-12-07): <=10 KW (10240 words) initial
minimal chained DSH, including the 1024-word stack and load origin.
Current accepted V54: 12025 words, deficit 1785. Standard-111 initial
13619; measured minimal runtime VM 13312. Intermediate initial
milestone 11 KW (11264), achieved by V79. Private V102 now 10233,
seven words below the 10 KW initial target, including stack and origin.
Live PS observed 11264 on both matched kernels, not a peak bound.
Initial milestone reached in the private candidate; production integration open.
The independent <=12 KW runtime qualification and long-term 8 KW
goal remain; do not lower existing limits to meet the initial target.

Implementation priority (subject to P0 correctness): evaluate the
common compact execution representation (P1.7), then select the
measured net-saving executor/lexer/AST/arena changes, RUN staging,
standard interactive overlay and general literal pooling. Detailed
historical P1 identifiers remain stable.

User decision 2026-12-08: C is the default for further DSH
optimization. Convert C to hand-written assembler only if the
functionally equivalent implementation saves at least 50 percent
of the affected code words, including required helper code, with
positive net linked savings. Compare against optimized C, not a
deliberately weak baseline. Existing qualified native routines may
remain and be reused. Prefer shared C paths, compact structures,
lifetime reduction and existing library interfaces. Fix compiler
defects at source rather than replacing affected C with assembler.
V88 remains an unselected native experiment; V89 C-only candidate
reaches the same linked initial size without the additional assembly.

- [ ] Systematically reduce resident executor TEXT (6029 words at V54).
  V54 shares the AST clone operand traversal, -30 initial words
  including one parser-window word. See
  DSH-AST-OPERANDS-20261207-V54.MD.
  V53 borrows packed text and decodes only sparse mask lanes;
  -100 linked initial words including -20 parser window,
  wide worker instructions -707. See
  DSH-RECORD-EXPANSION-20261207-V53.MD.
  V52 direct packed append/record access saves 125 linked words,
  wide worker instructions -11027, VM unchanged. See
  DSH-PACKED-APPEND-20261207-V52.MD.
  V50 shares job-control TTY paths and job selection; -57 linked
  words, pipeline scratch -16 stack words, VM peak unchanged.
  See DSH-JOB-TTY-PATHS-20261207-V50.MD.
  V49 saves 33 linked words via counted workers, native record copy,
  live argv indices and bounded division. Wide worker instructions
  -1041, nested SP -6, no runtime page gain. See
  DSH-COUNTED-WORKER-RUN-20261207-V49.MD.
  Measure per-function cost, shared paths, native packed operations and
  avoid duplicated decoding/dispatch. Preserve the frozen language,
  critical diagnostics and all resource limits. Compare total image,
  BSS, heap and stack, not individual object size alone.
- [ ] Reduce pinned parser overlay footprint and its reserved window
  (accepted V54: 1875 reserved/1872 TEXT; private V89: 1618/1615). V51 achieves the
  12K initial gate, -84 initial words and -1024 observed runtime words.
  See DSH-PARSER-WINDOW-20261207-V51.MD. Compare compact record
  access with the executor and lexer; retain one-shot DSHINIT, pinned
  DSHPARSE and startup-only loading. Reduce the window only after
  checking both overlay sizes and all relocation/entry boundaries.

- [ ] P1.2 Actual-length lexer/AST argument and path payloads (ash/dash).
  Store only used SIXBIT words; omit masks when zero, retain empty-quote
  marker and all 64 character codes. Preserve in-place parse ownership
  and 32 tokens, exact stored function copies, no extra overlay reads.
  V27 implements and tests compact records, exact function copies,
  in-place growth and live payload compaction. Initial overlay 12953
  (+257), matched peak 14336 unchanged. Reduce encode/decode and
  compaction TEXT; measure raw BRK before accepting net RAM savings.
  See DSH-PACKED-TOKENS-20261207-V27.MD.
  V28 native record primitives save 61 words, matched BRK heap peak
  321 and VM 14336 unchanged; see DSH-NATIVE-RECORDS-20261207-V28.MD.
- [ ] P1.3 Type-dependent AST nodes (Bourne, tcsh unions, dash nodetypes).
  Direct word offsets/operands; account for index/dispatch cost. Keep
  16 active nodes, 8 stored function nodes, all grammar and diagnostics.
  V24 C bitfield trials were not retained because code growth offset
  payload savings; verify native typed records before further packing.
  V33 eight-word node union accepted for measured workloads; six-word
  trial rejected (initial 12960). Parser 1977, window 1980, initial
  12692, matched BRK -19, peak 14336 unchanged. V34 SOURCE stack
  lifetime repair initial 12697. See DSH-TYPED-AST-20261207-V33.MD
  and DSH-SOURCE-STACK-20261207-V34.MD. V54 four-word trials
  add 94/75/76 normalized initial words, maximum direct payload
  saving 96; rejected for ordinary small ASTs. Accepted eight-word
  operand traversal saves 30 initial words. Further reduction open.
- [ ] P1.4 Scoped temporary arena marks (Bourne/ash/msh).
  Separate persistent state from command/evaluation lifetimes; reuse
  existing heap coalescing, in-place growth and BRK trim. Preserve
  ancestor pointers and atomic promotion/copy of retained records.
  Test nested SOURCE, RETURN, allocation failure and fragmentation.
  V35 joined token/AST trial passes but costs 76 initial words for
  15 fewer BRK words, no page gain; rejected, evidence retained.
  V36 shares packed stdin/SOURCE reader, initial 12657 (-40 vs v34).
  See DSH-SCOPE-ARENA-READER-20261207-V36.MD.
- [ ] P1.5 Resident constant pooling and code sharing (tcsh xstr).
  Audit actual p10fold/dlink/GCC literal coverage. Deduplicate immutable
  text and common message fragments with correct pointer relocations;
  fix general toolchain defects at their source. Keep critical diagnostics
  resident. No compulsory error catalog or tape-based loop replay.
  V37 measured installed p10fold -m1/-m2 each save 25 TEXT words;
  no threshold gain. Literal/DATA pooling remains open.
  V45 packed builtin alternatives rejected (-11 words with padding
  sensitivity, +7 exact). Native variable descriptors now one word,
  -64 BSS and -4 image, initial 12518; 230 words remain to 12K.
  V46 actual-length function names in the existing AST allocation,
  descriptor 16->3 words and native full-word comparison; -64 initial,
  minimal 12454, 166 words to 12K. Wide VM/BRK unchanged; nested BRK
  +2 name words, VM unchanged; 414/414 probes and no-reload PASS.
  See DSH-FUNCTION-STORE-20261207-V46.MD. V47 exact pool audit:
  15 matching resident objects, 113 literals, 26 duplicate scalar
  words, 3 duplicate string words. Experimental 12428 initial,
  275/275 probes and no-reload PASS, no page gain. Keep V46 accepted;
  defer general provenance-aware pooling, not a corpus-specific
  production plan. General pooling must carry explicit immutable-object
  provenance, address identity and bytepointer/local/symbol relocation
  semantics across DAS/DOBJ/P10FOLD/DLINK, with independent native
  tests. See DSH-LITERAL-AUDIT-20261207-V47.MD.
- [ ] P1.6 RUN staging lifetime. Evaluate exact-size request and reuse
  dead expansion storage, not merely moving the 192-word static block
  to the heap. Preserve complete RUN V2 capacity and syscall lifetime.
  V37 short 48-word scratch, exact allocation for wide requests,
  original 192-word limit. Initial 12617 (-40); matched wide VM
  14336 and BRK 14088 unchanged, extended no-reload PASS. V43
  shares input/RUN lifetime, -31 words, chained initial 12586.
  V44 removes completion child and permits sharing in both profiles.
  Matched V43 VM/BRK unchanged; V45 renews exact no-reload proof
  with the v32 I/O observer (V44/V45 wide and V45 nested PASS). Further
  dead-storage reuse and worst-case pressure open. Retain the 48-word
  threshold until measured alternatives justify a change. The text
  sink record cannot share the RUN/input scratch while capture mode
  keeps it live across evaluation. See
  DSH-RUN-SCRATCH-20261207-V37.MD.
- [ ] P1.7 Common compact execution representation. V55 experimental
  codec passes 29 parsed bodies / 107 nodes on host/SIMH/AAP;
  1198->371 payload words, 513 native TEXT, no integrated saving.
  See DSH-COMPACT-IR-EXPERIMENT-20261207-V55.MD.
  V56 transitional direct executor passes 292/292 guest probes
  plus 10/10 V54 control, with real command/expansion/RUN.
  Direct control flow 293 vs319 words, but two representations
  add 769 initial words and raise runtime VM to 14K, nested stack
  reserve drops to 105. V54 remains accepted. See
  DSH-COMPACT-IR-EXECUTION-20261207-V56.MD.
  V57 direct emission preserves the grammar and original allocation
  points; mixed forward/backward relative offsets allow subtree
  slices without rebasing. 165183 host cases, 31770 successful,
  58710 relocated subtree checks; native SIMH/AAP PASS. Aggregate
  payload -63 percent; standalone parser TEXT1468->1564, V56
  lowering318 prospectively removable, no full linked saving.
  Separate output reserve can increase transient RAM (+83 in the
  long multiline case); evaluate in-place/lifetime reuse without
  overwriting delayed redir sources. See
  DSH-DIRECT-IR-PARSER-20261207-V57.MD.
  V60 private candidate (11954 initial, 482/482 guest probes,
  -71 vs accepted V54) uses one IR and validated worker frames.
  V61 shape-table size trial saves only 16 object TEXT words;
  no linked or semantic acceptance. See
  DSH-COMPACT-WORKER-20261207-V60.MD and PROJECT-STATE.MD.
  V62 postfix candidate stores span/count in the trailing header,
  uses direct header pointers, O(1) function extent and record
  budget. 11834 initial, 328/328 minimal guest probes.
  V63 flat lexer cursor removes token index; shared input/output
  allocation with existing RUN scratch for delayed redirects.
  Initial11769 (-65 vs V62, -256 vs V54), standard13372.
  Multiline isolated allocation439->212 (forced separate408);
  observed wide BRK -87, nested -57 vs V62; VM13K unchanged,
  nested stack reserve182. Completed467/467 candidate probes,
  plus initial WAIT root fail-stop; V62/V63 storage repeat16/16.
  See DSH-FLAT-PARSE-ARENA-20261207-V63.MD.
  V64 shared builtin dispatch and operand decode: executor -69
  TEXT, linked initial11706 (-63 vs V63), standard13307.
  Local frames75->60, wide worker instructions -3.38 percent;
  VM/BRK/stack high-water unchanged. Completed485/485 plus actual
  terminal checks, builtin boundaries36/37 in both V63/V64
  (pre-existing READ file defect). Root WAIT HALT reproduced
  both, V64 repeat PASS. See DSH-BUILTIN-DISPATCH-20261207-V64.MD.
  V65 native Environment/record/path RUN encoders (85+23
  TEXT words): executor5560->5284, native object265->373,
  linked initial11534 (-172 vs V64), standard13135.
  Native full SIMH/curated AAP, actual RUN builder differential,
  completed485/485 and actual terminal checks PASS. Initial
  root WAIT HALT, V64/V65 repeat16/16. Wide worker instructions
  -4.75 percent, nested reserve197 (+15), VM13K unchanged.
  See DSH-NATIVE-RUN-20261207-V65.MD.
  V66 follows user C-oriented direction: generic u_s6_join
  in real libc (59 TEXT, separate archive member); RUN metadata,
  capacity, record/path append remain C. Native GCC/KCC full
  SIMH and curated AAP, RUN differential and379/379 guests
  PASS. Initial11635, standard13236, -71 vs V64 but +101 vs
  fully native V65. Select V66 as experimental development basis.
  See DAIMOS-LIBC-SIXBIT-JOIN-20261207-V66.MD.
  V67 removes redundant libc C reference; direct testkit digit
  checks pass GCC/KCC on SIMH/AAP, archive byte-identical.
  V69 C-only packed path suffix append, direct wildcard scan,
  classify component during copy, single-pass alias expansion.
  Initial11564, standard13165, -71 vs V66; 430/430 completed
  guests and 51/51 matched V66 controls, host26292 comparisons.
  All ten measured workers improve (wide -0.45%, focused
  -2.23%, nested -0.92% aggregate); no elapsed-time claim.
  Focused BRK +50, VM13K unchanged, cause not isolated.
  See DSH-PACKED-PATH-20261207-V69.MD.
  V70 bounded signed RUN and argv counters, public ABI/limits
  unchanged. Executor -84 TEXT, initial11480, standard13081.
  Native RUN differential and1200 independent argv/alias host
  cases PASS;430/430 guests. All ten observed workers improve,
  wide -0.72%, focused -0.79%, nested -0.48%; BRK/SP/VM peaks
  unchanged vs V69. See DSH-BOUNDED-COUNTERS-20261207-V70.MD.
  V71/V72 native generic u_s6_slice/find qualified GCC/KCC
  SIMH/AAP, but private DSH links +50/+7 initial vs V70; do not
  adopt for size. V73 native standard string modules benefit
  libc/MAKE, not DSH; V70 remains the candidate. See
  DAIMOS-LIBC-SIXBIT-RANGE-20261207-V71.MD and
  DAIMOS-LIBC-NATIVE-STRINGS-20261207-V73.MD.
  V74 native bounded integer parser in libc (27 TEXT), private
  DSH executor -49 TEXT, initial11455 (-25 vs V70). Native tests
  and matched numeric AAP fixture PASS; whole-fixture instructions
  -30.2 percent. Full DSH guest/standard profile/pressure open.
  Evaluate other reusable helpers and consumers; avoid unused
  archive extraction, preserve speed (equal is sufficient).
  See DAIMOS-LIBC-SIXBIT-UINT-20261207-V74.MD.
  V76 opt-in host DLINK whole-object strip: V74 zero dead modules,
  identical image/map/overlays. V77 exact unused entry experiment
  removes 35 TEXT, initial11420, both overlay manifests valid;
  full guest/pressure qualification open. No general function-GC
  proof; current audit suggests modest savings. V75 libhelp native
  renderer benefits external HELP/MAN, not minimal DSH. Private
  completion +2 GCC/+46 KCC words; keep V44 pending improvement.
  V78 direct packed wildcard ranges/quote masks, counted DIRREAD
  names; executor/libc -12/-35 TEXT, recursive GLOB frame -13.
  Initial11373; native matcher and 262 live probes PASS, matched
  AAP matcher -30.3% instructions. V79 remaining-token parser and
  bounded extents reduce pinned window2004->1868; initial11237.
  Host166867 cases, native SIMH/AAP and240 live probes PASS;
  AAP whole parser fixture -1.04%. PS12288 not peak; standard/full
  pressure/native KCC shell open. See DSH-GLOB-RANGE-20261207-V78.MD
  and DSH-PARSER-CURSOR-20261207-V79.MD. Retain private candidate.
  V80 native shared decimal format (18 TEXT), bounded expansion
  indices and private native output wrapper: initial11122 (-115),
  expansion frame -2, append frame -3. 142396 host comparisons,
  native GCC/KCC SIMH/AAP and240 live probes PASS; matched AAP
  output/expansion fixture -10.26%. Production wrapper remains open.
  V81 shared lexer paths and single token-boundary check: parser
  window1868->1809; initial11063 (-59); 103603 exact host lexer
  comparisons, native GCC/KCC SIMH, full parser matrix and240 live
  probes PASS. Matched AAP whole parser fixture -0.30%. Both exact
  V81 hashes reproducible from testkit replay without old scratch.
  See DAIMOS-LIBC-UINT-SIXBIT-20261207-V80.MD and
  DSH-LEXER-SHARED-PATHS-20261207-V81.MD.
  V82 native output archive members85 TEXT, initial11031 (-32),
  native GCC/KCC SIMH/AAP and240 live probes PASS, AAP output
  fixture -12.54%. STRIP changes archive order (equal size, valid
  manifests), test both identities separately. V83 direct counted
  builtin operands and bounded validator/PATH/script loops, executor
  5214->5167, frame60->44; native text equality saves17
  object TEXT. Initial10965 (-66), actual validator host/native
  matrix and240 live probes PASS, AAP parser fixture -0.43%.
  Exact normal and STRIP V83 hashes reproduced from testkit replay.
  Alias pair records and single assignment record alternatives
  increase executor TEXT before link; keep source diffs, measure
  actual heap under pressure rather than accept static regression.
  Sink remaining-count trial and native slice/find amortization open.
  See DAIMOS-LIBC-NATIVE-OUTPUT-20261208-V82.MD and
  DSH-DIRECT-BUILTIN-OPERANDS-20261208-V83.MD.
  V84 native variable copy/scan256->230, AAP fixture -10.86%;
  shared FOR/DEF parser and diagnostics1806->1700 TEXT; initial
  10831 (-134). V85 native name range reuses variable scratch,
  removes17-word local frame, combined var/env -4 TEXT; range
  fixture -31.46%. Parser list/EOF simplification1700->1678,
  window1681. Initial10803 (-28). Both full parser matrices and
  240 live probes per candidate PASS. V85 parser fixture +0.044%
  vs V83, no blanket speed parity claim. Exact normal/STRIP V85
  hashes reproduced. See DSH-VARIABLE-COPY-NAMED-PARSER-
  20261208-V84.MD and DSH-VARIABLE-RANGE-LIST-PARSER-20261208-V85.MD.
  V86 one-word function descriptors (-8 BSS), shared lookup,
  canonical constant names and bounded counts: initial10703 (-100),
  native function fixture -1.14% instructions. V87 native arena
  store/insert/erase128 TEXT, executor5075->5043, initial10671 (-32),
  native arena fixture -2.50% instructions. GCC/KCC SIMH tests and
  240 live probes per candidate PASS. Exact V87 replay verifies
  normal/STRIP separately. KCC lacks stddef.h; native layout fixture
  uses actual addresses, full KCC shell build remains open.
  Quote masks unchanged; no storage credit for hypothetical sparse
  representation or reduced reserve. See DSH-FUNCTION-DESCRIPTORS-
  20261208-V86.MD and DSH-NATIVE-ARGUMENT-ARENA-20261208-V87.MD.
  V89 C-only RUN extents/fd tail and single-pass job store, bounded
  slot selection; executor5043->5017. Shared parser paths and one
  pipeline/NOT/AND/OR loop, parser1678->1615, window1618. Initial10582
  (-89). RUN and job native GCC/KCC differential, full parser matrix,
  240 live probes PASS; matched AAP RUN -0.48%, parser -0.21%.
  Exact V89 replay verified. V88 native trial unselected (same size);
  smaller C word-copy trial rejected for +5.26% fixture instructions.
  See DSH-C-FIRST-PARSER-RUN-JOBS-20261208-V89.MD.
  V90 P0 READ repair adds40 initial words (10622), no new ASM;
  real regular source and private candidate fixed, reader and focused
  GCC/KCC guest tests PASS. See DSH-SHARED-STDIN-READ-20261208-V90.MD.
  V93 corrects frozen builtin-first/$0 rules, executor -4 TEXT,
  initial10618, no new ASM; focused and extended guest tests PASS,
  exact replay. See DSH-BUILTIN-POSITIONAL-CONTRACT-20261208-V93.MD.
  V94 shared record normalization and bounded executor paths -54 TEXT,
  initial10564, no new ASM; native normalization and 298 extended
  guest probes PASS, real stopped pipeline/FG/RAW recovery PASS,
  exact replay. See DSH-RECORD-EXECUTOR-COMPACTION-20261208-V94.MD.
  V95 parser list reduction/shared keyword and smaller substitution
  scratch -40 window words, local frame29->24; initial10524, exact
  parser differential and 298 extended guest probes PASS. Matched
  parser fixture +0.079%; reject reader trial +3-5% and raw search
  archive overhead. See DSH-PARSER-LIST-COMPACTION-20261208-V95.MD.
  V96/V97 bounded heap arithmetic and one-word live header -28 initial
  words, heap TEXT290->262, dynamic overhead -1 per live allocation.
  Native old/new allocator and occupancy/boundary tests PASS,596/596
  extended guest probes PASS, exact replay. 64 one-word allocations
  192->128 BRK words (fixture, not shell peak). Integrate new layout
  with generalized tests; retain actual pressure/high-water gate.
  See DSH-HEAP-COMPACTION-20261208-V96-V97.MD.
  V98 fixed packed alias pairs24->14 words, retain no-allocation
  replacement; shared assignment executor -3 TEXT, initial10493.
  Native full SIMH/curated AAP guarded cases and340/340 extended
  guest probes PASS, exact replay. Small fixture cost <1 percent,
  full timing/high-water open. Integrate proper alias pointer types.
  See DSH-ALIAS-PAIR-COMPACTION-20261208-V98.MD.
  V99 shared typed glob/RUN scratch, local recursive frame79->22,
  stream original quote masks without shifts, common path/argv encoder.
  Executor -74 TEXT, initial10419, 340/340 extended and26/26 focused
  guest probes PASS, native GCC/KCC tests PASS, exact replay.
  Quote array remains48 words, wide RUN staging reuse still open.
  See DSH-GLOB-SCRATCH-20261208-V99.MD.
  V322/V325 installed GCC rebind: all13 V99 C DOBJ and four linked
  DXR/bundle hashes exact V260. Use V322 for subsequent work.
  V100b counted-only positional state, remove redundant args/arg0
  pointers, shared numeric expansion: -35 TEXT/-2 BSS, initial10382.
  Initial V100 local include mismatch in interactive overlay fixed
  by authoritative header across all TUs, not compiler defect.
  Native8/8 and corrected356/356 guest probes PASS, exact replay.
  See DSH-GCC-REBIND-POSITIONAL-20261208-V100.MD.
  V101b shared evaluator status exit and dense function lookup/definition,
  executor -51 TEXT; V102 private null-diagnostic parser specialization
  -98 window words. General diagnostic parser and argument counts retained.
  Initial10233, seven below10240, normal/STRIP equal. Native function8/8,
  independent parser166867 host cases and native GCC PASS,356/356 live
  probes CLEAN, PS11264 (not peak), exact source and replay hashes.
  Sink trials rejected for GCC speed regressions. See
  DSH-10KW-EVALUATOR-PARSER-20261208-V102.MD.
  Retype script owner for production. Private initial milestone reached;
  V54 remains accepted. Continue C reductions toward runtime and 8 KW with
  bounded counters where justified, packed operand handling
  and fewer redundant passes.
  Preserve hotpath speed; coldpath slowdown only with measured
  benefit. Investigate alias arena growth/fragmentation under
  pressure. Only genuinely reusable native word primitives
  belong in libc; fix compiler defects at source. Compare
  linked size and full limits. Do not retain parallel
  evaluators. Close full compatibility
  gaps: old worker stdin/read-ahead and record/line limits, quoting,
  contextual/canonical format constraints, cancel/export/status/TTY
  semantics and worker version compatibility. Preserve parser for
  SOURCE, startup-only loading, all limits and no new kernel ABI.
  Diagnose root fail-stop dependency before production acceptance.
  Measure actual shared allocation under fragmented full-pressure
  workloads. V54 remains accepted; no credit for unqualified
  object-only savings.
- [ ] BLOCKED V103: V102 exceeds independent 12 KW runtime ceiling.
  Legal 56 new variables (55 long names/values), eight aliases, nested
  SOURCE and 24-argument expanded function command, all9 probes and64
  assignment status witnesses PASS, CLEAN, exact no-reload PASS. Initial
  rounded10240, raw BRK12883 (2643 heap extent), VM/PS13312, SP9962.
  Excess595 raw/1024 rounded. Separate live allocations/free extents
  and simultaneous lifetimes, reduce RAM without changing limits.
  See DSH-RUNTIME-ACCEPTANCE-20261208-V103.MD. Do not deploy V102.
- [ ] Measure matched whole-process high-water for every accepted stage,
  using v32 observer with exact manifests and BRK validation. Include raw BRK, allocator
  fragmentation, 64 variables, full aliases/jobs, wide argv, recursion,
  nested SOURCE, glob fallback, long-lived loops and 32K/48K/64K pressure.
  Keep 1024-word stack reserve until a bounded worst-case result.
  Measure the completion stack and execution path in the standard
  profile; the V44 focused maximum of 61 extra words is not a bound.
  Use the current v32 VM/I/O observer and v34 exact no-reload oracle.
  V32/v33 nested SOURCE control overflow by 17 words; v34 extended
  session passes with 819-word observed stack (205 reserve remaining).
  Qualify maximum legal nesting, not only this test.
- [ ] Prove <=16K standard DSH (editor/history included) and <=12K tape
  logical runtime VM including stack, heap and window; then aim for 8K.
  Measure rounded physical and kernel-side costs separately. Preserve
  all existing resource limits and the pinned parser.
  V51 measured 776 words above the 12K initial floor (wide BRK 13064).
  Reach the 10K initial target and reduce/restructure dynamic demand,
  then remeasure full pressure. The measured 13K peak is not a bound.
- [ ] Deferred full 32K system goal: measure DSH/LOGIN and ordinary
  command process footprints with CTY-only boot, separately from
  KCORE's kernel-only acceptance. Respect the existing 32K test hold
  in SIZEOPT.MD until explicitly lifted. Do not treat full 32K DSH
  as a KCORE 0.9 feature acceptance blocker. Recompute the deficit
  from matched resident/process/stack/heap/fragmentation measurements:
  max(0, measured peak requirement - 32768) plus a documented margin.
  Old 210/3268-word arithmetic deficits and 8397-word workload excess
  are not current engineering targets. (Historical v472 budget.)

### Additional research-derived acceptance and optimization details

- [ ] Compare variable-length typed AST records with direct word offsets:
  unary 2, binary 3, IF 4, SIMPLE 4..6 words are research estimates,
  not measured savings. For 16 nodes at average 3..4 words, the
  theoretical payload reduction is 80..96 words before index/code cost.
  Include exact stored-function copies and compact native decoding.
- [ ] Measure interpreter/parser and command/argument representation
  together; compact unused syntax slots and node capacity where a safe
  in-place release is possible. Preserve pointers to ancestor frames.
  Audit unused linked libc/runtime code and shared diagnostic paths.
- [ ] Verify deterministic parser/resource exhaustion, deeply branching
  glob paths, stored-function-node limit, maximum nested SOURCE and
  function calls, malformed substitutions, descriptor closure and
  pipeline PID ownership. Use current source-matched testkit fixtures;
  retain all 115 frozen-language probes and actual TTY regressions.
- [ ] Measure execution speed alongside RAM: input line to first shell
  response, command to first child output and prompt return, idle/swapped
  wake to first user instruction. Under competing interactive and
  background MAKE/compiler workloads record swap traffic, discarded/
  reloaded TEXT, compaction, reclaim and longest observed wakeup delay.
  Prefer testkit/private simulator instrumentation, not resident counters.
  (JOSS-LESSONS.md, sections 8/9.)
- [ ] Audit existing structured parser diagnostics and improve only
  missing context (expected command after pipe, missing redirection
  target, unterminated quote) without increasing resident RAM excessively
  or depending on installed SIXMD metadata. (JOSS-LESSONS.md.)
- [ ] Qualify the portable KCC C SIXBIT comparison independently on
  target; V46 used native assembly with both caller ABIs, not the
  KCC portable implementation.

## P2. DTFS/TSFS integration and media cost

- [ ] Investigate stronger separation of interactive and script execution
  through overlays. Identify interactive-only prompt, terminal input,
  editor, history, completion and login/session code versus the shared
  lexer/parser/executor and script-required operations (including READ,
  SOURCE, functions, substitutions and job control). Compare a script
  resident core that never loads interactive-only code with a persistent
  interactive phase and one-shot startup/transition overlays. Measure
  actual resident/window/heap/stack savings and overlay lifetimes.
  After interactive startup, no overlay loads in the same process during
  normal commands, scripts, loops or functions. New child processes may
  load their own required overlays once at startup. Preserve all language
  semantics, limits and existing profile switches. Keep shared code
  common; no duplicated shell engine or premature implementation.
  V29/v30: interactive module extracted; allocation-free startup mode
  classification before environment import, RAW only after mandatory
  overlay loading. Both tested, still resident. Script-only measurement
  389/1636 initial words smaller (minimal/standard); not runtime proof.
  V31 implements minimal optional pinned post-BRK window and verified
  dynamic packer contract; initial 12680 (-248), matched peak 14336,
  script workers no reservation. Removal/failure guest test PASS.
  V32 chained single file and exact 426-word window implemented;
  measured interactive OPEN 2->1, SEEK 4->2, CLOSE 2->1, READ 29;
  workers read only primary 2433 words. Initial 12755, peak 14336.
  V54 reduces the primary window to 1875 and startup load to
  2723/2289 words. Standard interactive state and packaging remain open.
  See DSH-CHAINED-OVERLAYS-20261207-V32.MD.

- [ ] Qualify and integrate matched DSH DXR/DSHOVL02 pair into regular
  boot-image packaging for DTFS/TSFS. DSHINIT is a one-shot overlay;
  DSHPARSE remains pinned. Keep startup/login continuation safe and
  do not leave pointers or return addresses in overwritten code.
- [ ] Use DSH_PROFILE=minimal: editor, history, completion off. V44
  eliminates DSHCOMP entirely; no completion object/index in fresh
  minimal build, chained DXR/bundle byte-identical to V43. Verify
  configuration switching and DTFS/TSFS packaging.
- [ ] Demonstrate no overlay loads after interactive startup in the
  same DSH process, including prompts, ordinary commands, SOURCE,
  loops and functions. Count actual loader/syscall events per process;
  distinguish one-time startup of new -C/-S/file workers. V32 matched
  expansion trace already shows no reload after startup. V34 extended
  session 25/25 with repeated nested SOURCE/functions/FOR and three
  workers passes exact startup-only I/O checker; no reload in parent.
  V51 exact checker passes with 28/22 reads. Retain the gate for final
  media profiles. Physical/simulated tape positioning and motion
  measurements are explicitly not required. No writable scratch
  prerequisite.
- [ ] Qualify actual DTFS and TSFS boots/scripts, not only D6FS fixtures.
  Physical hardware is unavailable and is not an acceptance requirement.

## P3. Standard-profile interactive completion and history

- [ ] Integrate standard interactive completion into the optional pinned
  editor overlay after measuring its code, static data and relocation
  requirements. Explicitly define mutable history state ownership and
  the resident discard hook (no-op until initialized); no optional state
  or pages for script workers. Prove the multi-object TEXT/data layout
  instead of bypassing DOVL02 checks. Classify login independently of
  terminal input, reserve/verify the exact BRK window before env import,
  keep all ordinary heap blocks above pinned code and publish entries
  only after complete validation. No RAW entry on failed startup.
  Evaluate splitting one-shot login support only if measurement justifies
  it. Do not reload on every TAB. Current standard monolithic initial
  13619 (V54), PS 15360, peak pressure not yet qualified.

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
  The v1 D6FS atomicity study proposes version-gated shadow writes
  and a self-validating redundant-generation commit selector; no
  protocol is accepted. Do not assume a word store or an in-place
  partial-tail rewrite is power-loss atomic. Prove multiwriter reboot
  recovery and account for seven inline extents, extra map/FCB writes
  and metadata RAM. Reuse shared storage infrastructure, not a journal
  added solely for DSH. Generic D6FS ordered-growth repair is separate.
- [ ] Run current editor/history/LOGIN/multi-TTY regressions with GCC,
  including the updated helper-free multitty/DPY smoke tests.

- [ ] Optional standard-only semantic completion, only after the current RAM and
  acceptance gates: use validated generated SIXMD option/operand
  descriptors, not hand-written tables or full-manual parsing per TAB.
  Preserve advisory fallback for missing/stale/corrupt metadata.
  Candidate classes: FILE, DIR, PATH, COMMAND, USER, DEVICE, PROCESS,
  NUMBER and STRING; avoid inventing new classes. Complete command
  position using actual lookup policy only if justified (builtins,
  functions, aliases, PATH); variable and job completion remain deferred.
  Freeze compiled metadata layout only with measured consumers; do not
  add a second metadata authority. Share option policy where it reduces
  duplication. Tape profile must not include completion.
  (DSH_DESIGN.MD, SIXMD.MD.)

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

- [ ] Deferred pipeline functions or selected builtins in a worker:
  only reconsider with measured benefit and explicit state isolation;
  do not change the existing external-only stage restriction.
- [ ] Deferred advanced job references %+/%-, LOCAL/TYPESET, exported
  functions, advanced glob operators and embedded/nested substitution
  are not accepted implementation requirements. Reconsider only on
  explicit approval, not to expand the current frozen language.
  Trap/event design must use native process events, not a second
  shell-local asynchronous system. (ITS-LESSONS.md, DSH_DESIGN.MD.)

## Release gate

- [ ] Reconfirm current DSH probe inventory before publishing counts;
  keep CTY/DCS/GE and source-linked native CAT/MAKE dependencies
  distinct from generic OS acceptance (daimos-testkit/TODO.MD).

- [ ] Synchronize DSH.SIXMD, USER/DSH.MD and USER/DSH_DESIGN.MD with
  accepted behavior; complete source-matched host and guest matrices,
  clean shutdown/filesystem checks, budget and tape-I/O evidence.
  Keep current state and completed milestones in PROJECT-STATE.MD and
  versioned documentation. No release on image-size success alone.
