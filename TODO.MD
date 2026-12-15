# DAIMOS TODO - kernel and platform

Open work only. Current acceptance: PROJECT-STATE.MD and KCORE.MD.
Userspace/native toolchain: TODO_USERSPACE.MD. Feature-specific KCORE
follow-up: kcore-todo.md. Measurements: SIZEOPT.MD. Detailed contracts:
pdp10-doc. Compiler/assembler correctness takes priority.

## Development and acceptance policy

Maintain one active native format and one layout per syscall. Migrate
producers and consumers together; remove obsolete compatibility only
after checking actual callers and functional requirements. Distinct
hardware, required external formats and fail-closed validation are not
backward compatibility. No stale patches or duplicate implementations.

Physical PDP-6/PDP-10 equipment is unavailable. Use documentation,
emulator/device models, independent software oracles, actual guest
execution and injected failures where required. No physical hardware
verification or calibration requirement. Check existing Policy before
adding verification; do not weaken actual acceptance to obtain a PASS.

## P0. Correctness and canonical formats

- [ ] Reproduce real `?RT` failures with failing image, original media,
  simulator transcript and ROOT/INIT handoff. Fix the demonstrated cause;
  a clean rebuild alone is not a fix. Revisit old pre-VFS D6FS failures
  only if reproducible on current source and matching media.
- [ ] Finish canonical three-word DXR/EXEC qualification across
  RUN/EXEC/BRK/PURE/swap/MonitorFS. Do not retain obsolete DXR readers.
- [ ] DTFS: emit a valid unique native volume identity before removing
  unstamped/obsolete mount and recovery paths. Audit external TENEX/ITS
  conversion; foreign code is not enabled in production.
- [ ] Audit BLOCKSET callers, MonitorFS teardown query variants, LOGCTL,
  ABI-neutral DOBJ assembly and native compiler producers for obsolete
  compatibility. Preserve required behavior.
- [ ] Diagnose the source-matched WCNSLS guest OPEN failure; distinguish
  device availability and controller faults from shell image admission.

## P1. RAW PURE / swapless memory

- [ ] Alternate-root matrix: ROOT=auto TSFS without AUXSTORE; disk/drum
  BACKSTORE and selected roots; absent/disappearing controllers. Verify
  selected DISK SWAP versus PURE MRES, RUN/EXEC/BRK/EXIT/WAIT, recovery,
  and critical ROOT/BACKSTORE fail-stop. No phantom service.
- [ ] Current-source KCC FULL root/service matrix and 48K/64K general/
  strict runtime ownership, temporary peak and persistent MRES cost.
  Compare feature OFF and RAW, including KCORE/KINIT/MRES and APR placement.
- [ ] Keep RAW PURE default-OFF until remaining RAM/profile/release
  acceptance. Preserve bounded FULL fallback, retained-source ownership,
  PI6/READY_ONCE and final WAIT/EXIT conservation. Do not reopen accepted
  K05-K09 contracts absent a demonstrated defect or new profile.

## P3. Platform, fault and release qualification

- [ ] Keep native 32K kernel-only KINIT/boot-to-process-entry and error
  regression; repeat supported 40K/48K/64K/high-core profiles for MM or
  KINIT changes. Full 32K ROOT/LOGIN/DSH remains deferred.
- [ ] Qualify kernel and KINIT stack maxima, private/idle watermarks,
  abnormal controller, MM/I/O, root and INIT-launch paths. Preserve the
  0400-octal KINIT reserve until exhaustive measured bounds permit change.
- [ ] Source-matched GCC/KCC native matrix: tape/disk/drum, TSFS/D6FS,
  48K/64K/96K/256K as supported; PI6/PIO, swap, provider loss/return,
  failed writes and correct HALT, process/FILE/PIPE ownership, cache/MM
  pin conservation, KINIT unload and selected MRES placement.
- [ ] Combined ROOT/service and late-controller-loss regressions:
  secondary mounts, BACKSTORE/cache/LOGSTORE ownership, dirty/write-through
  isolation, physical DSK/DRM fault routing, PI2/PI6 scheduling and retry.
- [ ] Requalify paced/concurrent terminals and interrupt latency through
  kcore-todo.md. Preserve native real-time and event/WAIT behavior.
- [ ] Functional freeze: one clean, repeatable full release testkit matrix;
  report accepted/deferred scope, measured fixed/live RAM and all faults.

## P4. Storage, VFS and time

- [ ] AUXSTORE/BLOCKSET discovery: usable DSK/DRM units and complete
  sets, no probing absent units or guessed membership. Count each
  independent D6FS volume as a mount and a BLOCKSET as one. Test supported
  tape+drum, disk+drum and root/secondary combinations.
- [ ] Requalify dynamic mount slab, 26-slot/file-mount overlays, sparse
  high IDs, provider/controller combinations, late removal/returned media.
  Preserve bounds; 26 volumes is not a physical 26-drive requirement.
- [ ] Narrow privileged AUXSTORE provisioning operation for MKSWAP;
  exclude live owners, use existing layout and ownership, interruption/
  restart tests on disposable media. No unrestricted raw DSK/DRM writes.
- [ ] Wall-clock models: PCLK present/absent, 50/60-Hz scheduler versus
  calendar timing, rollover and loss under load. Preserve accepted
  SETTIME/DATE, TIME36, GETTIME races, privilege and filesystem mtime.
- [ ] Online D6FS packer provider operation (0.9): move extents with
  minimum per-file exclusion; preserve open FILEs, reserved regions,
  exact old/new data, crash recovery and safe concurrent I/O. Reuse
  allocation, block I/O, metadata publication and cache ownership.
  Userspace PACK.D6FS belongs to TODO_USERSPACE.MD phase 8.
- [ ] LOGSTORE/BSTORE: current-source in-flight DEVICE/VOLUME errors,
  dirty isolation, rollback and LOG recovery. Add only missing work;
  do not reopen accepted P1-C wholesale.
- [ ] Ordinary D6FS write/growth fault qualification and recovery;
  existing staged publication does not prove general crash atomicity.
- [ ] Preserve single-user boot and no-data-loss repair interfaces;
  maintenance media and tools belong to userspace phase 8.

## P6. RAM and build accounting

- [ ] Final source-matched maps and live measurements: fixed KCORE,
  selected MRES, transient KINIT, process extents, exact free/largest
  extent, APR rounding waste, owner table, allocation peaks and scheduler
  overhead. Improve compaction/placement only for demonstrated benefits.
  Use SIZEOPT.MD. No further fixed 8K/9K size-only campaign.
- [ ] Preserve KINIT allocation, alignment and stack bounds through
  remaining device fault/root profiles; do not shrink reserves for size.

## P7. Deferred architecture and remaining release features

- [ ] Unified TSFS before 0.9: after KCORE functional freeze/accounting,
  implement compact single namespace/read engine and supported root/
  auxiliary profiles. Sharded-metadata proposal is research, not a
  mandated on-disk format.
- [ ] Type-340/344 light-pen input: hardware-faithful coordinate,
  edge/stop, acknowledgement and resume on AAP without burdening
  ordinary display refresh/PI7.
- [ ] Full KA10 post-0.9: see kcore-todo.md. Basic K17 is distinct.
- [ ] Runtime MRES unload/reload post-1.0; no premature resident loader.
- [ ] Slave reverse interrupts, PCLK delivery variants and later paged
  CPUs only under independent architectural requirements and tests.

Remove completed tasks after source-linked acceptance. Update the
current state in place; keep historical reports in Git. Do not duplicate
userspace tasks or pdp10-doc architecture here.
