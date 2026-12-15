# DAIMOS

DAIMOS is a small multiuser operating system for the 36-bit PDP-6/PDP-10
family, designed for the PDP-6's memory and CPU constraints. The goal
is a native development system capable of editing, building, linking,
installing and running its own software. The 0.9 release is not yet
qualified.

## Documentation

- [PROJECT-STATE.MD](PROJECT-STATE.MD): current implementation and
  source-qualified acceptance; not a change log.
- [TODO.MD](TODO.MD), [kcore-todo.md](kcore-todo.md): kernel and platform
  work. [TODO_USERSPACE.MD](TODO_USERSPACE.MD): userspace/toolchain roadmap.
- [KCORE.MD](KCORE.MD), [SIZEOPT.MD](SIZEOPT.MD): resident boundaries
  and RAM measurement rules.
- pdp10-doc: detailed architecture, hardware, language, ABI and tool
  references. Native manuals remain in `userland/manual`.
- daimos-testkit: OS and native guest integration tests;
  pdp10-testkit: independent compiler, assembler and ISA tests.

## Hardware and execution targets

The PDP-6 is the primary target; basic 64K KA10 ONESEG is accepted in
its defined scope. Full KA10 and later backends are separate work.
32K 36-bit words is the mandatory kernel-only profile; full 32K
LOGIN/DSH is deferred. Full-system acceptance is profile-specific.

| Device class | Supported interface or driver |
| --- | --- |
| Console and clock | CTY, APR line clock; PCLK calendar/time |
| Root/block storage | Type 270 disk, DECtape, DRM236 drum |
| Disk/drum | Multi-member block sets; Type 167/236 root, swap, cache, MEMFS backing and LOGSTORE |
| Tape | DTC DECtape, MTC magnetic tape; native DTFS/TSFS |
| Terminals | DCS and GE through common TTY |
| Paper tape | PTR reader, PTP punch |
| Printer/cards | LPT, card reader/punch |
| Display | DPY, WCNSLS, OCNSLS |
| Slave | SLV |

Support means an implemented interface, not exhaustive device or
physical hardware qualification. No physical PDP-6 is available;
SIMH is the reference system emulator, AAP an independent focused
processor/device model. Prefer original hardware behavior to emulator
specific dependencies.

## Architecture

Native process hierarchy, credentials, sessions, groups, domains,
controlling terminals, events and a small real-time extension;
relocation/compaction/pinning/swap with a replaceable VM boundary;
VFS, D6FS, MEMFS, DTFS/TSFS, MonitorFS and /DEV; 36-bit word pipes
and FIFOs; SIXBIT/S6REC text with ordinary word-stream regular files;
layered block storage, asynchronous device I/O, cache and LOGSTORE.
Boot uses transient KINIT and selected MRES services, then INIT/LOGIN.
Canonical D6 block compression supports boot/executable/storage paths;
mutable-process compression is retired. See KCORE.MD for boundaries.

## Toolchain

Use the qualified toolchain under `$PDP10_PREFIX` (default `$HOME/cross`).
GCC is the default PDP-6 cross compiler; `COMPILER=kcc` selects KCC.
The KA10 default and independent native KCC self-hosting ABI remain
separate. Do not silently rebuild native KCC/DAS overlays or KCC libc
with a different ABI.

| Tool | Purpose |
| --- | --- |
| GCC / KCC | Cross compilation / independent native C compiler |
| DAS | Assembly to DOBJ1 |
| DLINK / DARC | Native DXR/kernel/MRES linking and DARC1 archives |
| PDP10-OBJDUMP | Object and relocation inspection |
| P10FOLD / P10OBJOPT | Relocation-aware folding and machine-code optimization |
| S6TEXT / CSIX | Native text/source conversion |
| MKD6FS / D6FSCK | Filesystem image creation/check/repair |
| Media tools | Disk, drum, tape, boot, swap and LOGSTORE images |

Install daimos-tools into `$PDP10_PREFIX` before building or
installing DAIMOS. Common host executables, format headers and
shared SIXMD descriptor sources have one owner: daimos-tools.
DAIMOS `tools/host` contains only its OS-specific build helpers
and programs (MKDTFS, MKAUXSTORE, CSIX). Native object tools remain
in `userland/toolchain`. DAIMOS does not install or remove the
common host tools.

## Release scope

Native DSH, core utilities, ED and VI/EX, MAKE/DAS/DLINK/DARC, native
KCC and libraries, system administration and installation/recovery.
The final source distribution must include all native sources, headers,
Makefiles and bootstrap inputs needed for a clean native rebuild, not
host-only tools or tests. Unified TSFS remains a pre-0.9 task. The
release work order and exact requirements are in TODO_USERSPACE.MD.
