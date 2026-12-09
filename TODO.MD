## Verification policy (2026-12-04)

Physical PDP-6/PDP-10 hardware is unavailable. Physical-hardware
verification, testing, timing measurement and calibration are not
project acceptance steps for any processor. Use documentation,
emulator/device models, independent software oracles and focused
regressions. Historical references to physical hardware tests are
superseded as requirements; they remain evidence limitations, not
open tasks. Real guest/device-model execution and injected error
coverage remain required where specified, not physical equipment.

# DAIMOS TODO - open work only (2026-12-08 V104)

Completed history is in PROJECT-STATE.MD, KCORE.MD and pdp10-doc.
Earlier backlog versions remain in Git (including d98cc543).
Compiler/assembler correctness first, then KCORE and 0.9 functional
acceptance, final KCORE size sweep last. DSH-specific optimization
and release gates are in DSHTODO.MD; KCORE feature tasks in
kcore-todo.md; test inventory in daimos-testkit/TODO.MD.
No workaround for actual compiler/kernel bugs. Default-OFF RAW PURE
and mode3 remain opt-in pending release gates; K05-K09 and the basic
K17 milestone are closed in their scoped contracts. Grouped D6 codec,
privileged MEMFS XIP, P0-B/P1-C/P1-D accepted; do not reimplement.
Current installed primary PDP-6 GCC V322/V325 (e18fc827); V326 default
compiler selection accepted, full regression still open.

## P0. Correctness blockers (fix before optimization)

- [ ] **v1817 DAS host expression fix native acceptance:**
  standalone DAS correctly rejects differences of independent DOBJ1
  relocation bases; source-linked PDP10-testkit DAS fast checks pass
  13/13. Commits `ed2d2e5` and `aa74f42` were pushed to the authorized
  DAS HTTPS remote in v1827 using the existing DAIMOS Git credential
  helper. Publication is closed; separately verify full native DAIMOS
  guest assembly behavior against matching images.

- [ ] **v1814 source-linked CAT/MAKE guest acceptance:** focused host
  CAT S6REC and native MAKE KCC/DAS frame tests pass; CAT and MAKE DXRs
  link. The DSH image-size dependency is tracked in DSHTODO.MD (P0).
  Retest native MAKE option/goal semantics and long CAT
  record behavior on a source-matched boot. See
  `design/cat-make-dirty-consolidation-v1814.md`.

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
- [ ] **Compiler/assembler regression gate:** rerun current PDP-6
  codegen/ABI/relocation and native KCC phase tests after each fix;
  correctly rebuild and install a current source-matched host toolchain
  before judging native KCPP/KPARSE/KOPT/KGEN. Never accept stale
  binaries or paper over compiler errors in the kernel.
- [ ] **v1812 native linker acceptance (host fixed):** the recovered
  unused-EXTERN and P10RUN expiry defects now pass source-linked host
  and negative-control regressions in both host implementations.
  Native file-backed DLINK compiles and links from current sources
  with a bounded three-word reference bitmap and zero BSS growth.
  Execute actual guest-native selective-archive/missing-symbol and
  RH18/LH18 tests before claiming native runtime acceptance. See
  `design/toolchain-extern-expiry-v1812.md`.
- [ ] **Real `?RT` failures:** retain failing image, original media,
  full SIMH transcript and root/INIT handoff; reproduce and identify
  the fault rather than using a clean rebuild as a purported fix.
  Revisit the old v669/v670 pre-VFS D6FS root failure only if still
  reproducible on current source and matching media.

## P1. KCORE P1-E: swapless PURE RAW (release-blocking)

- [ ] **Alternate-root boot matrix:** source-build and physically test
  ROOT=auto for TSFS without AUXSTORE, positive DSK/DRM BACKSTORE,
  selected disk/drum roots, and missing or disappearing controllers.
  Verify selected DISK SWAP versus PURE MRES, no phantom service,
  native RUN/EXEC/BRK/EXIT/WAIT and recovery. Do not regress backed
  swap or the P0 critical root/BACKSTORE fail-stop paths.
- [ ] **KCC FULL and RAM profiles:** run current-source matching-image
  KCC FULL physical root/service matrix and source-linked 48K/64K
  general/strict runtime ownership, temporary peak and persistent
  MRES cost. Compare feature OFF versus RAW with installed/transient
  KCORE+KINIT+MRES accounting and actual APR placement; no assumption
  of 32K full boot success.
- [ ] **PDP-6 production PURE enablement:** K05-K09 functional
  contracts are closed (v1916-v1959). Keep RAW PURE OFF by default
  until the remaining profile, net RAM and release gates pass.
  Preserve exact ownership, source lifetime, bounded FULL fallback,
  PI6/READY_ONCE and final WAIT/EXIT conservation. Do not reopen
  the accepted functional matrices without a demonstrated defect
  or a new source/profile acceptance requirement.


## P2. KCORE P1-E: optional compressed mutable RAM (mode3)

- [ ] Complete K15/K16 implementation and fault qualification in
  kcore-todo.md (single owner); then end-to-end source-built48K/64K
  marked/unmarked lifecycle, sleep/wake, DSH mutable-state, whole-system
  high-water, net RAM vs OFF/RAW, negative witnesses and rollback.
  Enable only opt-in after safe measured benefit; no disk-swap compression.

## P3. KCORE platform and release matrix

- [ ] **32K kernel-only regression:** preserve native PDP-6 32K
  KINIT/boot-to-process-entry and error-path checks, without falsely
  requiring a full 32K ROOT/DSH workload. Repeat at 40K/48K/64K and
  supported high-core configurations when changing KINIT/MM.
- [ ] **Post-feature kernel stack sizing:** retain overflow/bounds
  diagnostics and repeat representative private/idle watermarks after
  substantial changes. Investigate near-capacity results immediately.
  Establish exhaustive worst-case AC17 bounds and consider shrinking
  reservations only after feature stabilization; not a K15 gate.
- [ ] **KINIT remaining stack/error paths:** bound physical controller
  loss, abnormal MM/IO/root-selection and INIT-launch stack maxima
  with the existing 0400-octal (256-word) reserve; do not shrink the
  stack without complete fatal/error-profile measurements.
- [ ] **Current-source final kernel matrix:** GCC/KCC, tape/disk/drum,
  TSFS/D6FS, 48K/64K/96K/256K as supported; PI6/PIO, swaps,
  mount/provider loss and return, failed writes and correct HALT,
  process/FILE/PIPE ownership, BCACHE/MM pin conservation, KINIT
  unload and selected-MRES placement. Recheck known P0-B/P1-C/P1-D
  acceptances; do not reimplement them.
- [ ] **Combined storage/controller regressions:** exercise the
  current-source ROOT/service combinations and late controller
  disappearance, including independent mounted secondary failures,
  BACKSTORE/BCACHE/LOGSTORE owner and dirty/write-through isolation,
  physical DSK/DRM fault routing, PI2/PI6 scheduling and fair retry.
  The 26-volume mount bound is a logical capacity, not 26 drives.
- [ ] **RAM/fragmentation quality:** measure exact physical MM free,
  largest gap, process APR rounding waste, owner-table footprint,
  allocation peaks and scheduler overhead at 32K kernel-only and
  48K/64K/256K supported profiles; improve compaction/placement
  only where accepted behavior and whole-machine RAM improve.
- [ ] **Functional freeze:** run one clean, source-matched, repeatable
  complete testkit/release matrix with all required KCORE features
  accepted or explicitly deferred; document fixed/resident KCORE,
  optional MRES, transient KINIT, process RAM, PI and faults.

## P4. Storage, VFS and time administration

- [ ] **AUXSTORE and BLOCKSET inventory:** discover other usable DSK/
  DRM units and complete member sets safely, without probing absent
  devices or guessing reserved membership. Count independent D6FS
  volumes as mounts, BLOCKSETs as one; test physical tape+drum,
  disk+drum and root/secondary combinations on supported hardware.
- [ ] **VFS capacity and device-loss follow-up:** validate the already
  boot-selected dynamic mount slab and 26-slot/file-mount overlays
  across full root/provider/controller combinations, sparse high
  mount IDs, late removal and returned media. Preserve installed
  provider bounds and ABI; do not revive historical four/16-slot
  activation or theoretical 26-drive hardware requirements.
- [ ] **MKSWAP utility:** supply inspection/dry-run and explicit
  destructive confirmation for separately chosen DSK/DRM swap and
  optional LOGSTORE regions; reject existing formats and overlaps.
  Unattended boot never autoformats swap.
- [ ] **Wall-clock physical validation:** source-matched PCLK-present/
  absent, configured 50/60-Hz scheduler-versus-calendar timing,
  rollover and PCLK/controller loss under load. Preserve accepted
  SETTIME/DATE, privilege, TIME36, GETTIME race and filesystem mtime
  semantics; do not reimplement their already proven code.
- [ ] **Online D6FS packer (0.9):** move extents in a mounted and
  active D6FS using VFS ownership and minimum per-file exclusion;
  preserve open FILEs, reserved swap/LOGSTORE/BADMAP regions, crash
  recovery and concurrent safe I/O. Distinguish from offline packfs.
- [ ] **Persistent LOGSTORE/BSTORE isolation:** test in-flight mapped
  DEVICE/VOLUME errors, dirty cache isolation, complete rollback and
  LOG recovery on current native/physical KCORE. Add only verified
  missing migration steps; P1-C is not reopened wholesale.
- [ ] **Safe recovery mode and maintenance media:** design a small
  single-user/recovery DECtape with existing tools, separate from a
  new INITFS root; test cold boot and no-data-loss repair policy.

## P5. Toolchain, build and userland (0.9)

All DSH-specific tasks are maintained in [DSHTODO.MD](DSHTODO.MD).

- [ ] **Finish native KCC self-hosting:** once P0 compiler bugs are
  fixed, run native MAKE ALL/INSTALL, measure KPARSE/phase RAM and
  time, rebuild kernel and one controlled userland component using
  native CPP/KCC/libc/CRT0/libsys, then test full native rebuilding.
  The archived v1413 proposal for staging DAS/MAKE C-SIX sources and
  native MAKEFILEs was never guest-accepted; re-evaluate that source
  before reusing it. Honor the DSH image-limit gate in DSHTODO.MD.
  See v1823 in state.
- [ ] **Native MAKE large-graph correctness:** test graph limits above
  768 dependency/384 recipe links, sorted-index cost, actual KCC
  graph invalidation, suffix rule ordering, and the exact required
  recursive variable/MAKEFLAGS and recipe syntax. Keep SIXBIT-only
  uppercase input and serial execution; do not add parallel builds.
- [ ] **Native MAKEDEPEND (deferred within 0.9):** evaluate using
  native KCC preprocessing for dependency extraction; otherwise port
  a minimal conservative C89 recursive include scanner with cycle,
  -I and Makefile-output handling. Test on host and DAIMOS against
  the imported `userland/makedepend/PORT-STATUS.MD` contract.
- [ ] **Full GCC/KCC regression groups:** rerun only remaining failed
  disk-testkit groups and complete an end-to-end clean matrix after
  toolchain fixes; previously passed individual groups are not new
  implementation tasks.
- [ ] **Core userspace commands:** complete the genuinely missing
  required ECHO/BASENAME/DIRNAME/TRUE/FALSE/EXPR/CAT/CP/CMP/GREP/
  HEAD/WC/TEE/STRINGS/LS/FIND/STAT/MKDIR/RM/MV/PWD/CHMOD/XARGS/
  TAIL/DD/CHOWN/RMDIR/TOUCH variants, checking current sources
  first. Do not re-port commands already accepted by the testkit.
- [ ] **MonitorFS administration:** complete PS/FREE/DEVSTAT/MEMSTAT,
  clock/media diagnostics and other native admin utilities without
  reviving obsolete DAIMOSv1 SYSCTL/DEVIO interfaces.
- [ ] **Native ED/EX/VI (Elvis reference):** EDCORE shared line editor
  and discardable history implemented. V169 adds reusable packed range
  erase/replace and VI e/r/cw/dw/C/D. Library-first: reuse and optimize
  shared primitives instead of adding private copies; preserve separate
  text mutation, VI action/motion and display/policy layers for ED/EX/VI.
  V171 adds pure shared one-change checkpoint/restore and optional
  transcript undo entry; DSH bounded VI implementation complete.
  DSH-specific editor/history
  acceptance and RAM limits are in DSHTODO.MD (P3/P1). Complete shared
  EDCORE acceptance, then ED/EX and disk-backed text
  management before fullscreen VI. Include spelling, folding and optional
  syntax highlighting via abstract attributes. Target serial, Type 340/342,
  III and Knight TV; no Tektronix or URL features. See DSHTODO.MD and
  pdp10-doc/USER/EDCORE-HISTORY-20261206-V5.MD.
- [ ] **Host image-tool regressions:** add target-source-format and
  roundtrip tests for MKDT, MKSTREAM and WORDS2PT; keep current
  production grouped-codec Stage-1/DXR/TSFS format fully matched.

## P6. RAM-first optimization (only after functional freeze)

- [ ] **Final linked KCORE sweep:** follow `SIZEOPT.MD`, auditing fixed
  `proc_swap`, `bcache`, `fs_mres`, controller dispatch, PCLK,
  `fs_block_workspace`, process descriptors and dynamic mount paths
  against current images. No old pre-v1464 codec size assumptions.
- [ ] **Folding and boot specialization:** rerun p10fold/p10super
  against the final matching link graph, checking relocations,
  cross-MRES ownership, removable-module dependency and JRST hot
  paths; implement only source- and runtime-proven net RAM savings.
- [ ] **KINIT reserve, APR alignment and final image:** optimize
  actual memory high-water, register-liveness, dead data, startup
  specialization and temporary workspaces only after the remaining
  physical faults/root profiles are accepted.
- [ ] **Strict full 32K boot (deferred):** aim for fixed KCORE below
  octal 020000, preserve 8K boundary probe, measure total process/
  LOGIN footprint and CTY-only build. Full 32K userspace is a separate
  size goal, NOT a KCORE 0.9 feature acceptance blocker; the DSH-specific
  part is tracked in DSHTODO.MD. Kernel-only 32K tests remain mandatory.
- [ ] **LIBC assembly candidates (deferred):** profile bounded-RAM
  `qsort` and only then `strcpy`, `strncpy`, `strcat`, `strncat`,
  `strchr`, `strrchr`, with native timing, size, stack and semantic
  regressions; keep ordinary C unless measured benefit is clear.

## P7. Post-KCORE / explicitly deferred architecture

- [ ] **Full KA10 support (post-0.9):** implementation and wider
  qualification owned by kcore-todo.md K17 follow-up. Basic 0.9
  KA10 milestone remains distinct; do not reopen accepted scope.

- [ ] **Unified TSFS before 0.9 release:** after KCORE freeze and its
  RAM sweep, implement a compact single TSFS namespace/read engine and
  supported root/auxiliary profiles. Use the sharded-metadata proposal
  as research input, not a mandated on-disk format.
- [ ] **Optional userspace overlays and shared TEXT:** after working
  self-hosted non-overlay programs and measured DSH/KCC/editor memory,
  experiment with safe opt-in overlays and PDP-6 shared execution
  areas without growing KCORE's permanent footprint.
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
- [ ] **Type-340/344 runtime input:** implement minimal hardware-faithful
  light-pen coordinate, edge/stop, acknowledgement and resume support
  on AAP without burdening ordinary display refresh/PI7 handling.
- [ ] **MIT MAC HACK chess:** after that display interface is accepted,
  port the original ITS game and Type-340 art while isolating its
  ITS-specific monitor/book/storage code.
- [ ] **Post-1.0 MRES dynamic unload/reload:** revisit relocatable,
  removable and dynamically sized runtime modules only after 0.9;
  do not create mandatory resident retargeting infrastructure now.
- [ ] **Future hardware and process models:** complete slave reverse
  interrupts, PCLK-delivery variants and later PDP-10 hardware pager
  only under independent architectural requirements and test coverage.

## Documentation and gate discipline

- `PROJECT-STATE.MD` and `KCORE.MD` retain accepted chronological
  evidence; `SIZEOPT.MD` holds the deferred RAM optimization details.
- `DSHTODO.MD` owns all DSH-specific functional, RAM, profile and release tasks;
  `pdp10-doc` owns completed architecture descriptions, not handoffs.
- Keep unresolved tasks here, in their proper section; do not append a
  new dated history entry for each completed test. Delete a completed
  checkbox from this file after the source-linked evidence is accepted.
- Before starting a task, inspect current implementation, native tests,
  optional/boot-selected MRES, physical maps and the main/development
  branch boundary. Do not turn superseded historical ideas into features.
