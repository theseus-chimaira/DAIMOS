# KCORE - current architecture and acceptance boundaries

The production fixed kernel baseline is approximately 9.5 KW. The
operator retired the 8K/9K size-only targets on 2026-12-11. Current
measurements are in PROJECT-STATE.MD; remaining platform qualification
is in TODO.MD and kcore-todo.md. Detailed architecture and scoped
acceptance are in pdp10-doc/KERNEL and STATUS/KCORE-ACCEPTANCE.MD.

## Resident ownership

- KCORE holds mandatory immediately callable interrupt, process,
  syscall, VM/MM, device and VFS dispatch. Boot-selected optional
  policy/provider engines may reside in MRES; EXEC/RUN remains fixed.
- KINIT discovers and mounts the root, establishes selected services
  and releases boot-only code/data before normal userspace. Keep
  mandatory MonitorFS pinned; runtime module unload/reload is post-1.0.
- Original physical MM owner/type/size/pin records are authoritative.
  A runnable process must own a complete correctly aligned APR image.
  Do not reconstruct owners from stale array slots or unchecked pointers.
- Reclamation, restore, EXEC replacement, failed RUN and terminal
  release require failure-atomic ownership. Publish RESIDENT only
  after complete contents and cleanup; retain the sole source on
  uncertain failure. No freeing or unpinning live unique ownership.
- PI6 scheduler, intrusive run queue and slot-0 service own wakeup,
  request and READY_ONCE publication. Preserve interrupt-safe WAIT
  and event ordering; test reachable interleavings.
- Use existing packed process/MM/mount metadata and bounded dynamic
  slabs. Do not create duplicate registries, permanent scratch or
  per-process fields without a demonstrated requirement and RAM benefit.
- FILE/VFS and storage provider ownership remain distinct. Preserve
  exact-root barriers, provider lifetime, shared-cursor semantics,
  and critical ROOT/BACKSTORE fail-stop. Independent provider failures
  must not corrupt other volumes or dirty cache state.

## Accepted scope

| Contract | Current status |
| --- | --- |
| K01-K09 | Accepted in defined source/profile contracts |
| P0-B | Trusted-operator DTVOL identity/durability accepted; no hardware interlock requirement |
| P1-C | Mixed storage, owner and interrupt isolation accepted in scope |
| P1-D | Dynamic filesystem/controller inventory accepted in scope |
| P1-E | RAW PURE implemented, default-OFF pending release and RAM gates |
| K17 | Basic KA10 64K ONESEG accepted; full KA10 deferred |

The canonical D6 block codec and restricted privileged MEMFS XIP are
integrated. Mutable-memory compression is retired. RAW PURE, ordinary
swap and compressed executable/boot files are distinct retained paths.
Optional zero-tail has its own admission and ownership constraints.
No general compression or dual-format runtime fallback.

## Machine and RAM boundaries

- PDP-6 and KA10 have distinct APR mapping and low-core trap/DMA
  requirements. Preserve machine-specific reservations and common
  process semantics; KA10 high/low segment support is deferred.
  See pdp10-doc/KERNEL/KA10.MD and MEMORY-MANAGEMENT.MD.
- Keep the hard architectural kernel limit below 16K including
  irreducible scratch, the mandatory 32K kernel-only test and supported
  full-system profiles. Full 32K login/DSH is deferred; complete 48K
  boot is a target rather than universal release evidence.
- Keep the existing 0400-octal KINIT stack until measured exceptional
  bounds justify a change. Measure fixed, selected and live RAM,
  transient KINIT, process extents and actual APR rounding separately.
- Use source-matched linked maps and native emulator/device-model
  tests. Physical hardware is not an acceptance requirement.

## References

pdp10-doc/KERNEL/{MEMORY-MANAGEMENT,SCHEDULER,FILE-RUNTIME,D6FS,
SWAPLESS-MEMORY,DECTAPE,KA10,D6CODEC-PRODUCTION}.MD and the acceptance
and resident-size references under STATUS/. See SIZEOPT.MD for
measurement rules; actual open work stays in TODO.MD.

Update accepted boundaries when they change; retain completed
optimization experiments and superseded milestone reports in Git.
