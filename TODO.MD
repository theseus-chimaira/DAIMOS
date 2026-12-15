## No-backward-compatibility policy (2026-12-12)

Maintain one active native format and one layout per syscall. Delete obsolete
compatibility branches after checking real callers and functional requirements.
Do not retain obsolete implementations or stale patches; Git is the history.
Hardware support, distinct functional policies, and fail-closed validation
are not backward compatibility. Migrate producers and consumers together.

- [x] EXEC V1 runtime acceptance, SYSCTL alias, ignored MAKE -J, retired
  DTFS_FORMAT entry and unused legacy constants: integrated ABI-stage boot PASS.
- [ ] Canonical DXR: three-word TEXT,,STACK header, no DXR1/TX2/ST2 acceptance.
  Synchronized toolchain rebuilt; canonical minimal 96KW disk boot, native
  KCC compile, negative header controls, 88 backend cases and EXEC rollback
  pass. Remaining comprehensive RUN/EXEC/BRK/PURE/swap/MonitorFS coverage
  required. GCC V2214 removed the address-output ICE.
- [ ] DTFS: replace unstamped native MKFS output with a valid unique DTVOL2
  identity before deleting unstamped/DTVOL1 mount and recovery paths.
  Foreign TENEX/ITS code is disabled in production; audit external conversion.
- [ ] Audit BLOCKSET configuration callers, MONITORFS teardown query variants,
  LOGCTL semantics, DOBJ ABI-neutral assembly and native compiler producers.
  Delete only redundant compatibility, not required functionality.

## Verification policy (2026-12-04)

Physical PDP-6/PDP-10 hardware is unavailable. Physical-hardware
verification, testing, timing measurement and calibration are not
project acceptance steps for any processor. Use documentation,
emulator/device models, independent software oracles and focused
regressions. Historical references to physical hardware tests are
superseded as requirements; they remain evidence limitations, not
open tasks. Real guest/device-model execution and injected error
coverage remain required where specified, not physical equipment.

# DAIMOS TODO - kernel and platform open work (2026-12-09)

Completed history is in PROJECT-STATE.MD, KCORE.MD and pdp10-doc.
Earlier backlog versions remain in Git (including d98cc543).
Compiler/assembler correctness first, then KCORE and 0.9 functional
acceptance. The V35-P1 fixed KCORE near 9.5 KW is the production
baseline; the former 8K/9K size-only campaign is retired. DSH-specific optimization
and release gates are in TODO_USERSPACE.MD; KCORE feature tasks in
kcore-todo.md; test inventory in daimos-testkit/TODO.MD.
No workaround for actual compiler/kernel bugs. Default-OFF RAW PURE
remains opt-in pending release gates; mutable-memory compression is retired; K05-K09 and the basic
K17 milestone are closed in their scoped contracts. Canonical D6 block codec,
privileged MEMFS XIP, P0-B/P1-C/P1-D accepted; do not reimplement.
V326 default compiler selection accepted, full regression still open.
Current qualified toolchain identities are in PROJECT-STATE.MD.

## P0. Correctness blockers (fix before optimization)

Compiler, assembler and native toolchain correctness tasks are tracked
in TODO_USERSPACE.MD (cross-project gate and phases 4/5). They take
priority over feature development and size optimization.

- [ ] **Real `?RT` failures:** retain failing image, original media,
  full SIMH transcript and root/INIT handoff; reproduce and identify
  the fault rather than using a clean rebuild as a purported fix.
  Revisit the old v669/v670 pre-VFS D6FS root failure only if still
  reproducible on current source and matching media.

## P1. KCORE P1-E: swapless PURE RAW (release-blocking)

- [ ] **Alternate-root boot matrix:** source-build and test in emulator/device models
  ROOT=auto for TSFS without AUXSTORE, positive DSK/DRM BACKSTORE,
  selected disk/drum roots, and missing or disappearing controllers.
  Verify selected DISK SWAP versus PURE MRES, no phantom service,
  native RUN/EXEC/BRK/EXIT/WAIT and recovery. Do not regress backed
  swap or the P0 critical root/BACKSTORE fail-stop paths.
- [ ] **KCC FULL and RAM profiles:** run current-source matching-image
  KCC FULL native root/service matrix and source-linked 48K/64K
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


## P3. KCORE platform and release matrix

- [ ] **32K kernel-only regression:** preserve native PDP-6 32K
  KINIT/boot-to-process-entry and error-path checks, without falsely
  requiring a full 32K ROOT/DSH workload. Repeat at 40K/48K/64K and
  supported high-core configurations when changing KINIT/MM.
- [ ] **Post-feature kernel stack sizing:** retain overflow/bounds
  diagnostics and repeat representative private/idle watermarks after
  substantial changes. Investigate near-capacity results immediately.
  Establish exhaustive worst-case AC17 bounds and consider shrinking
  reservations only after feature stabilization.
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
  disk+drum and root/secondary combinations in supported emulator/device models.
- [ ] **VFS capacity and device-loss follow-up:** validate the already
  boot-selected dynamic mount slab and 26-slot/file-mount overlays
  across full root/provider/controller combinations, sparse high
  mount IDs, late removal and returned media. Preserve installed
  provider bounds and ABI; do not revive historical four/16-slot
  activation or theoretical 26-drive hardware requirements.
- [ ] **AUXSTORE provisioning interface (MKSWAP prerequisite):** design
  a narrow privileged maintenance operation using existing layout and
  ownership rules; do not expose unrestricted DSK/DRM raw writes.
  Exclude live owners and qualify interruption/restart on disposable
  media. Userspace MKSWAP and explicit destructive confirmation are
  owned by TODO_USERSPACE.MD phase 8.
- [ ] **Wall-clock model validation:** source-matched PCLK-present/
  absent, configured 50/60-Hz scheduler-versus-calendar timing,
  rollover and PCLK/controller loss under load. Preserve accepted
  SETTIME/DATE, privilege, TIME36, GETTIME race and filesystem mtime
  semantics; do not reimplement their already proven code.
- [ ] **Online D6FS packer provider operation (0.9):** move extents
  in a mounted and active D6FS using VFS ownership and minimum per-file
  exclusion; preserve open FILEs, reserved swap/LOGSTORE/BADMAP regions,
  crash recovery and concurrent safe I/O. Reuse D6FS allocation, block
  I/O, metadata publication and cache ownership. Qualify interrupted
  moves and exact old/new data before release. The PACK.D6FS userspace
  front end belongs to TODO_USERSPACE.MD phase 8; distinguish offline
  packfs.
- [ ] **Persistent LOGSTORE/BSTORE isolation:** test in-flight mapped
  DEVICE/VOLUME errors, dirty cache isolation, complete rollback and
  LOG recovery on current source-matched native KCORE. Add only verified
  missing migration steps; P1-C is not reopened wholesale.
- [ ] **Recovery/maintenance kernel support:** preserve safe
  single-user boot and no-data-loss repair interfaces. Recovery media
  and native tools belong to TODO_USERSPACE.MD phase 8.

## P5. Userspace and native toolchain (moved)

All userspace, DSH, editor, native toolchain, package and installation
tasks and their 0.9 work order are owned by [TODO_USERSPACE.MD](TODO_USERSPACE.MD).
Compiler/assembler correctness remains the highest-priority cross-project
dependency. Do not duplicate userspace tasks here.

## P6. Production RAM and build accounting

- [ ] **Final linked and live RAM accounting:** measure fixed KCORE,
  selected MRES, actual resident memory, transient KINIT and process
  extents on the source-matched final builds. Retain the approximately
  9.5 KW V35-P1 fixed baseline on both CPUs; report functional changes
  rather than pursuing an 8K or 9K milestone. Historical proposals in
  SIZEOPT.MD are not active implementation tasks.
- [ ] **KINIT reserve and APR alignment:** establish the existing stack
  and allocation bounds on the remaining device-model fault/root profiles.
  Fix demonstrated defects; do not reduce reservations to meet a size goal.
- [ ] **32K kernel-only boot:** preserve mandatory kernel-only tests.
  Full 32K userspace is a separate deferred userspace goal; no fixed
  KCORE 8K prerequisite. Preserve existing independent architecture limits.

## P7. Post-KCORE / explicitly deferred architecture

- [ ] **Full KA10 support (post-0.9):** implementation and wider
  qualification owned by kcore-todo.md K17 follow-up. Basic 0.9
  KA10 milestone remains distinct; do not reopen accepted scope.

- [ ] **Unified TSFS before 0.9 release:** after KCORE functional freeze and
  final RAM accounting, implement a compact single TSFS namespace/read engine and
  supported root/auxiliary profiles. Use the sharded-metadata proposal
  as research input, not a mandated on-disk format.
- [ ] **Type-340/344 runtime input:** implement minimal hardware-faithful
  light-pen coordinate, edge/stop, acknowledgement and resume support
  on AAP without burdening ordinary display refresh/PI7 handling.
- [ ] **Post-1.0 MRES dynamic unload/reload:** revisit relocatable,
  removable and dynamically sized runtime modules only after 0.9;
  do not create mandatory resident retargeting infrastructure now.
- [ ] **Future hardware and process models:** complete slave reverse
  interrupts, PCLK-delivery variants and later PDP-10 hardware pager
  only under independent architectural requirements and test coverage.

## Documentation and gate discipline

- `PROJECT-STATE.MD` and `KCORE.MD` retain accepted chronological
  evidence; `SIZEOPT.MD` holds the deferred RAM optimization details.
- `TODO_USERSPACE.MD` owns all userspace and native toolchain tasks, including DSH;
  `pdp10-doc` owns completed architecture descriptions, not handoffs.
- Keep unresolved tasks here, in their proper section; do not append a
  new dated history entry for each completed test. Delete a completed
  checkbox from this file after the source-linked evidence is accepted.
- Before starting a task, inspect current implementation, native tests,
  optional/boot-selected MRES, physical maps and the main/development
  branch boundary. Do not turn superseded historical ideas into features.
