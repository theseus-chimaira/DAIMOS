# DAIMOS current project state

Updated 2026-12-17. Current implementation and scoped acceptance only.
This is not a change log or a second backlog. Open work belongs in
[TODO.MD](TODO.MD), [kcore-todo.md](kcore-todo.md) and
[TODO_USERSPACE.MD](TODO_USERSPACE.MD). Detailed architecture belongs
in pdp10-doc; manuals remain in the native source tree. Historical
measurements and rejected experiments remain in Git, not here.

## Release and platform

DAIMOS 0.9 is not release-qualified. PDP-6 is the primary target;
SIMH is the system reference emulator and AAP supplies independent
processor/device regressions. The scoped native KA10 64K ONESEG
milestone (K17) is accepted; full KA10 is post-0.9. No physical hardware
acceptance requirement. Preserve the mandatory 32K kernel-only test;
48K complete boot is a target, not a universal minimum qualification.
Full 32K login/DSH remains deferred.

The synchronized canonical system boot sweep on 2026-12-13 passed
9/9 cases on PDP-6 96KW full and KA10 64KW lowmem, including actual
LOGIN, DSH, CAT/CMP, pipes, process inspection, rejected MAKE -J and
HALT. Both final D6FS checks were CLEAN. These results belong to the
tested source/toolchain/media, not every later checkout. Evidence:
`$HOME/tmp/daimos-release-v20261213-1.Kxut2G`.

## Kernel and storage

See [KCORE.MD](KCORE.MD) for the current boundaries and pdp10-doc
STATUS/KCORE-ACCEPTANCE.MD and KERNEL/ for detailed contracts.
The accepted fixed KCORE production baseline is 9552 PDP-6 / 9568
KA10 words (2026-12-11, TEXT+DATA+BSS); subsequent changes require new
maps. The 8K/9K size-only campaign is retired. Keep necessary resident
functions, especially EXEC/RUN, and report actual RAM separately from
fixed image size. Independent architecture and stack bounds remain.

- K01-K09 and basic K17 accepted in their scoped contracts. P0-B
  trusted-operator volume identity, P1-C storage isolation and P1-D
  dynamic inventory/mount capacity are closed feature contracts.
- RAW PURE is implemented and default-OFF. Optional zero-tail is
  separate. Mutable-process compression (mode3) is removed; ordinary
  disk swap, RAW PURE and compressed boot/executable files remain.
- Canonical D6 block LZ/RLE and restricted privileged MEMFS XIP are
  integrated and accepted in defined profiles. No dual-format fallback.
- Canonical three-word DXR header and one EXEC ABI; synchronized
  producers/consumers, malformed-header controls, native KCC compile,
  EXEC rollback and backend checks passed. Full lifecycle matrix open.
- FILE ownership: two-word descriptors, six-bit mount identity,
  explicit shared cursor, process-local advisory locking. D6FS
  regular-file growth uses staged publication and rollback; ordinary
  write fault qualification remains open, not general crash atomicity.
- Boot-selected dynamic mounts and pinned MonitorFS are integrated.
  A 26-volume logical limit is not a physical controller count.
  DTFS/TSFS consolidation and native volume-identity migration remain
  open; unified TSFS and online D6FS packing remain in 0.9 scope.
- Remaining native gates: alternate roots, controller loss, swap/PURE,
  storage/terminal overlap, process/MM ownership and final RAM/stack
  accounting. WCNSLS guest builds and boots but OPEN /DEV/WCNSLS fails.

## Userspace

DSH is a release gate; small utilities may proceed independently,
one agreed program at a time. GCC is the default PDP-6 cross compiler;
KA10 defaults to KCC. The native KCC path and its ABI remain independent.
See pdp10-doc USER/DSH.MD, USER/DSH_DESIGN.MD and
USER/DSH-IMPLEMENTATION-RESULTS.MD for actual shell behavior.

The 2026-12-14 source-built GCC shell admission results are:

| Profile | Initial VM words | Result |
| --- | ---: | --- |
| Minimal | 11596 | Image unchanged; runtime pressure gate remains |
| Standard-101 | 16304 | Fits 16384; 80-word margin |
| Standard-111 (history) | 17506 | Exceeds 16384 by 1122 |

The standard-101 96K disk guest passed DCS login, ECHO, external TRUE,
HALT and CLEAN media. Frame ABI, host parser/executor, completion,
editor and packed RUN/EXEC checks passed. No feature or reserve was
reduced. Full native pressure, standard interactive coverage, tape,
KCC standard and the 12KW goal remain open. The 1024-word stack reserve
and DSH_IMAGE_LIMIT=036000 are unchanged. The private RAM goal after
PURE DROP is <=1024 words; account for kernel overhead separately.
Evidence: `$HOME/tmp/dsh-standard-fit.wdbvgq`.

2026-12-16: failed DSH CD now reports the path on stderr without
changing its status or cwd. Fresh full 96K PDP-6 GCC minimal guest
passes 13/13 process-directory and diagnostic probes; D6FS CLEAN.
Current GCC minimal/standard-101 admission is 11600/16306 words.
No kernel change. KA10 and KCC runtime qualification remain open.
Evidence: `$HOME/tmp/dsh-cd.sSqHDg`.

Native CAT/CMP, MAKE, DARC/DLINK/OBJDUMP and the core utility sources
exist. The source-linked tool-specific acceptance requirements and
remaining utility work are in TODO_USERSPACE.MD. Do not equate source
presence or a host build with native acceptance. LOGIN password-hash
migration, installation/recovery and clean native self-hosting are
release blockers. Manuals/SIXMD metadata are optional for execution.

## Toolchain and native self-hosting

Operator decision (2026-12-17): defer OpenBSD/Kerberos builds, tests
and deployments until the remaining compiler and CPU-model work is
complete. Retain the already accepted c118d416 installation there;
active development qualification uses the other hosts only.

GCC source consolidation `c118d416` was fast-forwarded into master
and published on 2026-12-17. All 1904 tracked files match the locally
qualified source tree; 81 target comparison files are identical and
396 focused SIMH cells pass. The root Makefile replaces the old build
and installation scripts; shared backend and archive helpers are
consolidated. `c118d416` cc1 is installed on Alpine, Basilisk,
Termux and Kerberos with the previous driver, tools and runtime
retained. Each
private build/install passes 81 exact target and 58 exact archive/
assembly comparisons; each retained-runtime and post-install replay
passes 81/81. On Alpine 32 ABI links/64 guest runs, math4 and both
stdio archive checks pass. Historical H1024 replay in both assembler
modes reproduces all 2048 objects, resident words, model ticks and
peak stacks; G462 has 454 exact assemblies and eight MD line-comment
changes with identical DAS objects. The earlier OpenBSD comparison
failure was only diagnostic path text; its 81 actual file hashes
match. Final native c118d416 builds and scoped cc1 acceptance pass
on all four hosts. No runtime promotion. The registered installation
test now uses the GCC root Makefile (pdp10-testkit d2419471); its
GCC-focused check passes, but the wider repository check has older
shared helper copies outside GCC. See pdp10-doc TOOLCHAIN/GCC-CLEANUP.MD.

- KA10 compiler preparation runs independently of the still-active
  KA10 emulator adaptation. Existing architecture and cost isolation
  tests extended (pdp10-testkit e681a32f); selection 162/24 rejections,
  24 pattern profiles, 32 PDP6 and 24 KA10 mixed-ABI guests PASS.
  Isolated KA10 HRRE sign-extension candidate 7a964101 on published
  ka10-integration branch, master c118d416 unchanged. 456 KA10 O2/Os
  profiles (114 sources, both integer ABIs), 432 unchanged and 24
  smaller, 48 SIMH guest runs PASS, 40 summed resident words saved
  with unchanged data/BSS; 252 control profiles exact. See
  GCC-KA10-HALFWORD.json and TOOLCHAIN/GCC-CLEANUP.MD. Timing and
  peak-stack acceptance deferred; no live installation or emulator
  modification. Evidence HOME/tmp/gcc-ka10-halfword.u4iDo3Iq.
  Follow-up adjacent extension elision d130ba8e on ka10-integration:
  336/336 detached context checks per compiler, 456 broad profiles
  unchanged, 12/64 historical packed profiles smaller, 24 SIMH runs
  PASS, additional 60 summed resident words with unchanged data/BSS.
  318/320 other-CPU controls byte-exact. Two pre-existing KL10 O0
  ICEs (packed-union-width put_3, both integer ABIs) confirmed on
  master and both KA10 candidates at pdp10_print_operand_address.
  Original KL10 O0 ICE repaired in isolated kl10-packed-access
  candidate 5cf51fb3 from c118d416: early packed physical accesses,
  full global word coordinates and raw DAS two-word literals.
  16 new extended guest profiles PASS on both SIMH/KLH10, including
  independent section-edge raw word guards; existing eight PASS
  (48 total runs). 360/384 controls byte-exact, prior 24 failures
  now assemble. Packed-convert 8 profiles PASS both models;
  packed-named 8 wrong-result profiles advance from fail_id 11
  (literal-only) to 13 (by-value argument), both models. Investigate
  extended BLKmode argument copy: resolved in 42ed0acc on
  kl10-packed-access. Reuse global word-to-9 and 18-to-9 conversions
  for byte-counted copies, preserving native 9-bit positions and
  full section addresses. All 48 global record profiles PASS both
  models (96 runs), including prior named failures and physical
  word/byte/halfword copies across section boundaries. 376/384
  controls byte-exact, only eight KL10 named profiles changed.
  All nine related suites now PASS. Testkit b0c153aa repairs the
  stale DAS -B invocation (-K) and DOBJ1A/2A reader; actual rejected
  magic was DOBJ2A, not DOBJ3. 17280 packed data relocations, 14472
  wide data words, 64 code relocation checks and 16/16 extreme/
  impossible displacement cases PASS. Source identity 1904 paths;
  81 canonical PDP6/base files exact, 32 ABI links and 64 guests
  PASS (45 rows each). Master fast-forwarded and pushed to 42ed0acc.
  Native cc1 42ed0acc published on Alpine, Basilisk and Android;
  all 81 canonical files exact per host, 81 live runtime files
  unchanged per host. Both remote builds: 1904 source paths and
  58 private runtime files exact. Global record 96 runs per host,
  144 linked/object/map artifacts exact across hosts. Previous cc1
  backups retained. Merge master into ka10-integration 15532948
  (published separately); 520 previous KA10 profiles byte-exact,
  336 RTL context checks and 96 KL10 guest runs PASS, 144 KL10
  artifacts identical to master. No KA10 timing/stack acceptance
  or optimization deployment, no emulator changes. OpenBSD deferred.
  Evidence HOME/tmp/gcc-kl10-native.wD5l6Yzj.
  KA10 is a full campaign comparable to PDP6 (~100+ justified
  commits, not a quota); correctness first, RAM then speed.
  Typed IBP whole-SET HLL candidate daf89dd2 on ka10-integration,
  Os only. Broad O1/O2 rejected for size growth. 1488/1506
  profiles reproduce expected code; 18 unsupported KCC inputs.
  14 Os profiles smaller, two equal-size changed; -80 summed
  object text words, unchanged data/BSS; 16 changed executable
  guest runs PASS, eight compile-only. 58428 broad/baseline
  synthetic pointer checks PASS; final Os assembly binds 9738.
  164/176 controls exact; 12 pre-existing base/PDP6 Os ICEs
  (increment/decrement-pointer and runtime-byte-pointer-diff,
  both ABIs) confirmed master and both candidates, invalid
  symbolic CONST AND in extract_insn. Fix before optimization.
  No timing/peak-stack acceptance or deployment. Evidence
  HOME/tmp/gcc-ka10-typed-size.4igkzczk.
  Symbolic narrow pointer coordinate ICE resolved in master
  805cbb5a: reuse local word36 decomposition, fold numeric Y,
  materialize remaining AND inputs. 36/72 focused profiles repaired
  (O1/O2/Os, base/PDP6, both ABIs); other 36 byte-identical,
  40 guest runs PASS, standard matrix 24/24 and canonical 81 exact.
  KA10 branch 796fe80a includes the fix; all 1488 supported
  prior profiles byte-exact, 18 KCC-only inputs remain unsupported,
  336 RTL checks PASS. Both branches published. Native cc1 805cbb5a
  installed on Basilisk and Android: each 1904 source paths, 81
  canonical files, 58 private runtime files, 72 pointer profiles,
  40 guests, 144 assembly/object hashes exact, all 81 live runtime
  files unchanged; prior binaries retained. Alpine remains 42ed0acc:
  candidate qualified, tool safety check blocked live publication.
  No bypass; no runtime, emulator, timing or OpenBSD changes.
  Evidence HOME/tmp/gcc-coordinate-native.qZ7yInDP.
  KA10 Os typed residual REG_EQUAL/CSE reuse b9b7900d published
  on ka10-integration. 251 sources/502 profiles: 478 exact, six
  unchanged unsupported diagnostics, 18 changed, 16 smaller
  (-326 object text words). 16 changed profiles pass both guests
  (32 runs), -306 linked resident words across 14 smaller passing
  profiles; 19476 typed-wrap checks, 16 companion guest profiles
  and 414 other CPU/optimization controls PASS/exact. Two KCC
  packed-tag-layout profiles (GCC no_test) return 2/fail_id 1
  on both compilers; exclude their 20-word saving from qualified
  totals. Packed-tag GCC failure fixed in master 6f388a23:
  propagate TYPE_PACKED to qualified variants in finish_struct.
  40 focused guest runs PASS, 81 canonical files exact, 12 existing
  matrix cells registered and PASS. KA10 branch c814613e includes
  repair, eight focused guest profiles PASS; corrected complete
  KA10 branch saves four linked words vs corrected master across
  both Os ABIs (not isolated CSE). All 16 previous qualified CSE
  profiles exact; 1976/2008 composite-reference profiles byte-exact,
  eight expected changes, 24 unsupported diagnostics exact. KL10
  96 guest runs PASS and 144 target artifacts exact. Both branches
  published. No timing, stack, runtime, emulator or live install.
  Installed GCC remains 805cbb5a on Basilisk/Android and 42ed0acc
  on Alpine. Evidence HOME/tmp/gcc-packed-tag.86WBQjw0.
  Prior CSE evidence HOME/tmp/gcc-ka10-residual.7feHOcHn.
  KA10 Os bounded frame EA rematerialization b0919093 published
  on ka10-integration. Reject residual expiry (+30 words/4 profiles)
  and unrestricted rematerialization (-106 net, four regressions).
  Separate reload shape and profitability; one set, at most three
  refs incl definition, original PDP6 policy unchanged. 260 sources
  incl nine exact Phase H fixtures; 520 profiles, 484 exact, six
  identical unsupported diagnostics, 30 changed, 20 smaller, ten
  equal size. All 60 guest runs PASS, -124 linked resident words,
  data/BSS unchanged. Other controls 680/690 exact; ten pre-existing
  KL10 ICEs confirmed master 6f388a23 and both candidates: eight
  packed-memory-home-v867 (expand_expr), two packed-param-array-v189
  O0 (packed word store). Fix before further optimization. No peak
  stack/timing qualification, runtime, emulator or live install.
  Evidence HOME/tmp/gcc-ka10-frame-remat-limited.Y01OrPnN.
  KL10 dynamic packed scalar coordinate repair 6f693252 published
  on master; combined KA10 7a5d319d published. Word-addressed
  roots with dynamic integral byte strides use physical slices
  before reload; exclude local-only even-position optimization.
  Two packed-param-array O0 ICEs fixed, all 8 profiles/16 guests
  PASS. Existing global record runner expanded: 112 guest runs
  each compiler, 144 prior artifacts exact, 168 exact between
  master and KA10. 696/720 controls exact (600 non-KL10); 2 fixed
  compile, 14 changed, eight pre-existing packed-memory-home ICEs.
  All 514 prior supported KA10 profiles exact, six unsupported
  diagnostics unchanged. Remaining: extended continuous aggregate
  pointer address of 54-bit record at bit 9 (eight ICEs); packed
  double words fail_id 1/return 1 across 8 SIMH profiles on both
  compilers; no claim of pass. Repair ABI/layout before more
  optimization. No runtime, emulator, timing or live installation.
  Evidence HOME/tmp/gcc-kl10-packed-home.6y2nctOb.
  KL10 physical D-format pair repair 0a86a26d on master,
  KA10 combined 21a476c5 published. Word-root fixed/dynamic
  packed double positions reuse physical pair/residual expansion.
  1104 controls: 1048 exact (all 920 non-KL10), 48 changed KL10,
  40 changed profiles/80 guests PASS, eight packed-param-pair
  link failures (undefined xblt) confirmed baseline and candidate.
  Eight packed-memory-home ICEs remain at same abort, continuous
  double fixture unchanged/unqualified. Existing record runner
  now includes double-words and pair-access, 144 guests per compiler
  PASS, 168 prior artifacts exact, 216 exact between compilers.
  81 canonical files exact, 514 prior KA10 outputs and six
  unsupported diagnostics exact. Fix XBLT emission/assembly and
  remaining continuous record pointer ABI before optimization.
  No runtime, emulator, timing or live installation. Evidence
  HOME/tmp/gcc-kl10-packed-double.hKaZrP4z.
  XBLT descriptor repair e9b99f16 master / 3eed54d3 KA10
  published: emit architectural word 020000000000, no DAS change.
  Eight former link failures pass both models, registered in record
  runner. 160 guest runs per compiler PASS, 216 prior artifacts
  exact, 240 exact between compilers. Four RTL checks PASS. 1104
  controls: 904 exact, 144 MD comments only/exact objects, 48
  descriptor-only, eight old ICE diagnostics exact. Five local-only
  frame fixtures use independent global pointer oracles in private
  copies: 40 profiles/80 guests PASS. KA10 468 exact assembly, 46
  comment-only/exact objects, six unsupported diagnostics exact.
  81 canonical files exact. Initial incorrect combined MD snapshot
  rejected, final combined source and build verified. No runtime,
  emulator, timing or install changes. Remaining continuous record
  pointer ABI and packed-memory-home ICEs next. Evidence HOME/tmp/gcc-kl10-xblt.djFQItdn.
  XBLT descriptor emission repaired in master e9b99f16, combined
  KA10 3eed54d3 published. Absolute 020000000000 EXTEND descriptor
  replaces undefined xblt literal symbol; DAS unchanged. All eight
  packed-param-pair link failures fixed, 16 guests PASS; existing
  RTL check 4/4 PASS. 1104 controls: 904 exact, 144 MD comments only
  with exact objects, 48 descriptor-only changes, eight old ICEs.
  Forty additional local native9 frame profiles link but fail local
  P/S/Y oracle before parameter path, not KL10 semantic passes.
  Registered 160 guests per compiler PASS, 216 prior artifacts
  exact, 240 exact between compilers. Final KA10 replay 468 exact
  assembly, 46 comments only/object exact, six unchanged unsupported
  diagnostics. 81 canonical files exact. Initial private combined
  MD copy lost KA10 patterns; corrected by applying only XBLT patch
  and rebuilding, erroneous results discarded. Remaining continuous
  record pointer ABI has priority. No DAS/runtime/emulator/timing
  or live install. Evidence HOME/tmp/gcc-kl10-xblt.djFQItdn.
  Extended continuous record ABI repaired in master b336380f,
  KA10 79fd50f8 published. Native9 OWGBP for continuous record
  pointers; named memory homes retain word origin, indirect roots
  retain slot and full 30-bit address. Original eight ICEs fixed.
  Aggregate return repair in expand_return (not emit_group_load):
  evaluate lvalue address once, share native9 physical origin and
  scalar slices, fixed slices for named/by-value word homes. Keep
  register return justification; no scratch record buffer. Simple
  indirect return passed first; broader by-value return needed
  word-home fix. Final all slots/array/nested/value/postincrement
  witness 8 profiles/16 guests PASS. Register four fixtures in
  existing runner: 224 guests per compiler PASS, 240 prior
  artifacts exact, 336 exact between branches, 81 canonical exact.
  1104 controls: 1072 exact (920 non-KL10), eight fixed, 24 changed;
  final 184 KL10 outputs exact vs earlier private ABI candidate.
  514 KA10 outputs/six unsupported diagnostics exact. Eight wide
  grid profiles unqualified (minimal-link missing memcpy on old
  and previous candidate, final outputs identical to candidate).
  Rebuild interacting extended objects exchanging continuous
  record pointers; no live runtime migration, compiler install,
  emulator or timing change. Evidence HOME/tmp/gcc-kl10-continuous.dlAl03G5.
  Extended partial wide packed field repair d3eca481 on master,
  KA10 e9db5a90 published. Existing freestanding libp10c
  resolves grid memcpy; all 8 baseline profiles fail raw word
  check 103. Reuse physical slices for packed 37..71-bit DI,
  dynamic byte/word coordinates and constructors; all 24 changed
  profiles (grid, field, transactions) PASS both models. 1104
  controls: 1080 exact (all 920 non-KL10), 24 changed. 514 KA10
  outputs/six unsupported diagnostics exact, 81 canonical exact.
  Expanded record runner 240 guests per compiler PASS, 336 prior
  artifacts exact, 360 exact between branches. Additional static
  bitfield initializer 8/8 profiles PASS; words/watch each 6/8.
  Four old unpacked 52-bit O0 profiles fail with exact baseline
  assembly and fail_id (194 native71, 162 raw72): generic DPB
  construction via HRRZ loses section. Fix before optimization.
  No runtime, emulator, timing or live install. Evidence
  HOME/tmp/gcc-kl10-wide-grid.evCZUsuB.
  Unpacked partial wide bitfields fixed: master 7e60d6bf / KA10
  6f00d6ee published. Seven expr.c lines admit actual 37..71-bit
  DI fields in unpacked extended records to existing physical
  coordinates. Four original O0 failures fixed; words/watch/static
  48 guests PASS. 1296 controls: 1280 exact, all 1080 non-KL10
  exact, 16 changed KL10 profiles pass both models. 514 KA10
  outputs and six expected diagnostics exact, 81 canonical exact.
  Registered 3 fixtures; both compilers 288 guests PASS, 360 prior
  artifacts unchanged, 432 exact between branches. No general
  extended qualification claim, runtime/emulator/timing/live install
  change. Evidence HOME/tmp/gcc-kl10-unpacked-wide.zEPneecH.
  Evidence HOME/tmp/gcc-narrow-coordinate.ooAto8Dq.
  Evidence HOME/tmp/gcc-kl10-consolidation.ilm1UveV and
  HOME/tmp/gcc-kl10-block.H1VxBDZV.
  Evidence HOME/tmp/gcc-kl10-indirect.ZSnGDcFg; prior KA10 extension
  evidence HOME/tmp/gcc-ka10-extension.rQRxwDem.

- Earlier three-host development GCC installation: GCC 9efa10c3 (build driver)
  and unchanged target compiler from da6f7709 installed on Alpine,
  Devuan and Termux. All 81 target files match the prior qualified
  compiler in 16 profiles; the old qualified runtime set is retained.
  Alpine cc1 SHA256:
  `abf681534b0efca9ed576f1cc4ff7bace1a7010069a170a55ec92e36ee4da7c1`.
  This earlier snapshot was not installed on OpenBSD; the subsequent
  fa78b6c1 installation below covers all four hosts. See pdp10-doc
  TOOLCHAIN/GCC-PDP6-O2-OPTIMIZATION.MD for historical host hashes.
- Earlier development GCC cc1 installation at
  `$PDP10_PREFIX/lib/gcc-lib/pdp10-dec-none/3.2/cc1`: SHA256
  `d2d5e34452879fcc1ac106e0785e20aa9d856f36737c8d4dbcec8cd698d6206c`. Published compiler
  source `9dad58d44091ad4e5810e6959685e2c6d9410fd8` (master verified). Clean full build
  on afefe202 with canonical source names, all 2048 H1024 object/cost
  profiles identical to the private candidate. G462 424 exact hashes
  plus 38 RTL-comment-only differences, all 38 DAS objects identical.
  Observer32, directed72, selected cross-CPU SIMH388 (GCC280/KCC108),
  staged library ABI32 links/64 guest runs, math4 and stdio archive
  checks pass. Installed reload8 passes. Other 9028 regular non-symlink
  prefix files unchanged. Previous cc1 preserved at
  `$HOME/tmp/gcc-clean-integration.qzgGikC9/cc1.previous`.
- All six original O2 stack targets met: Indirect Root 15 to 12
  (four profiles) and generic Fixed Parameter 43 to 41 (two). Against
  the previous installed reference, cumulative reductions are 3483/3487
  resident words, 9837236158/9835834297 model ticks and 195 summed peak
  stack words in nofold/legacy, without absolute per-profile losses
  or timing exceptions. O2 timing and Os stack ranks closed; Os size
  deficits26 (80/79 words), DI Roots equal-RAM speed deficit and
  lower-stack speed conflict remain diagnostic. O2 timing strict;
  bounded RAM exception exclusively Os with fixed pre-exception anchor.
  GCC consolidation manifest: `pdp10-testkit/manifests/GCC-CONSOLIDATION.json`,
  SHA256 `5bde20dfafa0c18a4350dd4b357168742fa2fb454b0940760ff9d103fc0669e4`.
  Private measurements: `$HOME/tmp/gcc-local-call-coordinate.S9GgMKBR`.
  Integration evidence: `$HOME/tmp/gcc-clean-integration.qzgGikC9`.
  Development release only. Independent KCC performance comparison,
  broader physical observations and full production/system release
  qualification remain separate. Existing runtime archives retained.
  Compiler/assembler defects take priority over other development.
- Live prefix: current host KCC, its canonical runtime and shared
  freestanding archives, P10RUN and its canonical backend entry points
  installed on 2026-12-15. GCC cc1 updated as above; GCC-specific math/stdio
  and raw72 archive migration is not qualified. The KCC/PDP-6 matrix
  was deliberately stopped after 45 PASS, zero FAIL and one interrupted
  cell. Live accounting and bounded SIMH/AAP smoke tests passed (4/4
  after installing the missing AAP batch executable). No full sweep.
  Evidence and stopped checkpoints: HOME/tmp/kcc-pdp6-sweep.fDhj0lV3;
  installation backup: HOME/tmp/kcc-p10run-install-backup.6Wt6ogYE.
- Native DLINK capacity: fresh 256K PDP-6 guest passed 14/14, including
  512/513 symbols, 16/17 archives and exact host/native KCPP DXR compare.
  Evidence `$HOME/tmp/native-dlink-guest.Kqb0YA`; use the current
  `test-daimos-native-dlink-capacity` target.
- Native object tool source ownership: daimos-tools now delegates its
  native DARC/DLINK/OBJDUMP build to DAIMOS/userland/Makefile; the old
  DOBJ1-only implementation and duplicate manuals are retired. All
  three DXRs and maps match the direct canonical builds byte for byte;
  DLINK matches the prior 14/14 guest-qualified image. See pdp10-doc
  TOOLCHAIN/DLINK-NATIVE-CAPACITY.MD. The native OVLPACK core remains
  independent; no new native guest qualification is implied.
- Common host tools have one source and installation owner:
  daimos-tools. Install it before building or installing DAIMOS.
  DAIMOS owns MKDTFS, MKAUXSTORE, CSIX and its OS-specific build
  helpers. The native DSH build uses installed SIXMD descriptor
  sources; all 35 old host source mirrors and three library mirrors
  are removed. D6BLOCK and the canonical C IMG2DPIC moved to
  daimos-tools. All 26 transferred/shared host executables match
  the former integrated build byte for byte. Isolated installation,
  ownership refusal/reinstall/uninstall, eight independent tool
  suites, DAIMOS host-tool regressions, SIXMD/DSH semantic checks,
  fresh PDP-6 96K disk image build and CLEAN D6FS pass.
  Standard-101 DSH is byte-identical (16301 initial VM words).
  The full image required a fresh private KCC native bootstrap
  because the live bootstrap still has obsolete filenames.
  The live prefix has not been migrated; install the new daimos-tools
  and current native KCC bootstrap before the next live DAIMOS build.
  See pdp10-doc TOOLCHAIN/HOST-TOOL-SOURCE-OWNERSHIP.MD.
  No fresh guest boot or four-host qualification is claimed.
- Native KCC: host phase/filename checks, native KPT fatal/refusal
  probes and DLINK capacity passed. Generation transition 4/6 probes
  passed before deliberate interruption; positive INSTALL/CMP/MAKE
  and final preservation not qualified. Full two-generation native
  self-hosting and clean rebuild remain open. See pdp10-doc
  KERNEL/SELFHOSTING.MD and TOOLCHAIN/KCC-NATIVE-SOURCE.MD.
- OVLPACK common core: host DAS resident/overlay output identical to
  prior reference; native core/adapter guest packed a test bundle
  identical to host and passed refusal/cleanup. Native DOBJ symbol
  frontend, manifest output, CLI and MAKE integration remain open.
  Current work is not installed or fully integrated self-hosting.
- Independent daimos-tools committed-source regression 8/8 PASS;
  DAIMOS-owned host CSIX separately PASS. Four external UTF-9 tests
  require explicit manual inputs; implementation unavailable.

## Testkits and repository consolidation

The coordinated 2026-12-15 checkpoint is not a full release sweep.
DAIMOS kernel/OS tests belong to daimos-testkit; standalone compiler,
assembler and CPU tests belong to pdp10-testkit. Use their own current
README/TODO and registries; do not duplicate campaign inventories here.
The current production consolidation includes pdp10-gcc; PDP-6/AAP,
KLH10, TS10 and SIMS repositories are excluded from further cleanup.
The production PDP-6/AAP deployment is complete on all four hosts
(source 5efbfda); see pdp10-doc HARDWARE/EMULATORS.MD.
This does not change CPU support or the use of installed emulators
for existing tests. The 15 common memory and string routines now have one maintained
source in KCC runtime/libc, shared by GCC native71/raw72 and DAIMOS.
The common archive has 20 members and 663 words (formerly 13 and 866).
The four memory members need 168 instead of the former DAIMOS 205
words. All 12 compiled memory and four string guest configurations,
eight selective native string member checks, both installed compiler
archive ABI checks, and fresh native KCC bootstrap builds pass in
the private prefix. Native MAKE/DLINK shrink with both compilers.
DAIMOS uses the installed common sources, retaining native archive
member names. No live installation or full system qualification
is implied. See TOOLCHAIN/PDP10-COMMON-FREESTANDING-LIBC.MD.
The subsequent compact strcmp member is 10 instead of 12 words;
native/raw72 common archives are 661/544 words. GCC Os preserves
string comparison calls; eleven codegen profiles and four native
Libhelp guest configurations pass. MAN/HELP use the common routine.
The PDP-6 native O2 inline strcpy store defect is corrected by
physical bit-interval comparison of local symbolic byte/word addresses.
The existing failing regression, 36 focused cells, eight storage-unit
alias cells, 150 expanded alias/volatile/string cells and 12 compiled
memory cells pass. All 100 GCC userspace DXRs match the preceding
build byte for byte. Historical performance replay remains open; see
GCC TODO.md and TOOLCHAIN/PDP10-COMMON-FREESTANDING-LIBC.MD.
GCC fa78b6c1/KCC 6a5aede and the common 661/544-word archives
are installed on Alpine, Basilisk, Termux and Kerberos (OpenBSD
octeon). All three secondary hosts reproduce all 81 target comparison
files before and after installation. Both archive ABI tests pass
on all four; the 14-file native bootstrap is installed and all five
DXRs validated. Kerberos: native staged and installed common manifest
99/99, installed tree 232 files/links, cc1 SHA256
40e7ca6a803955cdab3887724abf8a443f72e924c16e9d2026a5f733dad60e4e.
Prior files backed up. Evidence on Kerberos:
HOME/tmp/gcc-four-host-install.hHMHDnm8. The scoped four-host
development installation is complete; full self-host and system
qualification remain separate. SIMS master bbfa0e9 integrates the
Kerberos history and consolidated build. Dynamic installations and
register checks pass for all eleven default targets on all four
hosts; Kerberos retains its earlier dynamic build with linker
warnings. Its five static PDP builds pass in a separate prefix.
SIMS consolidation is closed; further IBM 7090 diagnostic
qualification and Kerberos warning elimination are not backlog items.
See pdp10-doc HARDWARE/EMULATORS.MD for the scoped acceptance.
The current native string and LOGDRAIN parser migration (3cbe0a88)
passes 100 regular DXR builds with each compiler; 93 per compiler
remain byte-identical to the original reference. Seven programs
including the preceding MAN/HELP change save 356/396 words in
aggregate (GCC/KCC). Extended LOGIN, MAKE recursion, SORT output
including duplicates, and LOGDRAIN guest checks pass. LOGIN also
rejects overlong credentials; LOGDRAIN rejects out-of-range numbers.
The earlier native-linked-exec failure is resolved by allocator
source 6b35ff89: a one-word realloc growth into an adjacent free
block overwrote its next field with the new size before reading it.
Preserve next before storing the overlapping size. Original host
fixture now fails at the link assertion under O0; corrected O0/O2
host and real-BRK GCC Os allocator guest pass. Native-tools passes
all seven probes with DARC/DLINK status checks and linked execution.
Both 100-DXR builds pass. MAKE/DLINK sizes unchanged under GCC,
two words larger each under KCC; other 98 DXRs per compiler match.
Evidence HOME/tmp/toolchain-deployment.R4SLel0p/userspace/realloc-overlap.
The common parser migration is a separate qualification.
The completed function comparison (pdp10-doc
TOOLCHAIN/GCC-KCC-USERSPACE-COMPARISON.MD) covers 233 object
pairs, 198 distinct, 1020 matched emitted functions: GCC smaller
937, equal 37, KCC smaller 46 by direct instruction words.
Stack entry reservations are lower bounds; runtime and peak stack
are not measured by this inventory. Continue libc consolidation
before pursuing these separate GCC optimization leads.

TS10 source `899467fba2a7652516fb8c567f17302383e460bb`: consolidated root
Makefile, 213 tracked files, no versioned filenames or empty
directories. Four identical-source host builds (Alpine and Debian
x86-64, OpenBSD MIPS64, Android/Termux AArch64) pass -O3 -Wall -Wextra
-Werror with zero compiler/linker warnings. Private install, bare
quit and tape dump pass on all four. KS10 batch build, ten assembly
regression runs and byte-swap tests pass. The qualified KS batch
adapter is now installed. Qualified ts10 and dump10 are also installed
in PDP10_PREFIX on all four hosts; installed-file comparison and bare
quit pass. Full CPU/device/OS qualification and the known configured
KS10 shutdown failure remain open. See pdp10-doc
HARDWARE/EMULATORS.MD. Evidence HOME/tmp/ts10-port.V8hNjdry.

Latest focused qualification (2026-12-15):

- P10RUN: restored SIMH step/time expiry refusal lost in the earlier
  host-tool consolidation. daimos-tools now owns the single source.
  Existing source-linked DLINK/P10RUN matrix passes on both; actual
  PDP-6 SIMH completed GO and one-step refusal pass. Corrected runner
  now installed with canonical backend entry points; no full backend
  sweep. Evidence
  HOME/tmp/extern-expiry-review.p3ChymlX.
- AAP direct hardware reference: 364 instruction probes PASS; all 34
  batch groups / 2900 cases PASS with original and shared oracles on
  actual APR pulse observations. No production trace restored. Direct
  observer repeatability 60 executions PASS; BLT overlap run-id 100/100.
  Other older console/exception roots remain to be qualified.
  The detailed Type 166 reference now exports 552 checked IT0-to-IT0
  samples (52 opcodes), including all eight long floating encodings
  and 156 new cases for the 25 previously unmatched candidate slots.
  All 396 prior sample fields reproduce; the 156 new exact-baseline
  assertions pass. PC and selected memory results are now checked.
  Source TSV in daimos-tools, not yet installed. All 355 candidates in
  the PDP6 projection have some bounded timing evidence, including
  historical audits. This is not full ISA/operand qualification; the
  architectural inventory review and special domains remain open.
  Independent SIMH STEP replay of all 552 reference rows PASS (52
  opcodes). Existing FAM/FDV address and seed sweeps PASS 1920+640
  cases per AAP/SIMH backend, including both ACs, memory and flags;
  zero disagreements. Exact binary and table identities are recorded
  in the inventory. No new timing claim or production installation.
  EA/word-address/transfer/word regressions: 83849 current intervals,
  26853 FT0 stages, and 14542 older formula rows checked, all exact.
  UUO 000-077 dispatch: 3456 AAP cases, six fixed EA forms, three
  memory configurations (executive and user RLR=0/1, PR=0), all exact
  repeat. 1152 relocated store guards and 384 relocated pointer guards.
  SIMH defect: 93 user/relocated low UUOs misaddressed 040/041.
  PDP6-only page_lookup now inhibits relocation during EX ILL OP;
  reset clears illegal-operation/UUO latches. Candidate register
  sanity and 3456/3456 trap + 552/552 ordinary semantic replay PASS.
  Separate pdp6-traps.tsv records vector-read request and JSR
  completion, not handler time. All earlier rows unchanged.
  APR fault reference: 56 protection/NXM cases (24 direct MOVE/MOVEM,
  8 instruction fetch, 12 single-indirect MOVE and 12 AOS RMW), user
  relocation included, all exact repeat and SIMH replay PASS.
  AAP NXM write bus release fixed; SIMH PDP6 protected-read PC,
  NXM completion and protected indirect PI delivery corrected.
  All 552 ordinary and 3456 UUO rows unchanged on AAP and pass current
  SIMH candidate replay. pdp6-faults.tsv records request/fault/PI/
  actual handler-entry intervals, not a fixed number of IT0 pulses.
  PI reference: 165 exact AAP CONO PI/JEN cases (159 distinct), all
  seven channels, selected contention and holds, disabled PI and
  seeded single/nested JEN hold release. SIMH PDP6 CONO posting now
  masks held requests (24/105 PIR mismatches fixed); 165/165 PI and
  4064/4064 earlier semantic replays PASS. pdp6-pi.tsv records fixed
  request/accept/handler and JEN intervals. No AAP change this step.
  PI sequences: 126 exact AAP/SIMH cases, all 21 higher/lower pairs,
  three memory configurations, actual nested L/H/H and deferred H/L
  guest CONO/JEN histories with no seeded holds. All 4229 earlier rows
  unchanged and pass SIMH; 4355 current semantic outcomes. Separate
  pdp6-pi-sequences.tsv. User PI return: 42 exact AAP/SIMH cases,
  all seven channels, three memory configurations, RLR=0/1 PR=0,
  pending software request, physical JSR, indirect JENF and resumed
  MOVEI; pdp6-pi-user.tsv. Device PI: 42 exact AAP/SIMH PTR/PTP
  ready-flag requests via real IOBus callbacks, all seven channels,
  three memory configurations, CONO/CONSO/CONO/JEN; pdp6-pi-devices.tsv.
  Transfer PI: 42 exact single-byte PTR/PTP cases through actual service
  callbacks and DATAI/DATAO, controlled IT0 completion; SIMH attached
  tape data and semantic replay PASS. pdp6-pi-transfers.tsv. PI block:
  84 exact AAP/SIMH BLKI/BLKO cases, seven channels, three memory modes,
  count overflow selects odd vector; actual byte transfer. PDP6 SIMH
  PTR false EOF completion fixed; register sanity PASS; pdp6-pi-block.tsv.
  Ordinary I/O: 288 exact AAP/SIMH cases, all eight functions, four
  memory configurations, six EA forms, executive PI disabled, both
  block/skip outcomes and actual byte transfer; pdp6-io.tsv.
  User I/O traps: 576 exact AAP/SIMH cases, both paper tape devices,
  all functions and six EA forms, three memory configurations,
  RLR=0/1; pdp6-io-traps.tsv. Permitted user I/O: 576 exact AAP/SIMH
  cases, four memory configurations, RLR=0/1, seeded permission,
  relocated data guards; pdp6-io-user.tsv. Attached-device user traps:
  576 exact AAP/SIMH cases, same architectural rows as detached traps,
  additional operand/device/actual tape checks; pdp6-io-attached-traps.tsv.
  Competing device PI: 147 exact AAP/SIMH cases, all 49 PTR/PTP
  channel pairs, three memory configurations, real ready requests
  before guest PI enable; shared-channel acknowledgment or priority
  order and JEN. pdp6-pi-contention.tsv; 6728 current semantic outcomes.
  APR CONO permission: DEC F-67 (166), Sep 1965, figures 4-13/8-5
  establish IOB20 set, IOB21 clear. AAP C candidate corrects the
  reversal; SIMH already agrees. All 24 snapshots match, 18
  no-bit/single-bit cases qualified, six combined-mask model-only.
  The recovered original part3 fragment (74 words, 04210 to 04307)
  still passes JRSTF, JSR linkage and I/O-reset. DEC 1964/Stanford
  1973 documentation differs; physical variant and simultaneous
  set/clear priority unqualified. FPGA PDP6 APR now uses the same
  assignment; actual Verilator CPA signal test 12/16 before, 16/16
  after and on registered replay. Eight distinct permission states
  plus eight reset/restore/status controls; two combined masks model
  only. No full RTL guest execution or hardware qualification.
  Full reference replay PASS; no emulator installation. Binary tape regression: 24 AAP/SIMH cases, two complete words
  or all incomplete second-word lengths, ignored unmarked bytes,
  binary punch output. Binary resume PI BLKI: 252 exact semantic
  AAP/SIMH cases, all six split lengths, seven channels, three AAP
  memory modes and both block count outcomes. PDP6 SIMH retains
  partial word/count across EOF and reactivates busy attachment;
  register sanity PASS. Binary PI streams: 126 AAP/SIMH cases,
  PTR BLKI/PTP BLKO, 2/3/6 transfers, all seven channels and three
  AAP memory modes, final overflow handler masks channel and JEN;
  actual tape data and buffer guards PASS. Binary reader cancellation:
  36 AAP/SIMH cases, all six partial lengths, CONO PTR clear or
  APR I/O reset; new full word unaffected. All 6728 timing rows
  unchanged and pass; 439 additional semantic tests (7167 total).
  Evidence HOME/tmp/pdp6-binary-stream.Fz34CSqW, inventory
  binary_stream_regression, binary_abort_regression and earlier
  historical/user-IOT/binary regressions. No new emulator change.
  APR no-PI: all 84 fixed AAP/SIMH cases match including PIR;
  28 NXMSTOP architectural stop snapshots (not manual continuation).
  PDP6 SIMH APR request generation independent of PI enable, PIR
  latches enabled bus requests outside PI cycles, excludes holds,
  acknowledges successful even-vector I/O. External latch: 126
  AAP/SIMH cases, both devices, seven channels, three AAP modes,
  masked from start versus withdrawal and subsequent masking of
  latched request before PI enable. 147 contention cases pass with
  AAP-confirmed lower request retained at first handler entry.
  NXMSTOP with active PI: 80 exact AAP/SIMH stop snapshots,
  including 24 second/third indirect-read failures and seeded
  channel-1 hold/channel-7 pending variants. No emulator change.
  Normal deep indirect faults: 72 exact AAP/SIMH cases, MOVE at
  depths 2/3/4, protection/NXM, PI off/on, relocation guards.
  Initial SIMH AC0 setup corrected; no production emulator change.
  Handler NXM: 441 exact AAP/SIMH cases, all 49 ordered channel
  pairs, three memory configurations, MOVE/indirect MOVE/AOS.
  APR nests or defers; original and final linkage, JEN and holds
  verified. Early indirect fault recovery advances guest saved PC.
  Same-channel cases (63) defer until JEN; guest vector replacement
  preserves both linkages. All 378 earlier rows and 18 prior exports
  unchanged; full reference SIMH replay passes. No production emulator
  change. Handler UUO: 1344 AAP/SIMH cases, all 64 standard direct
  UUO encodings, seven channels, three memory configurations.
  JRSTF preserves the outer hold; JEN releases it; both linkages
  and F3 checked. Exact repeated AAP intervals, all 19 earlier
  reference exports unchanged; full SIMH reference replay passes.
  6728 timing rows unchanged; 2604 additional cases, 9332 qualified
  outcomes plus six model-only permission snapshots. Evidence
  HOME/tmp/pdp6-same-channel.jOutEJs5, HOME/tmp/pdp6-handler-uuo.LsThm5II,
  HOME/tmp/pdp6-permission-history.4VaS5W8j, inventory handler_fault_regression,
  handler_uuo_regression and apr_permission_regression. Consolidated
  sources: pdp6 893b866, sims b617d10, fpdpga 17611c0, daimos-tools
  450f61e, pdp10-testkit e7ad53a5. Private Alpine rebuilds and
  full reference replay PASS, 20/20 exports exact, 11 backend cases
  and 16 RTL signal cases PASS (committed shared RTL). Prior 96KW
  full system media cloned privately: nine runtime probes PASS,
  orderly HALT, D6FS CLEAN. Evidence HOME/tmp/pdp6-consolidation.ciWVYVFF.
  Five repositories published; fpdpga 17611c0 remains local because
  the upstream remote denies write access. Native Alpine, Basilisk
  and Android deployments complete (28/22/29 files); post-install
  reference and 11 backend cases PASS on each. Basilisk panel PASS;
  publication uses doas -n, preserving the root-owned reference
  directory's owner, group and mode. Use doas on Basilisk.
  Android updates the obsolete p10run to
  committed daimos-tools 450f61e; no other-backend acceptance claimed.
  Missing historical reference tables restored from committed data.
  Evidence HOME/tmp/pdp6-deployment.d3kniwNB; Kerberos deferred.
  Manual memory continuation, arbitrary deeper/indexed chains,
  indexed/indirect or recursively nested UUO traps, other RMW, arbitrary arrival phases,
  transport-completion contention, other devices, deeper PI nesting,
  simultaneous APR CONO masks, physical variants, early DATAI and transport errors
  remain open.
  The existing
  broad-coverage gate's renamed evidence paths are repaired; 18/19
  criteria resolved, strict gate remains closed.
- P10PERF KS10: canonical module, paging, DSKFA, TIMEX, class observer
  and batch regressions passed in their respective models; no new
  physical calibration. KA10/KI10 72 guest checks, PDP-6/KL10 profiling
  and shared backend 88/88 passed. Both Icarus and Verilator now use
  Alpine system packages. Three GCC-dependent P10PERF roots remain
  for coordinated naming work. See pdp10-doc TOOLCHAIN/P10PERF.MD.
- GCC-KA10 integration starts with P10PERF, using one non-interleaved
  MA10 (1000 ns cycle, 550 ns read, 200 ns write) and KM10 fast ACs.
  The source model shares MA10 access/bank timing across address and
  283 scalar opcode paths, including nominal read/pause/write, all
  halfword and Boolean forms, arithmetic comparisons/jumps and bit
  tests. Corrected PCjs HRRES sign extension in the preceding stage.
  All 39 PCjs and 14 SIMH KA10 guest runs, 77520 new scalar/address
  replay combinations, the reference CLI and PDP-6 aggregate
  regression pass. Source only, not installed. The consolidated ASM
  inventory (four hosts, TENEX and ITS) has 585 lexical candidates and
  all 358 regular KA10 opcode slots: 283 shared scalar stages, 68
  restricted nominal and seven unpriced. The 75 remaining regular
  slots, I/O, JRST/JFCL, UUO and special hardware domains are tracked in
  pdp10-testkit/manifests/P10PERF-KA10-ASM-INVENTORY.json. Macro/raw
  encoding reachability is not complete. Full memory and stack
  observation and cross-instruction timing remain open. After the
  Type 166 reference work, integrate AAP KA10 Verilog with MA10 timing
  (original testbench uses Type 161C) before completing the remaining
  nominal KA10 stages. Use SIMH as functional reference and PCjs as
  third emulator, before GCC KA10 costs and optimization. See pdp10-doc TOOLCHAIN/P10PERF-KA10-DYNAMIC.MD.
- FPDPGA KA10 RTL batch (base 1b5abfe, IA/S1/ET0A/SCSR corrected): explicit
  ka10-rtl backend, native 161C and experimental single-bank MA10
  builds installed and smoke-tested on Charybdis and Basilisk.
  Initial five assembly fixtures and four stop/error controls per host
  established 521 fixture intervals per memory model. The
  experimental 20 ns MA10 model separates T5-T6/T7 phases and
  nominal bank turnaround. Actual fetch acceptance intervals are
  separately accumulated from IT0; the five fixture totals agree
  across both hosts. Updated models and adapter installed and smoke
  tested on both. Isolated nearest-rounding experiment improves
  aggregate DEC timing agreement but is not adopted. Isolated 5 ns
  replay on both hosts reproduces all 521 fixture intervals/readbacks
  and identical event streams; native 5 ns pulse primitives worsen
  timing agreement, preserving 20 ns PA/DCD edge separation largely
  restores it. Neither finer-clock build is adopted or installed.
  DEC-10-HMBB-D schematic IA p.83 confirms AT2-to-AT3 B311 1S30
  at 165 ns, not the original RTL 90 ns. Corrected a_dly2;
  both 161C and MA10 regressions pass on both hosts and both
  corrected artifacts are installed and smoke-tested. MA10 indexed
  and chained fixture fetch totals increase by four ticks each.
  DEC-10-HMBB-D S1 p.122: corrected DST7-to-ST1A and B311 1R13
  ST1A-to-ST9 delay. Added bounded IBP/IDIVI/BLT admission and six
  fixtures in the existing testkit. Eleven fixtures (556 intervals)
  and four stop/error controls pass per memory model on both hosts;
  corrected artifacts installed and divide-zero smoke tests pass.
  DEC-10-HMBB-D E p.72 and SCSR p.128: restore ET0A amplifier,
  direct SCT0 for SC SBR and separate 140 ns left-shift delay;
  correct the unused ET0 DEL A source. Added bounded shift and
  byte opcode admission, reusing nominal PCjs byte fixtures.
  Fourteen fixtures (588 intervals per memory model) plus four
  stop/error controls pass on both hosts, installed shift checks
  pass, nominal PCjs division/byte/BLT regression unchanged.
  SCSR B312 adjustments describe complete loop periods, not bare
  delay lines. Correct nominal 50 MHz loops from 180/480 ns to
  160/280 ns (ROT / consecutive MUL transitions); generator adds
  dly120ns. The 1970 handwritten 154/190 ns settings are not adopted.
  Added bounded multiply opcodes 220/221/225 and a loop fixture.
  Fifteen fixtures (601 intervals per memory model) plus four
  stop/error controls pass on both hosts, installed loop checks pass.
  SCC1/SCC2 pp.126-127: corrected seven SC/SCAD ET0 source terms
  to ET0A/ET0C, sharing the equivalent 50 MHz amplifier pulse.
  All 15 fixtures and four stop/error controls pass per memory
  model on both hosts; all 601 per-instruction intervals per
  model and MA10 fetch aggregates unchanged from prior results.
  Both corrected builds installed and loop smoke tests pass.
  ARC1/ARC2, AD1, ARF, BR1, MQ1 and PC1: corrected related
  AR/BR/MQ, adder, flags and PC terms to ET0C/D/H together;
  shared equivalent amplifier pulse, no added state.
  All 15 fixtures and four stop/error controls pass per
  host/model, all 601 IT0 intervals per model and MA10
  fetch aggregates remain identical. Both models installed
  and loop smoke tests pass. No expansion of opcode admission.
  BTMP/BYTE/DSDV/EX/CPA: mapped confirmed ET0B/E/F and ET0A
  terms, sharing the equivalent digital amplifier pulse.
  Five prior MA10 fetch sums change by 1/2/6/2/3 ticks;
  all prior readbacks agree. Reused the nominal stack fixture
  and admitted PUSHJ/PUSH/POP/POPJ/ANDI/HRLI. Sixteen fixtures
  (611 intervals per model) and four stop/error controls pass
  per host/model, installed stack checks pass, PCjs stack agrees.
  E/S1/JFFO and related data/control drawings: restored parallel
  ET1A/B/C and ET2A/B/C outputs, ET2B DEL source and JFFO store
  path, with associated register/adder/control terms. Five prior
  MA10 fetch totals change by 2/4/2/1/5 ticks. Reused control
  and division-mode fixtures; admitted JFFO/JSA/JRA/IDIV/DIVI.
  Eighteen fixtures (632 intervals per model) and four stop/error
  controls pass per host/model, installed control checks pass,
  nominal PCjs control and division/byte/BLT regressions pass.
  Halfword/Boolean: shared the existing DEC oracle and nominal
  matrix generator; all 128 opcodes pass with core and fast E
  (256 cases, 512 checked result words per model). Admitted the
  full 400-577 ranges, no CPU RTL change. Twenty-two fixtures
  (2424 intervals per model) and four stop/error controls pass
  per host/model, installed four-matrix checks pass, full nominal
  PCjs core regression passes. Previous fixture totals unchanged.
  Compare/test: reused the existing DEC condition oracle and
  nominal matrix, 114 new opcode values (306 admitted total),
  556 cases and 1112 checked words per model. Charybdis: 32 guests
  (6594 intervals per model) plus four stop/error controls pass,
  all prior 2424 individual intervals unchanged, full nominal PCjs
  core regression passes. Both local models installed; all ten new
  matrix guests pass after installation.
  NRNL p.108: corrected NR ROUND sticky/sign OR gate, resolving
  FADR half-step error. Shared two floating guests and added six
  signed rounding boundaries. Nine more opcodes admitted (315 total).
  Charybdis: 35 guests, 6641 intervals/model, four stop/error controls
  pass; all 6594 prior timing records unchanged. Both models installed
  and all three floating guests pass after installation. Nominal PCjs
  floating regression passes unchanged.
  Ordinary floating modes: all 28 non-long FAD/FSB/FMP/FDV
  opcodes pass with core and fast E (56 cases, 112 checked words).
  Admitted 20 additional values (335 total), no CPU RTL change.
  Charybdis: 37 guests, 7033 intervals/model and four stop/error
  controls pass; all 6641 prior timing records unchanged. Both
  models installed; both floating mode guests pass after install.
  Long/legacy float: UFA/DFN/FADL/FSBL/FMPL/FDVL pass with core
  and fast E (12 cases, 36 checked words); six more opcode values
  admitted (341 total, all 35 floating opcodes have witnesses).
  Charybdis: 39 guests, 7141 intervals/model and four stop/error
  controls pass; all 7033 prior timing records unchanged. Both
  models installed; both new guests pass after install.
  Floating pulses: ARI/SCC2/NRNL/FPFM confirm six distributed
  sources, including ET0 DEL A for regular FDV exponent setup.
  FDV p.77 confirms FDT1 DEL branches on AD0, not AR0; fixed
  pre-existing FDVL 1/3 quotient/remainder error. Added shared
  nonzero-remainder FDVL, DFN and FMPL guests with core/fast E.
  Charybdis: 41 guests, 7195 intervals/model and four stop/error
  controls pass; 33 prior guests timing-identical, six floating
  guests change, all previous readbacks unchanged. Both corrected
  models installed; both new guests pass after install. 341 opcodes.
  Floating flags: four independent exact/overflow/underflow/
  divide-zero guests check OV/FOV/FXU/DCK via JSP and selective
  FOV branch/clear via JFCL 1. Both models agree with SIMH.
  Admitted JSP/JFCL (343 opcode values); no CPU RTL change.
  Charybdis: 45 guests, 7267 intervals/model and four stop/error
  controls pass; all 7195 prior timing records unchanged. Both
  models installed; all four flag guests pass after install.
  JRSTF/JFCL: all 16 initial arithmetic flag patterns crossed
  with all 16 JFCL masks (256 cases, 1024 checked words/model).
  SIMH agrees with both models; admitted JRST AC=2, no CPU RTL
  change, 343 opcode values unchanged. Charybdis: 61 guests,
  12131 intervals/model and four stop/error controls pass;
  all 7267 prior timing records unchanged. Both models installed;
  all sixteen new guests pass after install.
  PDL alarm: PUSH/PUSHJ/POP/POPJ normal and wrapping counts,
  CPA status via CONI 0 and clear via CONO 0,400000; eight guests,
  56 checked words agree with SIMH per model. Admitted opcode 700
  AC=4/5 only (344 values total), no CPU RTL change. APR DATAI and
  PI CONI rejection tested. Charybdis: 69 guests, 12385 intervals
  per model and six stop/error controls pass; all 12131 prior
  timing records unchanged. Both models installed; all eight
  alarm guests pass after install. Interrupt delivery and other
  APR control words remain unqualified.
  PI control/status: eight CONO/CONI words pass with SIMH and
  both models; admitted PI opcode 700 AC=12/13 decimal alongside
  APR, 344 opcode values unchanged. Actual PI dispatch witness
  passes SIMH; initial RTL observer rejects vector fetch (MA10)
  or vector JSR (161C). Explicitly reject unqualified dispatch
  before emitting a successful timing report. Charybdis: 70 guests,
  12425 intervals/model and seven stop/error controls pass; all
  12385 prior timing records unchanged. Both guarded models
  installed; PI control and dispatch rejection pass after install.
  No CPU RTL change; vector/return boundary accounting remains open.
  Initial-fetch PI dispatch: isolated traces confirm abandoned PC
  fetch, vector JSR and JRST 10 resume without CPU RTL change.
  Observer excludes abandoned fetch from instruction budget and
  ordinary aggregates; separate PI ENTRY/FETCH timing records
  preserve entry overhead. All seven software-request channels
  pass saved-PC/PIH/exactly-once witnesses against SIMH. Admit
  restricted vector JSR (345 opcode values), JRST 10 with PIH.
  Charybdis: 78 guests, 12584 ordinary intervals/model plus
  12 stop/error controls pass; all 12425 prior records unchanged.
  Adapter and both models installed; all eight PI witnesses and
  three budget controls pass after install. Nested/simultaneous
  requests, CPA delivery, alternate vectors and interrupted
  BLT/address chains remain unqualified.
  PI priority: simultaneous requests on channels 1-7 and nested
  4/1 with deferred 7 pass against SIMH (36 words, ten entries).
  Fixed observer false stall when pending=0 and discarded=1
  after startup threshold; original timeout bound unchanged.
  Charybdis: 80 guests, 12741 ordinary intervals/model plus
  12 stop/error controls pass; all 12584 previous timing records,
  PI records and readbacks unchanged. Both models installed;
  both new witnesses pass after install. 345 opcodes unchanged.
  CPU RTL unchanged. Other nesting/arrival cases, CPA delivery,
  alternate vectors and interrupted BLT/address chains remain open.
  CPA delivery: PDL/OV/FOV interrupts on channels 3/2/6 pass
  saved-PC, APR flag/clear, PIH and exactly-once resume witnesses
  against SIMH (21 words/model). Charybdis: 83 guests, 12838
  ordinary intervals/model plus 12 stop/error controls pass on
  installed models; all 12741 previous timing/PI records and
  readbacks unchanged. No CPU/observer/adapter or install change.
  Other CPA sources and masked/repeated/mixed requests remain open.
  CPA NXM/clock: real absent-bank read/write on channel 5 and
  actual 60 Hz flag with deferred enable on channel 4 pass both
  models and common SIMH checks. SIMH post-clear clock flag can
  be set; RTL raw clear checked separately. Charybdis: 86 guests,
  19651 MA10 / 15287 161C intervals plus 12 stop/error controls
  pass on installed models; all 12838 prior records unchanged.
  No CPU/observer/adapter or install change; 345 opcodes unchanged.
  Memory protection, direct enabled-clock arrival and other CPA
  cases remain open.
  User mode/protection: five guests pass lower read/write protection,
  lower PR/RL relocation and upper PRB/RLB writable/read-only data.
  DEC-10-HGAA-D p.2-80 permits saved fault PC or successor; SIMH
  read abort saves successor, RTL fault PC, separate exact checks.
  MA10 observer validates translated lower-segment fetch address;
  admit APR DATAO and JRST 1 (345 opcode values unchanged).
  Charybdis: 91 guests, 19806 MA10 / 15442 161C ordinary intervals,
  12 stop/error controls pass; all 19651/15287 prior records unchanged.
  Both models installed, all five new guests pass after install.
  No CPU RTL change. User return/JEN, upper code, instruction fetch
  fault and other protection boundaries remain open.
  JEN: identity and relocated user return after PDL interrupt;
  restored flags, PC and exactly-once resume, subsequent protected
  write reuses same channel. Both models agree with SIMH (16 words).
  Admit executive JEN with PIH; reject JEN without PIH, also restrict
  JRST 10 to executive mode. Charybdis: 93 guests, 19923 MA10 /
  15559 161C intervals and 13 stop/error controls pass; all prior
  19806/15442 intervals, PI records and readbacks unchanged.
  Both models installed, both new guests pass after install.
  345 opcodes unchanged, no CPU RTL change. User I/O, upper code,
  instruction fetch faults and other JEN forms remain open.
  Basilisk online again: both native candidates rebuilt from identical
  current sources with Verilator 5.048. All 93 guests, 19923 MA10 /
  15559 161C intervals and 13 stop/error controls pass; all interval,
  PI, fetch, stop and result records exactly match Charybdis.
  System-wide installation completed via doas -n. Both models and
  adapter byte-identical to qualified candidates; full post-install
  93-guest/13-control regression passes per model, all timing and
  readback records unchanged. Previous installation backed up.
  Clean Basilisk checkouts retained.
  User I/O: identity/relocated APR CONO/CONI, executive UIO grant,
  user clear and forbidden self-regrant pass with SIMH (14 words).
  Charybdis raw traces of unprivileged CONI/CONO/HALT monitor UUO
  match SIMH (15 words/model); qualified observer rejects these traps
  explicitly, UUO timing remains open. Both hosts: 95 guests,
  20040 MA10 / 15676 161C intervals and 16 stop/error controls pass;
  all prior 19923/15559 records unchanged, cross-host exact match.
  Both models installed on both hosts (Basilisk doas -n), both new
  positive and three rejection cases pass after install. 345 opcodes
  unchanged, no CPU RTL change. UUO timing and other privileges open.
  Monitor UUO: direct unprivileged APR CONI/CONO/HALT via physical
  040/041 JSR and JRSTF user return pass against SIMH (22 words).
  Separate UUO ENTRY/FETCH records; charge trap and vector slots
  to budget, exclude trap from ordinary aggregates. Both hosts:
  99 guests, 20142 MA10 / 15778 161C ordinary intervals, five UUO
  entries/model and 18 stop/error controls pass; prior 20040/15676
  records unchanged, cross-host exact match. Both models and adapter
  installed on both hosts; all four UUO guests and five controls
  pass after install with identical records. No CPU RTL change,
  345 opcodes unchanged. Other UUOs, relocated return, alternate
  vectors and indirect/indexed trap initiation remain open.
  Local UUO: all 001-037 direct opcodes in executive and relocated
  user mode, JSR vector and JRSTF return pass (124 words/model).
  Reuse UUO timing records with relocated user vector fetch. BLT
  watchdog now bounds no-progress time and word iterations, retaining
  original IT0 interval. Both hosts: 101 guests, 20658 MA10 /
  16294 161C ordinary intervals, 18 controls pass; all prior
  20142/15778 timing records unchanged, cross-host exact match.
  Both models and adapters installed; both new guests pass after
  install. 376 admitted values; 16 of octal 130-677 remain unadmitted
  (including reserved forms). No CPU RTL change. Other monitor
  UUOs, relocated monitor return, interrupted BLT and addressing open.
  PCjs functional qualification requested: diagnostic 112-guest
  matrix initially 72 PASS, 38 FAIL, 2 NXM configuration deferred.
  UFA/DFN implemented in PCjs; negative-unit UFA SIMH defect fixed
  (minus one plus minus one previously returned zero). Shared
  registered float regression includes 84 result words/emulator.
  Both hosts corrected SIMH and PCjs installed, post-install tests
  pass. SIMH full prior RTL regressions pass with unchanged records:
  Charybdis 101 guests, Basilisk 112, 18 controls each/model.
  Integer RTL expansion (13 additional opcodes) still only installed
  on Basilisk. PCjs FADL/FSBL/FMPL/FDVL implemented; SIMH KA long
  negative-half normalization corrected against the NRNL logic.
  All 40 focused SIMH/PCjs/MA10/161C guest runs and registered float
  regression pass. Charybdis full RTL: 103 guests, 18 controls each;
  20874 MA10 / 16510 161C intervals, all 220 prior reports per model
  unchanged. Source/test working trees integrated; private builds
  only, not installed or published. Evidence HOME/tmp/ka10-pcjs-long.UmByep7m.
  PCjs executive PDL/PI/APR overflow implemented: full-word stack
  carry/borrow, APR E control, seven software channels, simultaneous
  and nested JSR vectors, JRST 10, PDL/arithmetic/floating IRQs.
  104 focused runs PASS (26 guests, 194 words per SIMH/PCjs/MA10/161C).
  All six existing PCjs control/nominal test groups PASS; PI timing
  remains unavailable. Charybdis full RTL: 107 guests, 18 controls
  per model; 21015 MA10 / 16651 161C intervals, all 224 prior reports
  per model unchanged. Integrated source/test working trees only;
  no install/push or SIMH/RTL/GCC/cost changes. Evidence
  HOME/tmp/ka10-pcjs-pi.FF4e3C3a. PCjs APR NXM/clock implemented;
  SIMH KA10 NXM read restart corrected (zero, not retained AC).
  Real 16K core configuration, sticky NXM/clear, read/write/clock
  IRQs and ten-word operand fixture pass on SIMH/PCjs/MA10/161C.
  All six PCjs registered groups pass with installed-model candidate;
  current source observer rejects NXM timing separately. Five new
  memory configuration/readback controls pass. Full RTL: 108 guests,
  18 controls each, 21055 MA10 / 16691 161C ordinary intervals;
  232 prior reports per model unchanged. Integrated source/test only,
  no install/push or RTL/GCC/nominal cost changes. Evidence
  HOME/tmp/ka10-pcjs-apr.jICdp3qO. PCjs PR/RL, PRB/RLB, upper
  write protection, APR protection abort/PI, user JSR vector,
  JEN and UIO implemented. Eleven guests, 70 result words per
  SIMH/PCjs/MA10/161C pass (saved-PC read-abort difference permitted
  by DEC; PCjs follows RTL). Two new lower boundary fixtures pass.
  All six registered PCjs groups pass. Full RTL: 110 guests and
  18 controls each, 21153 MA10 / 16789 161C ordinary intervals;
  all 234 prior reports per model unchanged. Integrated source/test
  only; no install/push or SIMH/RTL/GCC/nominal cost changes.
  Evidence HOME/tmp/ka10-pcjs-protection.hYkdm33O. PCjs local,
  monitor and unassigned UUOs implemented (040/041 and 060/061),
  all 88 numeric UUO opcodes in executive/user with JSR vectors;
  privilege traps, indexed/indirect examples and relocated monitor
  JRSTF return. SIMH KA unassigned UUO PC increment fixed. Ten
  guests, 378 words/model pass on SIMH/PCjs/MA10/161C. Extend
  existing RTL observer/adapter, no CPU RTL change. All six PCjs
  groups pass. Full private RTL: 114 guests, 18 controls each;
  22169 MA10 / 17805 161C intervals, 238 prior reports per model
  unchanged. 433 observed/admitted numeric opcode values (57 new).
  Source/test working trees integrated; no install/push or GCC/
  nominal cost changes. Evidence HOME/tmp/ka10-pcjs-uuo.7MlYnaxp.
  Reconciled Basilisk 13-opcode integer expansion (11 guests),
  added executive XCT and reserved 247/257 guests. PCjs 247/257
  no-ops, SIMH KA 247 fallthrough corrected; XCT functional PCjs
  already passes. Existing RTL observer extends to nested XCT,
  counts fetched slots, rejects incomplete/out-of-image execution.
  13 added guests/424 words per model; full PCjs projection and
  both RTL/SIMH suites PASS 127 guests, 4211 result words each.
  RTL: 19 controls per model, 23354 MA10 / 18990 161C intervals;
  all 246 prior timing/stop/readback reports per model unchanged
  (unsupported XCT rejection fixture revised). All six PCjs groups
  pass; current source observer separately leaves XCT/247/257
  unpriced. 449 observed numeric values: 360/360 regular 130-677,
  88/88 UUO 000-127, APR/PI 700; 701-777 device I/O not admitted.
  Sources/test working trees integrated; no install/push or CPU
  RTL/GCC/nominal cost changes. Evidence HOME/tmp/ka10-regular.8E48Gqwr.
  Alternate non-I/O PI vectors: executive PUSHJ/JSP/JSA/JRST/AOS,
  relocated user PUSHJ/JSP/AOS, real NXM interrupt during BLT.
  SIMH JSA PC/transfer/hold, PI operand relocation, per-word BLT
  PI checks corrected. PCjs non-transfer vector retains USER and
  BLT keeps internal continuation pair, committing AC on PI only.
  FPDPGA AR LT FM FLAGS clears all unused saved flag-half bits;
  original indirect PUSHJ return now passes. Existing nominal BLT
  observer adapted without cost changes. Nine guests/66 words per
  model pass; full 136 guests and 4277 words/model, 19 controls,
  23585 MA10 / 19221 161C intervals. All 508 previous SIMH/RTL
  guest reports and 127 previous PCjs stop/readback records unchanged.
  Six PCjs groups pass; source observer BLT/indexed checks pass.
  Source/test working trees integrated; no install/push or GCC
  changes. Evidence HOME/tmp/ka10-pi-vectors.TU59IAQE.
  Byte phase PI/protection restart: ILDB/IDPB valid pointer,
  protected target/JEN retry, indirect NXM plus fast AC pointer
  generates BYT7A/IT1 PI; absent pointer itself finishes the byte
  before PI (all four forms). SIMH KA PIR samples memory requests
  instead of live bus, combined RMW is one request. PCjs caches
  the pointer, removes redundant reads, preserves BIS on actual
  byte interruption and checks combined pointer write protection at read.
  Existing observer measures partial byte and PI separately,
  nominal byte costs unchanged. Eight guests/72 words per model;
  full 144 guests/4349 words each, 19 controls per RTL model,
  23855 MA10 / 19491 161C intervals. All 680 prior guest reports
  unchanged (544 SIMH/RTL, 136 PCjs). Six PCjs groups and native
  SIMH register sanity PASS. No CPU RTL/GCC changes. Source/test
  trees integrated, no install/push. Evidence HOME/tmp/ka10-byte.xhmkWYTD.
  RMW protection/NXM: distinguish combined FCE PSE from separate
  FCE/SCE. PCjs combined qualifiers, MOVES/SETMM/SETMB real cycles,
  halfword fill stores, DIVB AC order; DPB target is split and
  clears BIS before write. SIMH KA split FP/MD reads, first AC
  before memory, second AC after, pure-write Boolean ordering,
  combined EXCH/DFN/SETMB and split deposit-byte target corrected.
  22 upper protection guests (including AC+1), six NXM, three JEN
  retry guests: 31/210 words per model. Both full RTL suites and
  the PCjs projection pass 175 guests, 4559 readbacks/model,
  24854 MA10 / 20490 161C intervals, 19 controls each. All 720
  previous guest reports unchanged (including raw SIMH examine).
  Six PCjs groups, supplemental witnesses and SIMH sanity PASS.
  Existing control/RTL test timeouts 300/600 seconds. No CPU RTL,
  GCC, nominal cost or verification protocol changes. Source/test
  trees integrated, no install/push. Evidence HOME/tmp/ka10-rmw.zKdU502v.
  Indirect-chain PI/protection: AT4 protected/NXM response zero,
  terminal MOVE/AOSA AC0 access and saved PC; natural 60 Hz PI
  during executive and relocated user indirect loops, unchanged AC,
  repaired chain and retry. SIMH shared KA read-cycle qualifier;
  PCjs samples latched PI at AT4 response before I/X/Y decode.
  RTL observer closes partial interval at IT1, bounds clock-enabled
  indirect progress to one million ticks. Six guests/45 words each;
  full 181 guests/4604 words per model, 25069 MA10 / 20705 161C
  intervals. All 875 prior guest reports unchanged. 19 existing
  plus two supplemental RTL controls/model, six PCjs groups and
  supplemental unpriced-PI control PASS. No CPU RTL/GCC/nominal
  cost changes. Source/test trees integrated, no install/push.
  Evidence HOME/tmp/ka10-indirect.v9ujbqO9.
  Ordinary fetch faults: IT0 clears IR/AR; protected/NXM response
  zero executes monitor UUO 000 unless pending PI discards it.
  Saved successor vs original PC and USER/AC/alarm verified. A
  protected discarded fetch sets PRM alongside pending NXM.
  SIMH/PCjs reuse address-phase read; PCjs performs discarded
  fetch before PI. Observer admits a single actual fault and
  matching entry, suppresses missing-grant MA10 aggregate.
  Three guests/21 words each; full 184 guests/4625 words per
  model, 25154 MA10 / 20790 161C intervals. All 905 previous
  guest reports unchanged. 21 controls/model, six PCjs groups,
  three supplemental unpriced controls and SIMH sanity PASS.
  No CPU RTL/GCC/nominal cost changes. Source/test trees integrated,
  no install/push. Evidence HOME/tmp/ka10-fetch.dAn657Rc.
  Protected BLT restart: source/destination faults after two or
  zero successful words; read-only upper destination. Unlike
  ordinary BLT PI, protection retains original AC and BLT PC;
  earlier writes survive, JEN restarts the full transfer. Handler
  changes first source to prove replay. PCjs increments PC only
  after final successful word; SIMH/RTL already agree. Five guests
  and 60 words each; full 189 guests/4685 words per model,
  25449 MA10 / 21085 161C intervals. All 920 prior guest reports
  unchanged. 21 controls/model, six PCjs groups, five additional
  unpriced checks PASS. No SIMH/CPU RTL/GCC/nominal-cost changes.
  Source/test trees integrated locally; no install/push.
  Evidence HOME/tmp/ka10-blt-protect.1WoYWEEn.
  APR DATA/BLK PI: even vectors acknowledge without retaining PIH;
  BLK overflow completes transfer then executes odd JSR. Relocated
  USER/UIO and ordinary BLK skip witnesses. FPDPGA IR[12] changed
  from ET0 to ET0A to preserve incremented pointer; SIMH KA PIR
  acknowledge; PCjs shared blockIO and even/odd sequencing. Observer
  records overflow separately. Ten guests/88 words each; 189 old
  guests plus ten corrected suffix guests pass, 199/4773 per model,
  25776 MA10 / 21412 161C intervals. All 945 prior reports unchanged.
  23 RTL controls/model, six PCjs groups, ten pricing rejections,
  SIMH sanity PASS. Split final test execution after corrected odd
  timing and obsolete APR DATAI rejection; no single final full run.
  No GCC/nominal-cost change. Source/test trees integrated locally;
  no install/push. Evidence HOME/tmp/ka10-pi-io.xe7B4Oq5.
  PDP-6/KA10 only for further emulator work. Regular compiler matrix
  now registers pdp6-rtl, ka10-rtl-ma10 and ka10-rtl-161c. PDP-6
  Type 166/162/161C native Verilator adapter shares p10run batch
  protocol and existing matrix runner. Initial scalar domain only;
  unsupported control/I/O/XCT/BLT states fail closed. Named KA10
  backends select their own installed memory model. Both dedicated
  reference tests enabled under existing hardware-reference policy;
  precise architecture/timing/negative checks remain special tests.
  Charybdis native adapters, p10run and all three models installed;
  no remote rollout. Registered PDP-6 smoke and controls PASS; eight
  pilot KCC cells PASS on private and installed prefix (2/3/3).
  List-only PDP-6/KA10 146420 cells, 50982 RTL; not a complete sweep.
  Current full KA10 gate and SIMH/PCjs deployment remain pending.
  Evidence HOME/tmp/pdp6-rtl.XvwQbh61; previous install preserved.
  ABI matrix consolidation: ordinary semantic-linkage rows declare
  original companion source and fixed compiler/optimization policy.
  Two fixed normalized71 call tests and one varargs root reuse the
  original misc/compat assertions. KCC opt/noopt and GCC O0/O1/O2/Os
  caller, KCC opt/GCC O1 companion; same and mixed compiler pairs.
  All 168 PDP-6/KA10 cells PASS, all 168 reused on restart.
  Existing accounting updated for the three RTL backends and
  companion-specific exact replay; PASS. Three pre-existing unowned
  KL10 sources remain outside scope. Legacy KS10 scripts unchanged.
  Source integration only, no commit/push. Evidence
  HOME/tmp/matrix-linkage.9PzkoDql.
  Matrix consolidation extended to PDP-6 negative rounded-FP
  runtime (6/6) and standalone ASH/ASHC boundaries (7/7). New
  semantic-assembly profile uses explicit readback/budget and HALT
  oracle, not a C compiler. Original FP wrapper retired with Git
  identity/hash; four duplicate scoped ASH special cases removed.
  Fresh combined 181/181 matrix cells PASS; accounting and exact
  failure selection PASS. Registry now 2745 matrix sources and
  1417 special entries. Inventory unchanged three unowned KL10
  sources; pre-existing ADJBP raw-caller digest mismatch remains.
  Further mixed multi-unit/runtime/assembly admissions and
  optimization comparison consolidation remain open.
  Evidence HOME/tmp/matrix-linkage.9PzkoDql/final-matrix.log.
  Multiple separately compiled companion units now supported by
  repeated semantic-link-unit policy, retaining ordered profile
  identity and ordinary checkpoint/replay. Original runtime-helper,
  aggregate-stack and relocation roots admitted: 210/210 PASS.
  PDP-6 RTL five pilot cells previously rejected BLT; ordinary
  BLT observer admission uses BLT T5A progress and 16K iteration
  cap. Original APR unchanged. Three directed BLT guests, nine
  software/RTL executions PASS; installed Charybdis, prior model
  preserved. Fresh combined 391/391 PASS, all 391 reused on restart;
  accounting/exact replay and PDP-6 reference gate PASS.
  2748 matrix sources, 1417 special entries; PDP-6/KA10 selection
  146811 cells (51149 RTL), not a full sweep. KS10 originals kept.
  Same three KL10 inventory orphans and prior ADJBP digest mismatch
  remain. No commit/push/remote rollout. Evidence
  HOME/tmp/matrix-units.LfZkIGXW. Further admissions and optimization
  result reuse remain open.
  Optimization archive reuse: existing v3 auditor now reads
  PDP-6/KA10 regular C cells, preserves ordered companion profiles,
  sums all declared DOBJ extents, checks fixed provider object
  digests and named HALT oracles. Canonical TEXT,,STACK DXR plus
  legacy TX2 supported. Existing p10perf reader admits ordinary
  KA10 RTL IT0 clocks with distinct MA10/161C identities; no physical
  timing claim, PI/UUO/fault profiles excluded. Explicit --size-only
  retains correctness/memory gates; default timing remains required.
  Reused prior 391-cell archive (384 C, seven asm excluded), no
  compile/guest execution: 318/318 correctness pairs, 241/318 each
  object/resident size pass, 154 size metric violations, zero
  unverified. 108 KA10 RTL C cells, 90 pairs: 70/90 timing pass,
  20 timing violations, 44 overlapping size violations. GCC O1/O2
  and Os/O2 under existing policy, not independent compiler bugs.
  Host auditor v2/v3 and p10perf reference PASS; installed Charybdis
  reader produces identical tables. No compiler/CPU or registry
  change. Evidence HOME/tmp/matrix-optimization.LJubQmLB.
  Further admissions and investigation of measured optimization
  rule violations remain open.
  Basilisk PDP-6/KA10 reference deployment (2026-12-17): native
  SIMH pdp6/pdp10-ka, p10run, p10perf, corrected PCjs and all three
  Verilator models installed under /usr/local. AAP and compilers
  unchanged. Four matching-base source deltas (sims, pcjs,
  daimos-tools, pdp10-testkit) synchronized and checked bytewise;
  fpdpga built from exact Charybdis snapshot, existing Basilisk FPGA
  checkout preserved because its base differs. Prior binaries/models
  and PCjs target saved. Native builds and SIMH register checks pass.
  Installed pilot 55/55 strict PASS across six backends, registered
  PDP-6 reference gate, accounting, optimization auditor and p10perf
  reference gate PASS. Full registered KA10 MA10 and 161C gate PASS
  with 1041 individual execution/control PASS records. Matrix selection
  146811 cells (51149 RTL); no full compiler matrix started.
  Ready for first scoped full baseline; retain strict failure results,
  separate unsupported RTL states from actual compiler/CPU defects,
  then prioritize further integration using observed failures. Existing
  timing/coverage limits and optimization findings unchanged.
  Evidence HOME/tmp/basilisk-reference.YZRmB2TZ; Basilisk staging and
  backups HOME/tmp/reference-install.xnQlHmCv. No commit/push.
  Next: remaining PI control-vector behavior and external I/O scope;
  then consolidate/deploy qualified changes. Nonzero switch inputs,
  fast-memory and other BLK/PI combinations, repeated/upper/vector
  fetch faults, other indirect combinations and user JSA/JRST open.
  User/fast-memory XCT, non-JSR UUO vectors, nested traps, indirect
  privilege traps and trap offset remain unqualified.
  Protected fetch and remaining RMW/byte/BLT boundaries, upper code,
  NXM fetch and other RMW forms,
  repeated clock, other PI vectors and mid-instruction delivery,
  snapshot/debugger integration remain separately unqualified.
  Broader floating operands, JRSTF executive state and other
  addressing forms, exception delivery,
  remaining central ET0 consumers,
  executive/I/O beyond tested APR/PI control operations, interrupt ST1A
  and physical timing
  qualification remain open.
  Independent nominal MA10 bus test: 16/16 with actual backing RAM,
  exact on Alpine Icarus and Verilator and Basilisk Verilator; three
  private negative mutations rejected. Read/data release, T6 write,
  busy-bank address hold and queued grant, restart delays up to 200
  ticks and unselected bank recovery checked. CPU pulse calibration,
  reset during held cycle and backing RAM stall cases remain open.
  No CPU/nominal P10PERF/installed model or compiler cost changes.
  Evidence HOME/tmp/ka10-ma10-bus.vPYPIgz0.
  See TOOLCHAIN/P10PERF-KA10-DYNAMIC.MD.
- Diagnostic original provenance restored exactly; five compiler
  probes PASS. Host harness, independent tool and native DLINK
  regressions passed; no blanket matrix acceptance.

| Latest inventory check | Result |
| --- | --- |
| Compiler matrix sources | 2739 |
| Special registrations | 1415 (410 enabled, 1005 manual) |
| Fixture integrity | PASS, 1645 scripts, 375 includes |
| Raw P10RUN ownership | PASS, 85/85 |
| Repository boundary | PASS, zero problems |
| Script ownership | FAIL, 102 scripts / 204 diagnostics |
| Manual review | 52 reviewed; 954 additions, one removed; not approved |

The manual aggregate remains blocked by its existing review contract.
Do not rebaseline it simply to make a run pass. Further cleanup and
complete release regression are open; focused results do not authorize
promotion. Concurrent GCC and OVLPACK work must be preserved.

## Source of truth

- Kernel design: pdp10-doc/KERNEL and STATUS/SCOPE.MD.
- Compiler/assembler: their own source, tests and pdp10-doc/TOOLCHAIN.
- Userspace: native manuals, current code and pdp10-doc/USER.
- Existing release scope and acceptance limits: the active TODOs.
- Historical state before this consolidation: DAIMOS Git commit
  7709e6488cc9d702b5e36418279cf699ed2d6b25, PROJECT-STATE.MD.

Update this file by replacing the affected current-state paragraph or
measurement, not by prepending another dated development diary.
