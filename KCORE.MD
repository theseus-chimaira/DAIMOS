# V20261211.37 - Fixed KCORE production baseline

The operator selected approximately 9.5 KW, retiring the former 8K/9K
size-reduction objectives for both PDP-6 and KA10. The V35-P1 integrated
kernel remains the production source baseline: 9552 PDP-6 and 9568 KA10
fixed linked words, including TEXT, DATA and BSS. Preserve the newer
scheduler/atomic wait changes and all necessary kernel functionality.
Functional qualification, real RAM accounting and compiler/assembler
correctness take priority; no artificial padding or size-driven code
extraction. Existing 32K kernel-only and architectural memory gates
remain distinct. See PROJECT-STATE.MD and TODO.MD for evidence and open
release qualification.

# V20261210.9 - Mutable-memory compression retired

The operator removed all runtime compression of mutable process memory.
Mode3, PBM build variants, their codec, DROP/FULL/TERM and recovery
implementations are no longer supported. RAW PURE (uncompressed retained
suffix), ordinary disk swap and compressed DXR/boot files are distinct
and retained. The former TX2 marker has no runtime effect. The historical
compression reports are retained in Git history, not as release gates. See PROJECT-STATE.MD and the current open-work TODOs.

## Current RAW PURE status

K01-K09 and the basic native KA10 ONESEG K17 milestone retain their
previously accepted scoped contracts. The remaining release and RAM
qualification work is tracked in TODO.MD and kcore-todo.md. RAW PURE
remains opt-in. The retired compression experiments are available in
Git history, not part of the current KCORE contract.

## Historical implementation record

The following pre-retirement mode3 reports are historical only.

# RAW PURE Git consolidation in main v1809

All named DAIMOS and testkit topic heads are ancestors of
their local mainlines after the v1809 fast-forwards. RAW PURE
and bitmap mode3 remain default OFF. The integrated v1808
PURE MRES fixes missing READY_ONCE after a committed
restore's lost success reply and removes one instruction.
The combined native v1808 matrix and fresh default-OFF build
PASS. Earlier bounded physical 48K GENERAL/STRICT and 64K
TSFS results remain valid within their recorded scope.
K05 implementation closed in v1916: the optional PURE reclaim
entry propagates hard MM refusals and stops pressure on ambiguous
DROP ownership. K06 implementation closed v1922; K07 executable
backing lifetime and K08 scheduler integration closed v1947. The
v1945 repeated breakpoint foreign witness remains withdrawn; v1947
verifies genuine later foreign refusal, pinned FULL PI6, independent
peer execution, original-medium READY_ONCE dispatch and exact WAITs
with complete resource conservation in one run. K09 functional production acceptance closed v1959. K17 basic native
KA10 boot and PDP-6-equivalent operation are mandatory for 0.9; full
KA10 support is post-0.9 (v1960 scope decision, see kcore-todo.md).
K17 scoped native KA10 functional gate closed in v1974. K10 current
RUN/EXEC executable admission closed v1976; +29 KCORE words, zero BSS
or per-process growth, mode3 not enabled. K11 bounded bidirectional mask-directory codec leaf closed v1977:
395 staged instruction words, zero DATA/BSS; native PDP6/KA10 and
negative controls PASS. K12 staged prefix-only lease closed v1978:
exact once-pinned original APR, four-word caller-stack identity, dirty
escrow and checked RAW cancellation; +414 staged TEXT, zero DATA/BSS.
No allocation or new descriptor. Default RAW object byte-identical.
K13 staged atomic bitmap DROP closed v1979: exact candidate comparison,
one descriptor shrink/type/pin transaction, exact witness before mode3
publication. Native reclaim tests and six unsafe controls PASS. Combined
incremental staged TEXT1135, zero DATA/BSS; no installed mode3 link.
K14 staged bounded directory FULL restore closed v1980: shared bounded
DXR loader and MM owner proof, disjoint pinned APR, PI-enabled decode
and compare, atomic finish; native PDP6/KA10 each52 calls and six
unsafe controls PASS. Incremental K14 TEXT872, cumulative staged2007,
zero DATA/BSS. K15 staged slot-zero service v1981 selects directory
restore and checks clean retry under PI; +173 staged TEXT, native
PDP6/KA10 each46 calls and five unsafe controls PASS. v1982 exact
terminal span escrow reuses dying BRK word0407; PREVM preserves
status and original extent. Staged VM destroy delegates validated
nonresident terminal release, saves8 TEXT. PDP6/KA10 each65 direct
+65 VM calls, six unsafe controls PASS. +336 MRES TEXT (combined2516),
zero DATA/BSS. Default VM gate and RAW FULL DOBJ byte-identical.
v1983 source-built experimental directory package: GCC3258->5359,
KCC3885->6401 resident MRES, fixed KCORE -8, no BSS/per-slot growth.
Both compiler mode-switch checks PASS. Strict swapless TSFS only,
default OFF. 64K physical SIMH installed PURE and admitted three
children before bounded timeout; no mode3 lifecycle acceptance.
v1984 actual matched 64K pressure: directory8 vs RAW9 children;
7 bitmap239 vs RAW3584 (full4096), equivalent net21322 words saved,
but largest aligned gap3584 despite31078 free. Capacity regression;
bitmap consolidation/placement required. Actual slot3 FULL/finish
and 8/9 checked guest WAITs observed, final MM/HALT not captured due
observer formatting error. RT fallback correction +2 optional TEXT,
GCC/KCC native regression PASS. K15-K16 remain open for actual PI6,
READY_ONCE, EXEC/nonresident terminal/finalizer, uncertain recovery,
placement, latency, stack and physical net capacity.
v1985 atomic lower-sector placement at original DROP, no extra owner,
scratch or permanent word; existing exact commit/escrow proof extended.
GCC/KCC native25+4+2 calls/CPU and six mutants PASS. Source-built
GCC5460/KCC6504 MRES; fixed KCORE and RAW packages byte-identical.
Matched 64K capacity gate PASS:12 children (fixture cap) vs9 RAW/8
old placement, four239-word bitmaps and seven resident children.
Actual moved-source FULL/finish, all12 checked WAITs, exact final MM
and normal HALT. Net equivalent RAW11186; no measured maximum.
v1986 actual native selector + service GCC/KCC PDP6/KA10 each44
selections/16 services, six unsafe mutants per compiler reject.
Unchanged 64K physical image actual PI6 during pinned mode3 restore,
READY_ONCE, first dispatch, guest data, all12 WAITs, final MM/HALT
PASS. Ten corrupted trace controls reject. Healthy PI6/READY_ONCE
gate closed, zero production growth. v1987 unchanged 64K actual
stopped user-mode foreign TERM of three251-word mode3 owners without
restore; all10 stopped TERM/WAITs. Slot3 restored251->4096, then
actual marked-to-unmarked EXEC2048 with same slot/u-area, changed
backing record, no reservation; all12 WAITs, final MM/HALT PASS.
Eleven corrupted trace controls reject, native regressions PASS.
Healthy EXEC/nonresident terminal accepted. v1988 complete original
finalizer native GCC/KCC PDP6/KA10 each21 calls, eight mutants reject.
Actual 64K known-pin PREVM fault slot4 063000/251, real idle retries
16->32->64, exact span/payload/status, release test pin and original
retirement. All12 WAITs, restored EXEC, final MM/HALT, eleven trace
controls PASS. Known-pin physical PREVM gate accepted. K16 uncertain
recovery, physical FULL faults, 48K/real DSH and latency/stack remain
open. No production growth. v1989 staged exact FULL escrow uses
word067 count/phase and aligned BRK floor bits for target index;
original current break preserved. Known-pin rollback phases revoke
authority before MM operation and rearm only exact unchanged witness.
Host16,777,216 round trips, native82 FULL/80 explicit recovery
calls per CPU/compiler, nine unsafe variants reject. GCC+377/KCC+458
optional FULL TEXT, zero DATA/BSS/per-slot; OFF byte-identical.
v1990 opt-in linked package and original idle service accepted
natively. HOLD clears retry bit; only exact PAIR/FREE/SOURCE arm
original clock, tagged mode3 rollback and RAW coexist, no READY
or cursor change. Native82 FULL/80 explicit recoveries/127 service
and deadline calls per CPU/compiler, eight unsafe variants reject.
Linked GCC5460->5917/KCC6504->7055, BSS0; OFF/ON fixed KCORE
byte-identical. New flag defaults OFF. v1991 actual 64K GCC
known-pin PAIR rollback accepted, original idle ticks21375/21407,
three scoped MM leaf refusals, exact MM/heap/payload, normal
restore/EXEC/all12 WAIT/final HALT. Matched12 children, free
1789->1332, largest aligned512 unchanged. No production growth.
FREE/SOURCE physical faults, dirty DROP/source loss and broader
K16 remain open.
At these historical milestones, RAW PURE and mode3 were default-OFF.
Current RAW PURE remains opt-in; mode3 is retired. Statements below
distinguishing an unmerged PURE branch from main are historical, not
current ancestry. See
the historical DAIMOS Git record `bfab59f3e37b6a3d4224c11330bf194303763601:design/daimos-branch-consolidation-v1809.md` and
`archived historical report (V1808)`.

# DAIMOS KCORE - architecture, accepted boundaries and RAM state (v1676)

Historical engineering consolidation, 2026-11-19, with later dated
updates. Stable architectural constraints remain applicable where not
superseded by current source, the production scope above and
`pdp10-doc/STATUS/SCOPE.MD`. The authoritative open backlog is
`TODO.MD` and `kcore-todo.md`; `PROJECT-STATE.MD` records current
source-qualified results. Earlier implementation statements and
measurements below are historical, not a second current specification.
In particular, K01-K09 and basic K17 closed in scoped contracts, the
PURE branch was integrated, and mutable-memory compression was retired.

## Historical record and scope of this cleanup

The original 11,181-line KCORE chronicle, **including the existing local
edits before this cleanup**, remains recoverable without a separate
handoff artifact:

    git show 738c79c5:KCORE.MD

It contains 541 dated milestone headings, intermediate compiler/guest
experiments, implementation measurements and obsolete open checkboxes.
The accepted results remain in Git, `PROJECT-STATE.MD` and individual
versioned design reports. This cleanup changes **documentation only**;
it does not change a kernel object, simulator, ABI or test result.

At the time of the v1676 engineering cleanup there were
two distinct development states (now historical):

- **`main`** was the accepted PDP-6 KCORE baseline through the v1604
  cross-target PURE architecture review, plus later independent toolchain
  work. Its linked default kernel has not merged v1611-v1674 PURE.
- **`kcore-pure-reclaim-pressure-v1673-20261118`** was the unmerged
  PDP-6 PURE development branch. Its accepted v1674 RAW 48K physical
  work is recorded at `ae03d40f` and in
  `archived historical report (V1674)` on that branch.
  A successful feature-branch guest is not evidence that `main` boots
  the same configuration or that KA10 and mode3 are accepted.

## KCORE fixed-residency and machine-specific boundaries

- Since v1961, fixed KCORE begins at octal 062 on the PDP-6, reserving
  060/061 for the KA10 unassigned-instruction trap. Stage1 and runtime
  share exactly 53 decoder words at 062..146. Stage1 initial read-in
  remains 060; its late handoff is outside the decoder destination.
  The KCC fixed image remains 11114 words including BSS (10843
  initialized), with all 462 common map symbols shifted by two. Native
  PDP-6 256K compressed KINIT entry and 64K raw TSFS INIT pass; no
  native KA10 boot is claimed yet. v1962 reuses 060/061 on PDP-6
  for the APR shadow and idle-stack base; KINIT clears both before
  resident services. Fixed KCORE is now 11112 words (net RAM-neutral
  versus v1959 including low core). v1963 first-user APR descriptor
  correction saves another three words (11109 fixed KCORE). The aligned
  common APR encoding passes native PDP-6 and KA10 ONESEG/TWOSEG probes;
  v1964 native KA10 build completes KINIT and reaches INIT. KA10 fixed
  KCORE is 11120 words (10849 initialized), 11 above PDP-6 (9 trap
  words and 2 BSS cells). No per-process cost. Native shell/process
  lifecycle qualification remains open; PDP-6 images unchanged.
  v1966 K17 requires Type 270/D6FS boot and RC10/RM10 auxiliary storage
  with ordinary swap on KA10. Type 167/236 remains PDP-6-only. The
  RM10 backend belongs in a removable MRES; emulator changes are
  restricted to verified defect fixes. v1967 both TSFS and Type 270
  D6FS root profiles reach INIT without RM10; RC10 final DMA write
  word loss corrected and native boundary transfers pass. Four
  root/drum configurations remain the acceptance matrix; see kcore-todo.md.
  v1968 reserves KA10 DF10 CIA/completion at 150/151 with APR shadow
  moved to 147. Net two fixed words; no PDP-6 or per-process growth.
  Both no-drum roots and physical DMA isolation pass. Additional
  DF10/RH10 drivers must own a pair exclusively until quiescent; no
  future driver allocations yet. v1969 adds a second generic pair at
  152/153, for four words total; ordinary KCORE begins at 154. Both
  pairs passed separate DMA isolation tests. No concurrent qualification.

- KCORE holds mandatory, immediately callable kernel/interrupt, process,
  syscall, VM/MM, device and VFS dispatch. Optional policy and provider
  engines belong in MRES where installation is boot-selected and safe.
  A mandatory syscall such as EXEC/RUN is not made removable to achieve
  a cosmetic fixed-KCORE size reduction.
- Physical PDP-6 MM and user address mapping are authoritative. A user
  process requires a complete, aligned APR image before publication as
  runnable. The PDP-6 relocation/protection register does not define a
  KA10 hardware-neutral ABI; the optional KT10A high/low segments require
  a separate target-specific MM/APR contract.
- Process owner/type/size/pin records in original physical MM are the
  authoritative memory state. A PACKED_PROCESS or in-flight transition
  must not be made runnable or freed by reconstructing an owner from an
  unverified pointer or a stale array slot. The MM count determines which
  descriptors are live; stale contents beyond it are not allocations.
- Reclamation, restore, EXEC replacement, failed RUN and terminal release
  require failure-atomic ownership: publish RESIDENT only after complete
  APR contents and cleanup, preserve retained source on uncertain failure,
  and never silently unpin/free a unique owner that is still in use.
- The original PI6 scheduler and slot-0 service protocol own wakeups,
  requests and READY_ONCE publication. Physical fault testing must use
  reachable interrupt/service interleavings, not assume that a user
  process runs concurrently inside a serialized slot-0 FULL restore.
- Boot-selected process table and VFS mount capacities use packed and
  dynamically allocated metadata where the source supports it. Avoid
  introducing second registries, permanently resident scratch slabs or
  per-process fields unless original ownership cannot express a feature.
  Source reference: `system/kernel/proc/`, `system/kernel/mm/`,
  `system/kernel/core/`, and `system/kernel/ipc/`.

## Historical mainline feature boundaries at the v1676 consolidation

| Gate | Accepted contract | Detailed evidence |
| --- | --- | --- |
| P0-A | Critical ROOT/BACKSTORE failure correctly stops the original KCORE, with source-linked real DSK/DRM and TSFS error paths. | `archived historical report (V1548)` |
| P0-B | **CLOSED v1575** for trusted-operator DTVOL2 durability/quarantine. The operator is responsible for reel retention/exchange; do not revive the rejected hardware-interlock requirement. | `archived historical report (V1575)` |
| P1-C | **CLOSED v1603** mixed physical swap/BCACHE/LOGSTORE/MEMFS and independent owner/PI6/PI2 matrix. Failed critical BACKSTORE I/O fails closed; cache is clean-only WRITE-through. | `archived historical report (V1603)` |
| P1-D | **CLOSED v1601** dynamic FSINFO/controller/root inventory, including genuinely absent controllers, high mount slots and correct physical capacity. A 26-slot ABI is not proof of 26 attached drives. | `archived historical report (V1601)` |
| P1-E | **Historical v1676 state:** architecture reviewed v1604; RAW was then on a separate branch. Later mainline integration and K05-K09 closure are described above. | `1e657c319ba5c580e3fdf3fcb3feb9107dcee61d:design/kcore-p1e-pdp6-ka10-architecture-review-v1604.md` |

Accepted native/physical cases are **version- and source-qualified**;
a historical note saying P0-B, P1-C or P1-D was OPEN does not reopen
these completed feature contracts. New tests may detect regressions,
but are not authorization to recreate superseded design layers.

The production codec is the canonical v1421/v1464 D6 block
format. D6LZ36 was removed from the active Stage-1, runtime and host
producer paths; `pdp10-doc/KERNEL/D6CODEC-PRODUCTION.MD#residual-production-qualification`
records residual source-matched qualification, not a cutover plan. Do not
reintroduce dual-format runtime fallback. Restricted privileged MEMFS
XIP is production-integrated within the v1469-v1485 accepted supported
profiles; this does not assert that arbitrary or writable DXR2 user
images can execute zero-copy.

## Historical PDP-6 PURE branch evidence (before integration)

On the then-unmerged branch, RAW PURE was an opt-in **swapless** process-storage
mechanism. A sleeping/stopped noncurrent process can relinquish its
immutable PURE text prefix while an exact uncompressed mutable suffix
remains a physically owned PACKED_PROCESS MM extent. A later scheduler
service restores the complete APR image from authenticated immutable
backing and the retained mutable suffix, then completes publication.
Disk-backed swap continues to use its independent existing contract.

- The opt-in `DAIMOS_PURE_MRES_ENABLED=1` path, shared immutable source
  guard, RAM-only owner, bounded FULL fallback and terminal cleanup
  have staged native tests and accepted PDP-6 physical guest evidence.
- The strict `DAIMOS_SWAPLESS_ONLY_V1668=1` TSFS/PURE boot omits the
  unused DISK SWAP MRES candidate from KINIT, without removing the
  DSK/DRM LOGSTORE controller services. Its 48K/64K original KINIT
  experiments show **1,877 fewer transient image words** for matched
  GCC lowmem configurations; installed fixed KCORE/PURE and steady
  post-user free memory are unchanged.
- The KINIT diagnostic stack watermark touched index 129 of the
  256-word reserve in tested 48K/64K general/strict boots. This is not
  sufficient to reduce the reserve before abnormal error/root/fatal
  paths are measured; diagnostic instrumentation is OFF by default.
- v1672 sampled 48K/64K RUN/EXIT/WAIT and SYS_MEMINFO/PROCINFO zombie
  accounting. Its 48K four-child MM free was
  27,441 -> 18,193 -> 27,441; 64K seven-child was
  43,793 -> 27,609 -> 43,793. These are checkpoint values, not
  continuous post-user high-water.
- v1673 physically accepted nine RAW PACKED children under APR
  fragmentation, a refused tenth RUN, 128-word prefix savings per
  child and exact owner/pin recovery on EXIT/WAIT, for source-matched
  48K general/strict PDP-6 boots.

### v1674 48K physical committed-MM high-water: PASS

The 2026-11-19 general and strict swapless 48K PDP-6 tests used
**identical KCORE/PURE MRES binaries**, a deterministic PIPE-controlled
nine-child fixture, and 71 original physical MM write watches. Each
source-linked independent trace replayed 3,122 physical MM descriptor
writes across A-to-B-to-C and matched its original physical snapshots.

| 48K physical MM observation | General | Strict |
| --- | ---: | ---: |
| Free before children (A) | 27,339 | 27,339 |
| Free under nine-owner pressure (B) | 2,692 | 2,692 |
| Free after complete WAIT (C) | 27,339 | 27,339 |
| Lowest free **committed** MM count | **1,255** | **1,255** |
| Highest nonfree of 49,152 physical words | **47,897** | **47,897** |
| Source-linked physical MM write events | 3,122 | 3,122 |
| Original extent-count commits | 194 | 194 |
| In-place BRK span changes | 5 | 5 |
| PURE 128-word drop / restore changes | 9 / 9 | 9 / 9 |

The original v1673 owner/PROCINFO/MEMINFO verifier, v1674 trace
verifier, paired general/strict comparison and five physical
write-watch mutations plus forged-report rejection all PASS on both
source-matched recordings. The measured low point is a **committed-MM
event high-water** for this specific workload, not a timing-neutral
instruction/scheduler worst-case bound. SIMH write watches can alter
clock interleavings; intermediate descriptor shifts are not genuine
committed memory consumers. Full detail and binary identities:
`archived historical report (V1674)` on the PURE branch,
and `daimos-testkit/tests/validation/pure-runtime-highwater-v1674/`.

### Historical feature exclusions at this milestone (not current TODOs)

- PI6/scheduler physical fault pressure during simultaneous RAW owners,
  including uncertain MM/source errors, safe TRANSITION/pin recovery,
  READY_ONCE publication and final reaping, remains unaccepted.
- ROOT=auto, disk/drum BACKSTORE and source-matched KCC FULL regression
  with the newer PURE path remains unaccepted, including the distinction
  between a truly swapless tape boot and a disk-backed system.
- Mode3 bitmap compression has staged bounded encoder/restore/terminal
  components but **no accepted live scheduler compression admission**,
  in-place commit/release or full compressed RUN/EXIT/WAIT/PI6.
  `DAIMOS_PBM_V1667=0` remains the production default.
- The KA10 backend and optional KT10A high segment are not validated by
  PDP-6 success. Mainline integration is a separate controlled step.

## Boot and memory targets

- The current target is **48K physical words for a complete boot**;
  physical 64K/96K/128K/192K/256K profiles are accepted only within
  their individual release/test contracts. Do not derive a broad
  minimum from an isolated native fixture or larger-memory boot.
- **32K kernel-only correctness tests are mandatory.** Full 32K
  ROOT/LOGIN/DSH boot is deferred. The former 8K/9K fixed KCORE shrink
  targets are retired, not deferred requirements.
- Measure permanent KCORE, installed MRES, KINIT transient image,
  original MM owner extents, APR alignment/rounding, process u-area,
  startup stack, and largest physical free extent separately. A smaller
  KINIT package does not necessarily yield more post-user free RAM.
- Historical linked sizes in the old chronicle are conditional on
  GCC/KCC, root type, RAM and source/toolchain revision. They are not
  a live size report: obtain fresh identical-link maps before claiming
  savings or changing strict placement.
- Preserve the proven KINIT 256-word default stack until real exceptional
  control-flow traces support a safe smaller value.

## Post-feature-freeze RAM optimization

RAM footprint is the primary optimization metric, execution speed
second, disk footprint third. First eliminate unnecessary permanent
state and duplicate operations at the source, then evaluate relocatable
MRES, dynamic mount/MM metadata, source-level EXEC/RUN consolidation,
APR placement and process/file descriptors. Do not move mandatory
syscalls into removable modules or introduce RAM-expensive indexes
without measured benefit.

`SIZEOPT.MD` contains the detailed deferred source and link census.
When P1-E is accepted or explicitly limited, remeasure each candidate
in matched KCORE/MRES/KINIT maps and physical pressure boots. For
p10fold/p10super, preserve relocation/anchor integrity, natural MRES
dependencies and hot JRST paths. The older exploratory >20-net-word
cold-path threshold is a selection heuristic, not authorization to
fold live code without correctness tests. Runtime MRES unload/reload
is **post-1.0** and cannot compromise installed mandatory services.

## Reference index and update policy

- **Active work:** root `TODO.MD`, `kcore-todo.md` and
  `TODO_USERSPACE.MD` for userspace and shell tasks.
- **Detailed implementation state:** root `PROJECT-STATE.MD`, which
  records versions, acceptance provenance and late regressions.
- **Historical pre-integration mainline/PURE branch evidence:**
  `archived historical report (V1674)`, interpreted with the
  *newer* v1674 physical result in the PURE branch. Older text in this
  audit predates v1673/v1674 acceptance and is not a current gate.
- **KCORE accepted physical contracts:** `design/kcore-p0a-*`,
  `archived historical report (V1575)`,
  `archived historical report (V1603)`,
  `archived historical report (V1601)`, and
  `1e657c319ba5c580e3fdf3fcb3feb9107dcee61d:design/kcore-p1e-pdp6-ka10-architecture-review-v1604.md`.
- **Long-term architecture:** `pdp10-doc/KERNEL/` and hardware-
  specific PDP-6, KA10, DECtape, D6FS and MM documentation. Those
  documents should be updated on completed, accepted development,
  not with unverified handoff plans.
- **Complete original KCORE milestone diary:**
  `git show 738c79c5:KCORE.MD` (mainline) and
  `git show 2871682d:KCORE.MD` (unmerged PURE branch, 12,587 lines).
  Do not re-add DONE/OPEN chronological entries
  to this file; update the accepted contract or remove the finished
  item from `TODO.MD` instead.
