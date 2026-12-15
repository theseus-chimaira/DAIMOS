# DAIMOS KCORE optimization: shared agent contract V1

2026-12-11 production scope (supersedes the 2026-12-10 size campaign).
Read this contract, the active TODO and current source before proposing
or implementing a change. All sizes are decimal
36-bit target words unless explicitly marked octal. This is a working
specification, not a release signoff or a second backlog.

## 1. Objective and non-negotiable constraints

Stabilize the fully linked, permanently fixed KCORE on BOTH PDP-6 and
KA10 near the integrated V35-P1 size of approximately 9.5 KW. Do not
pursue the former 8K or 9K targets; correctness fixes may change size.
No material functionality loss, reduced public limits, weakened error,
permission or ownership checks, or artificial benchmark-only build.
RAM first, execution speed a close second, disk size secondary. Fix
compiler/assembler/linker defects at the owning source before optimizing
around them. Use existing library leaves and representations; avoid
workarounds, feature creep, duplicate implementations and unnecessary
verification mechanisms. Ask whether existing policy suffices first.

| Metric | Rule for this campaign |
| --- | --- |
| `__kcore_low_end` | Measure and report; V35-P1 PDP-6 022602, KA10 022622 (octal). |
| KCORE linked span | End minus octal 062 (=50). Includes TEXT, DATA, BSS. V35-P1 PDP-6 9552, KA10 9568 words; approximately 9.5 KW production target, no 8K/9K gate. |
| Configured KCORE+MRES | Measure and disclose separately; not required to shrink for each KCORE improvement. |
| Whole physical RAM | Measure actual installed MRES, persistent/dynamic extents, scratch, stack, alignment and peaks; disclose tradeoffs. |
| Historical permanent-image gate | `PERMANENT_LAST` / `MULTI_LAST` < octal 040000 (16384). Existing release gate remains recorded, not the optimization target here. Do not silently relax it. |
| Minimum machine profile | 32K PDP-6 kernel-only correctness required; full 32K ROOT/LOGIN/DSH remains deferred, distinct from fixed KCORE. |

User decisions: the production scope applies to both CPUs; keep the two implementations
as close as possible. Use common source and the PDP-6 instruction subset
except for demonstrated hardware differences, with narrow machine
boundaries. No independent KA10 rewrite or new architecture abstraction
merely to reduce size. The total linked kernel size is not necessarily
an optimization goal. Genuine boot-selected optional MRES extraction is
eligible even if aggregate package size does not shrink; report all
costs and actual installed memory. Never move mandatory EXEC/RUN into
MRES or hide obligatory fixed storage to game the metric.

Final release sweep follows functional acceptance or explicit deferral
per TODO.MD P6. Isolated research/candidate measurement may proceed now;
do not promote optional features or claim release acceptance from a
size result. Preserve current public ABI and supported CPU profiles.

## 2. Source precedence and operating rules

Current user decisions and active scope/TODO define requirements. Current
source, build graph, maps and reproduced tests define implementation.
Resolve contradictions explicitly; never infer that an old PASS applies
to a changed build. `PROJECT-STATE.MD`, `KCORE.MD`, `TODO.MD`,
`kcore-todo.md`, `SIZEOPT.MD`, `TODO_USERSPACE.MD` are the DAIMOS entry
points. pdp10-doc `STATUS/SCOPE.MD`, `STATUS/KCORE-ACCEPTANCE-V15.MD` and
subject references are the stable documentation. Older v1676 branch
status and pre-V326 KCC-default statements are historical. The local Git
ref `archive/documentation-before-v15-20261209` preserves previous
documentation; pre-v1676 chronicle: `git show 738c79c5:KCORE.MD`.

Work through Devspace in `$HOME/git`; use isolated worktrees, private
build directories and `$TMPDIR` (default `$HOME/tmp`). Utilities under
`$PDP10_PREFIX`. C99, no complex type, ASCII source, clear comments,
unversioned new source and symbol names. Git identity Theseus <theseus@chimaira.net>.
Never revert unrelated dirty changes, install into a shared toolchain,
push, merge or delegate further without the coordinator's decision.
Tests in daimos-testkit (OS and guest-native integration); standalone
CPU/compiler/assembler/ABI tests in pdp10-testkit. Accepted stable
documentation belongs in pdp10-doc; handoffs/agent tasks stay here.
Work directly with DevSpace tools. No Pi or external model delegation;
Codex only on an explicit current-task request under AGENTS.md.

## 3. Machine, ABI and interrupts

PDP-6: 36-bit words, 18-bit addresses and halfwords, sixteen ACs (octal
0..17), AC17 pushdown pointer. Kernel C ABI generally AC0..AC7 scratch,
AC10..AC16 preserved; respect documented leaf/skip conventions. No
globally free AC. Target unsigned long/kword_t occupies one word; host
byte sizes are irrelevant. Prefer natural halfword, skip, BLT, LDB/DPB
and word operations only where legal for both CPUs. Prove live ACs,
flags, skip semantics, relocation and stack effects before changing.

PDP-6 and basic KA10 use contiguous relocation/protection, not paging.
APR user mappings require 02000 octal=1024-word granularity/alignment;
ordinary MM allocation is word-granular. Keep generic VM semantics
independent of machine representation. KA10 K17 v1974 ONESEG baseline
is accepted; full dual relocation/high segment, KI10 paging and broader
KA10 support remain separate post-0.9 work. Do not add a generic paged
allocator or widen contiguous MM descriptors for future hardware.

User is preemptible; ordinary executive code switches at blocking or
explicit scheduler transitions, not ordinary quantum expiry. PI6 owns
scheduler/clock and software wakeups. Preserve storage PI2/PI3/PI5,
PDP-6 DCS PI4, DPY PI7 and other actual device-level contracts. Avoid
global PI exclusion across slow copies and I/O. CPU mode alone does
not determine AC17 ownership: monitor entry/return/initial EXEC and
nested PI must maintain `mach_stack_state` logical/physical ownership
and saved-level bits in the exact safe ordering. Never suspend an
incomplete executive transition or push through logical user AC17.
See `core/kcore_pi_pdp6.s`, `proc/mach_user_pdp6.s`, `proc/proc_pdp6.s`;
pdp10-doc `KERNEL/MEMORY-MANAGEMENT.MD` (2026-12-02) and
`KERNEL/MM-FREE-PI6-DSH-20261207-V39.MD`.

## 4. Fixed core, optional providers and policy

KCORE: mandatory immediately callable trap/PI, syscall, scheduler,
process, MM/VM, RUN/EXEC, FILE/VFS/IPC and essential provider/device
dispatch/ownership. KINIT is disposable boot code: stage1 loads combined
image; KINIT installs initialized KCORE, clears BSS, runs MINIT, installs
selected MRES and reclaims boot-only storage. `core/kcore_end.s` is last
link object, with zero-word exclusive boundary symbols
`__kcore_low_init_end` and `__kcore_low_end`. `mm_extents` aliases the
latter; KINIT reserves actual capacity after the fixed image, not a
statically linked maximum table. Account for that RAM separately.

Fixed decoder/low-core ABI: PDP-6 060/061 reused for APR shadow and
idle-stack base (cleared by KINIT). Shared stage1/runtime decoder
occupies 062..0146 inclusive, 53 words. KA10 060/061 unassigned trap,
0147 APR shadow, 0150/0151 and 0152/0153 DF10 command/completion pairs;
ordinary KA10 code starts at 0154. Link checks enforce this geometry.
Do not duplicate the decoder or alter low core without proving boot and
runtime compatibility. D6 block LZ/RLE v1421/v1464 is canonical; D6LZ36
retired from active producer/boot/runtime, no dual-format fallback.

MRES: boot-selected, relocated, resident providers; install above
KCORE, publish numeric services and PI bindings via MINIT. Installed
TEXT/DATA/BSS counts as RAM; headers/relocations discarded after boot
do not. Keep absent provider safe, service targets and dependencies
valid. Runtime MRES unload/reload post-1.0; do not introduce a loader.
Genuine optional engines may move, mandatory immediate paths may not.
PID1 INIT owns administrative mount/activation policy (SYSTEM, FSTAB,
INITTAB, PASSWD); KINIT owns detection/root and service preparation.
Critical root or active/still-owned BACKSTORE loss fails closed;
secondary loss must not stop healthy root. Trusted operator tape
retention/discard is policy, no new hardware interlock requirement.
See `modules/module*`, `mm/mres*`, pdp10-doc `KERNEL/DAIMOD-LAYOUT.MD`.

## 5. MM/VM and process lifetime

`mm/mm.h`, `mm/mm_pdp6.s`: authoritative sorted extent registry, free
gaps implicit, up to 3 arenas. Two words per extent: span LH size/RH
base, meta LH pins/type/RH owner. Current capacity boot-selected;
MM_MAX_EXTENTS=136, bootstrap default32. Actual capacity is
2*proc_slots_for_core(core_words)+8, not a fixed 32 descriptors.
The slot policy uses eight slots at 32K and two more per complete
additional 8K, capped at 64; the 256-slot format limit is not a
boot allocation. Count defines live records, not stale
array slots. Types PROCESS, MODULE, KERNEL_DYNAMIC, PACKED_PROCESS.
NOMEM=-1, FRAGMENTED=-2, DESCRIPTORS=-3 pressure; INVAL=-4, BUSY=-5
hard refusals. Do not hide hard refusal by reclaiming another owner.
Exact owner/type/base/size and required pin state must precede mutation,
with atomic check/commit and checked rollback. Do not move current,
pinned or packed owners as ordinary VM. PI6-only exclusion for proved
MM paths preserves device progress and prior interrupt masks (v39).
Do not introduce a second ownership registry.

`proc/proc.h`: three-word descriptor (meta, vm_state, sched), boot-sized
table; slot0 idle/service; highest two slots root-reserved. SIDL is not
runnable; SRUN only after complete valid image/u-area/context.
FREE=0, SIDL=1, SRUN=2, SLEEP=3, ZOMB=4, STOP=6; code 5 is
not a defined active scheduler state. Do not add
a legacy SSWAP scheduler state. Storage mode and transition flags
are independent of scheduler state. The boot-sized two-bit storage
map has 18 slots per word: RESIDENT=0, DISK=1, PACKED=2.
Code 3 is not an active storage mode.
Stable nonmoving u-area stays resident during swap, 0510 octal=328
words. Overlaid user/executive saved AC image; FDCTL 024, cwd 025,
16 two-word FILE entries from 026, credentials 066, finalizer/escrow
067, private stack base 070, last legal push 0505, backing 0506, BRK
0507 (octal). Private executive stack 0415=269; idle and KINIT default
0400=256. Separate user stack. Do not shrink reserves without real
abnormal paths, nested PI and pressure bounds; do not add per-slot
fields when mutually exclusive existing storage can safely serve.

RUN/EXEC/EXIT/WAIT/fatal cleanup conserve exact VM/u-area/backing
owners, pins, FILE/PIPE refs, job/session/domain identity, zombie
status, parent/orphan notification. PREVM/post-VM failure phases retain
original authority and exact escrow/status; bounded idle retry, 17-bit
clock wrap and quarantine for permanently ambiguous ownership. Never
free twice or force a unique owner free. K01-K04 closure v1718/v1730/
v1803/v1801. Automatic OOM victim killing stays disabled; requester
refusal is not authorization to kill foreign processes.

## 6. Process, EXEC/RUN and scheduler

RUN creates child; EXEC replaces current image. Both resident. Reuse
common loader and genuinely identical validation/leaf operations but
preserve distinct transaction boundaries. `proc_run.s`, `exec_load.s`,
`exec_lowmem_pdp6.s`, `exec.h`, `syscall.h`, `vm_pdp6.s`: validate full
bounded launch packet and counted SIXBIT path/argv/env, FD mappings,
regular executable/execute permission, canonical three-word DXR header and
payload/compressed bounds,
backing lease/namespace identity and RT_REQUIRED before VM admission.
RUN publishes inherited refs only after all mappings validate, then
complete u-area/startup/scope before runnable publication; failure
restores slot and refs. EXEC normally stages complete new VM before
destroying old; destructive lowmem retry copies validated launch block
into owned dynamic storage and retains transaction hold. -1 before
destructive commit; -2 after commit is fatal, not resumable old image.
Preserve old/new PURE backing holds and exact rollback; never retain
stale user pointers after VM movement/replacement. Preserve public
entry/stack/argc/argv/envp ABI and existing launch bounds.

Keep native syscall selectors, range mapping, errors, UID/GID/umask,
groups/sessions/domains, controlling tty/foreground job, event masks
and delivery, STOP/CONT, WAIT, BRK, IPC, FILE/VFS. No broad SYSCTL/DEVIO.
Normal scheduler: nice/recent CPU, cyclic fairness, resident preference
only at equal score, four-tick quantum, O(1) ordinary tick with timer
frontier and 17-bit wrap. READY_ONCE after restore: verify in-range,
runnable, resident and nontransition, dispatch once then clear; no
immediate reswap starvation. Slot0 serializes restore/finalizer work;
do not invent user concurrency inside a serialized restore.
RT: one root-claimed owner word, no separate queue or per-process cost.
Runnable RT owner outranks normal, no timeslice preemption; interrupts
remain enabled. Blocking permits normal progress, wake via PI6, swapped
RT uses same restore with preference. DXR RT_REQUIRED reserves before
load, exclusive/root-only. Disable/yield/exit/fatal release; operator
CTY Ctrl-backslash revokes even if normal users are starved. Preserve
normal peer progress, not an invented guarantee of full peer completion.

## 7. FILE/VFS/IPC, storage and optional memory services

One canonical vnode (provider, local kind/mount, index). VFS mounts
boot-sized dynamic metadata, logical 26-volume capacity not hardware
count. Retain mount identity including high bits, directory traversal,
symlinks, permissions, lock conflict identity, namespace epoch and
backing/source lifetime; no duplicated namespace/owner tables. FILE
has 16 two-word descriptors per u-area, ordinary independent offsets
on DUP/DUP2/RUN; explicit shared cursor promotion V145 (3 dynamic words,
refcount/lease, checked close/refusal). Preserve provider locking over
sleep and correct request AC restoration. Fatal-other close uses
explicit victim table, never changes global current file_table across
a blocking provider. Retain descriptor on failed sync/MM release.
See `fs/file_runtime.s`, `fs/vfs.s`, `fs/fs_mres.s`, `file.h`, `vfs.h`,
pdp10-doc `KERNEL/FILE-RUNTIME-V321.MD` (V145/V149 included).

Native I/O transports opaque 36-bit words. One eight-word ring in a
14-word object for anonymous PIPE and named FIFO, reference/event
semantics, short positive transfers, sleep only without progress,
EOF/broken-pipe behavior. READCHAR/WRITECHAR adapters use same queue;
V149 explicit nonfatal control-write modifier only on valid word-pipe
write; ordinary broken pipe retains fatal event. Never silently lose
named FIFO list or last refs on refused MM free. Formats/device own
framing, not PIPE. `pipe.h` comment saying words 6..15 is inconsistent
with eight payload words; trust actual layout/implementation, not typo.
SIXBIT/S6REC, 7-bit terminal, 8-bit paper tape, 12-bit card: fixed-width
packing, no generic resident stream codec. TTY canonical/raw editing,
signals/EOF, job ownership, routing, bounded buffers and wakeups.

D6FS native writable disk; DTFS native writable tape, TSFS boot/read;
TENEX/ITS foreign DTFS personalities disabled. DTVOL2 durable WRITE_INTENT
and verified CLEAN, failed/dirty reel quarantine; DISCARD must not read
replacement, independent mount validation afterwards. BLOCKSET logical
stripe/map and BADMAP optional; no phantom devices. AUXSTORE independent
raw DSK/DRM (KA10 RM10) regions for BACKSTORE/LOGSTORE/CACHESTORE;
legacy D6FS tail fallback. BACKSTORE shared contiguous-run bitmap for
raw swap and MEMFS authoritative backing; preserve reserve, ownership,
critical fail-stop. BCACHE clean-only/write-through, shared 128-word
`fs_block_workspace` slot0 plus optional dynamic slab; no dirty cache,
swap/log bypass it. LOGSTORE checked recovery/commit, no new cache pool.
MEMFS explicit activation; lowmem no auto MEMFS; persistent snapshot
data/namespace then checked header, invalid/incomplete ignored; volatile
RAM-only permitted. Restricted privileged MEMFS XIP only qualified
nonwriting certified pinned source, not general writable zero-copy.
MonitorFS sole state FS (`/PROC` alias), derive NAME/CMDLINE/ENV/PIDS
from live state, no extra permanent copies; optional MRES already split.

RAW PURE opt-in swapless: discard immutable prefix, exact mutable suffix
as PACKED_PROCESS, restore full aligned APR from authenticated backing;
separate disk swap remains raw. K05-K09 closed v1959 in scoped contracts,
RAW default OFF pending root/KCC/net RAM/release gates. Mutable-memory
compression (mode3) is retired; historical K10-K16 mode3 work is not
a current implementation requirement. Preserve RAW default OFF, slot0
FULL, READY_ONCE, exact source/pin/owner and escrow,
known-pin rollback, bounded retry, HOLD quarantine, nonresident TERM,
EXEC and finalizer conservation. Do not enable by size patch or add
compressed disk swap. Strict TSFS swapless boot may omit disk SWAP
package only under existing policy, not from general configurations.
Unified TSFS follows KCORE functional freeze before 0.9; no FS redesign now.

## 8. Acceptance and reporting

Always compare same source/profile/compiler/toolchain/config with a fresh
private build; record exact commit plus dirty diff, flags, hashes, map
and artifact paths. Use actual folded link, not sum of input objects.
Both CPUs must retain their supported functionality. Justify any RAM
increase required by correctness, and avoid size-only changes. Report fixed endpoint and TEXT/DATA/BSS, actual MRES selection,
per-slot/heap/stack/peak and speed/PI-latency delta; aggregate package
growth alone is not an automatic veto. Demonstrate any additional actual
RAM cost and ask coordinator to decide tradeoffs. Retain current 32K
kernel-only and applicable 48/64/96/256K full-profile evidence. Emulator/device-model evidence, not physical hardware, is required.
Run targeted source-linked/native tests plus real guest lifecycle/fault
paths for changed ownership/PI/IO; include negative controls, known
baseline failures, timeouts and rollback. Never weaken a test to pass.
GCC default PDP-6 cross compiler, KA10 default KCC, independent KCC
selfhosting/acceptance maintained. Build both machine/compiler paths
as appropriate; no silently stale compiler caches. See active TODOs
and the V35-P1 baseline for reproducible measurements and tests. Do not claim
completion until the relevant current-source gates really pass.
