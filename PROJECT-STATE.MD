# DAIMOS current project state

Updated 2027-01-02. Current implementation and scoped acceptance only.
This is not a change log or a second backlog. Open work belongs in
[TODO.MD](TODO.MD), [kcore-todo.md](kcore-todo.md) and
[TODO_USERSPACE.MD](TODO_USERSPACE.MD). Detailed architecture belongs
in pdp10-doc; manuals remain in the native source tree. Historical
measurements and rejected experiments remain in Git, not here.

## Userspace path resolution

REALPATH now uses the shared packed flag-only option parser. Scoped
native acceptance passed 48/48 command probes (GCC and KCC executables
on GCC PDP-6 96KW and KA10 64KW kernels), plus 14 shell/system probes
per platform. D6FS preflight and postflight were CLEAN. Six additional
walker/formatter and credential checks passed on each platform using
mock VFS callbacks with distinct provider and mount IDs. Full guest
mount traversal and unprivileged login remain unqualified.

HEAD supports record and logical SIXBIT character counts, bounded
prefix transfer, standard input and multiple named inputs. The leading
positional record count remains supported. Native GCC/KCC HEAD passed
18/18 command probes plus 14 shell and system probes on PDP-6 96KW;
KA10 64KW also passed 18/18 plus 16 shell/system probes. D6FS
preflight and postflight were CLEAN on both platforms. Timing remains
unmeasured. KA10 reused the previously built HEAD executables.

## Host toolchain dead code elimination

Host DAS, DARC and DLINK now support opt-in function TEXT regions;
GCC and host KCC emit them with `-ffunction-sections`. Region-aware
`--strip-unused` passed 75 scoped test operations (including four PDP-6
AAP executions) and all 29 legacy whole-object link cases. Rebuilding
only HEAD's u.c and text.c with the markers saved 693 initialized words
(2040 to 1347); BSS unchanged. This is host candidate acceptance, not
DAIMOS guest qualification or default build integration. See
pdp10-doc/TOOLCHAIN/DLINK-STRIP-UNUSED.MD.

## Userspace regular expressions

GREP uses the shared REGSiX compiler and capture-free executor.
Host application checks passed 9/9; native GCC/KCC GREP checks passed
20/20 on PDP-6 96KW and KA10 64KW with GCC kernels. SED supports
numeric substitution occurrence selection and input record numbering
in addition to the existing bounded regex and editor operations. Native
GCC/KCC SED passed 80/80 utility probes plus 14 shell and system probes
on PDP-6 96KW and 80/80 plus 16 shell/system probes on KA10 64KW;
D6FS preflight and postflight were CLEAN. KA10 reused the previously
built SED executables. The corrected
KCC pair allocator passes the native REGSiX literal and glob suite;
the old installed compiler failed its existing literal probe. These
are scoped results, not full release qualification.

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

2026-12-27 Basilisk: fresh GCC disk images booted on PDP-6 96KW and
KA10 64KW. PDP-6 DCS passed 8/9 archived probes; CMP stack metadata
was 000136 rather than 000137, and D6FS remained DIRTY after HALT.
KA10 CTY passed 7/9, with CAT/CMP stack metadata 000126/000136 rather
than 000127/000141, respectively; D6FS checked CLEAN. KA10 DCS
connected but did not complete the login transport check. All seven
functional shell probes passed on both. These are scoped observations,
not a new release qualification; investigate the dirty shutdown and
DCS transport before claiming the canonical sweep passes again.
Evidence: `$HOME/tmp/daimos-deploy.CaYpujTT`.

2026-12-30: DD functional acceptance passed on PDP-6 96KW DCS and
KA10 64KW CTY, using GCC kernels and GCC/KCC DD executables. Each
native run passed 21 probes including 16 DD checks and orderly HALT;
postflight filesystem checks passed. Host DD/CAT/CMP passed 183 cases.
DSH contextual keyword depth correction passed grammar and parser
oracle tests in both profiles. KA10 DCS login remains deferred. These
focused results do not replace the canonical release sweep.

The PDP-6 GCC -Os register-pressure census after the shared-code
changes identified 93 distinct userland spills (95 compiled instances),
down from 102 (122 instances) before the DD functionality update.
DTFS option parsing, EXPR/BC argument joining and SIXMD lookup are
spill-free. EDCORE's SIXBIT and ASCII7 key dispatchers are now also
spill-free in GCC -Os PDP-6 builds, with smaller or unchanged TEXT
on PDP-6 and KA10. Native qsort now uses the seven callee-preserved
accumulators with no spill slots; its public callback ABI is unchanged.
The refreshed GCC -Os PDP-6 census has 89 distinct userland spills
(89 compiled instances), with 40 in DSH proper. The native qsort
fixture passed GCC/KCC callers on PDP-6 and KA10. PDP-6 AAP instruction
counts improved on mixed, aligned and narrow-record workloads; these
are not calibrated physical timings.
DSH command-prefix dispatch now derives the original argument count
from the counted-vector displacement, classifies pipeline-only assignments
without a separate live flag, and uses the owned-child count as its stage
index. No ABI or worker-format change. The GCC -Os PDP-6 census now has
85 distinct userland spills (85 compiled instances), 36 in DSH proper
(down from 40); DD retains two. DSH executor TEXT decreased by seven
words on GCC PDP-6 and two on KCC KA10; the affected GCC stack frames
are smaller. Executor, grammar, parser oracle, FD ownership, builtin
dispatch and semantic host suites passed, as did PDP-6/KA10 DSH builds.
Pipeline snapshot serialization now carries the packed source cursor
between name and value and walks argument vectors with bounded counters.
The private RUN encoding is unchanged. The updated GCC -Os PDP-6
census identifies 83 userland spills (83 compiled instances), 34 in DSH;
serialization itself retains two (previously four). Executor TEXT fell
another eight GCC PDP-6 words and five KCC KA10 words. Standard DSH
DXR files fell from 112240 to 112184 bytes (PDP-6) and 152832 to 152792
bytes (KA10). Profile wire differential, FD, RUN/EXEC and executor host
suites passed, including every cursor and limit combination in the new
span test. Wildcard matching, directory walking and argument expansion
are now spill-free: packed backtracking and rewind coordinates replace
separate live counters, and the original quote masks advance with a
bounded argument countdown. A terminal star consumes the remaining
value without repeated retry. The full GCC -Os PDP-6 census confirms
78 userland spills (78 compiled instances), 29 in DSH. Executor TEXT
fell another 14 GCC PDP-6 words and nine KCC KA10 words; standard DXR
files are 112120 and 152712 bytes respectively. The host matcher oracle
passed 12192 cases; the native oracle passed 612 on GCC and KCC for
PDP-6 and KA10 (SIMH). PDP-6 GCC AAP full-oracle instruction count fell
from 9438183 to 9432126; this is not calibrated physical timing. The
extended recursive-glob/quote/ownership host fixture and related suites
passed.

2026-12-31: DD is spill-free in GCC -Os PDP-6 after packing descriptors
and ownership into two halfword pairs. Full-width block counters and
transfer semantics remain unchanged; TEXT 530 to 521 words, stack
frame 48 to 46. KCC KA10 TEXT remains 738 words, frame increases one
word. Host DD passes 10 checks; fresh GCC/KCC DD native acceptance
passes 21 probes including 16 DD checks on each PDP-6 DCS and KA10 CTY,
with postflight filesystem checks. Timing comparison remains open.
DSH lexer, simple-command parser and GETOPTS remove four further
spills by shortening cursor/option-view lifetimes and returning the
private postfix header index directly. GCC PDP-6 TEXT for these three
units falls by 7 words in total; KCC KA10 by 27 words. Full GCC -Os
PDP-6 census: 72 distinct userland spills (72 compiled instances),
25 in DSH, DD zero. Host grammar and parser oracle pass 168550 cases
in each profile; profile and executor checks pass. GCC minimal DSH
native smoke passes on PDP-6 and KA10; KCC standard DSH builds and
DXR validation pass.

2026-12-31: SIXMD uses the same unsigned-long descriptor word type as
hosted DAIMOS on LP64, retaining a wide type on ILP32 hosts. The host
semantic fixture now passes all cases and exact FD ownership. Generated
manual bundles and native PDP-6 GCC/KCC decoder assembly are unchanged.
Bundle lookup borrows its key until a hit and packs the bounded search
range; descriptor tails are preserved, including alias and overlapping
key/result buffers. The host and GCC/KCC SIMH/AAP bundle and decoder
fixtures pass; bundle TEXT falls from 131 to 128 (GCC PDP-6) and 165 to
155 (KCC KA10), with no spills. DSH's three saved pipe bits and private
sink-ownership bit now share one cleanup word, with the snapshot taken
at the redirection boundary. Two spills are removed; executor TEXT is
6611 words unchanged (GCC PDP-6) and 9104 to 9105 (KCC KA10). Both host
executor profiles pass. Refreshed GCC -Os PDP-6 census: 70 distinct
userland spills (70 compiled instances), 23 in DSH, DD zero. Full
release sweep and timing comparison remain open. See SIZEOPT.MD.

Userspace optimization policy (2026-12-30): target CPU execution time
first, RAM second, disk third. Compiler/assembler correctness and
mandatory memory/release constraints remain binding. Kernel priorities
and compiler optimization-mode Policy gates are unchanged. See
TODO_USERSPACE.MD for development rules.
2026-12-31: DSH READ, external PATH traversal, loop execution and
semantic completion remove eight further GCC PDP-6 spills (three,
one, two and two respectively). The affected executor and completion
units now retain 15 spills combined. A fresh GCC -Os PDP-6 census of
231 compilation units confirms 62 userland spills, 15 in DSH, DD zero.
Executor TEXT falls from 6611 to 6608 words (GCC PDP-6), 9105 to 9102
(KCC KA10); semantic TEXT falls from 753 to 748 and 965 to 963 words.
Standard DSH linked images shrink eight words on PDP-6 and five on
KA10, with unchanged BSS; the minimal PDP-6 image size is unchanged.
READ reference and candidate pass all 26 host cases, both executor
profiles pass, and completion passes 21 cases and exact FD ownership.
Both baseline and candidate minimal GCC PDP-6 96KW DCS images pass all
24 native probes with clean post-HALT filesystems. The PATH probe
restores the original export flag explicitly before child-shell tests;
otherwise both binaries fail DSH -C and command substitution. Shell
language, ABI and worker format are unchanged. Both standard GCC PDP-6
96KW DCS builds pass all 35 native probes, including command, option,
option-argument and file-operand completion with identical descriptors.
Both filesystems are CLEAN after HALT, and PS reports 16384 logical VM
words for each shell (initial VM requirement 15776 to 15768 words).
Whole-system opcode dispatch totals fell by 2.60% in the interactive
replay, but include variable idle/scheduler activity; these are not
isolated shell execution-time measurements. Calibrated timing remains
open. Evidence: `$TMPDIR/dsh-path-retest.T8KYUd`,
`$TMPDIR/dsh-path-retest.DHd67p`, `$TMPDIR/spill-count.UHbF52BX`,
`$TMPDIR/userland-pressure.LmncUE`, `$TMPDIR/dsh-semantic-native.beyYiB`.

2026-12-31: The postfix worker validator walks child roots backward
within their admitted spans and combines the independent node and
record budgets into one guarded word. GCC PDP-6 recursive frame size
falls from 13 to 11 words; validator spills fall from five to four.
Executor TEXT remains 6608 words on GCC PDP-6 and falls from 9102 to
9099 on KCC KA10; BSS is unchanged. Current GCC PDP-6 userspace census:
61 spills, 14 in DSH, DD zero. The parser oracle now rejects corrupted
node counts at every relocated subtree; baseline and candidate pass
168550 inputs, 48704 relocated subtrees and 356362 negative checks per
profile. Host grammar, profile, packed RUN/EXEC and FD suites pass.
Fresh GCC PDP-6 96KW DCS standard and minimal images pass 35/35 and
24/24 probes respectively with clean post-HALT media. Standard initial
VM remains 15768 words; minimal increases from 11484 to 11487 words
in exchange for reducing recursive stack demand. Observed logical VM
remains 16384/12288 words respectively, not a peak-memory proof.
KCC native validation and calibrated timing were not performed for
this change. Evidence: `$TMPDIR/dsh-validator-validation.3Jno83`,
`$TMPDIR/spill-count.UHbF52BX`, `$TMPDIR/userland-pressure.a3K5Hg`.

2026-12-31: Subsequent standard DSH spill optimization includes history,
editor and completion (feature key standard-111). Preserve the minimal
profile's existing policy; it deliberately disables interactive features.
Fresh GCC -Os DSH censuses of 18 units per target find 20 spills on
PDP-6 (14 without history) and 30 on KA10 (23 without history). All
additional spills are in dsh_history_match (four on both targets) and
dsh_history_disk (two PDP-6, three KA10). The regular 16KW initial VM
gate rejects both history-enabled links: PDP-6 16957 words (573 over),
KA10 17129 words (745 over). No reserve or admission limit was changed.
History cache, exact record and VI search/undo host suites pass;
native history qualification remains blocked by the initial VM gate.
Evidence: `$TMPDIR/dsh-history-pressure.Qz1tPH`.

2026-12-31: GCC PDP-6 standard-111 history matching now uses the
reusable bounded raw SIXBIT libc matcher. The leaf uses two native
byte-pointer cursors and only volatile registers; the caller frame
falls from 13 to one word and all four matching spills disappear.
Interactive TEXT falls from 1647 to 1601 words, with a 24-word new
libc leaf and unchanged BSS. A fresh 18-unit census finds 16 DSH
spills; the two disk-history spills remain. Folding produces a net
15-word initial VM reduction to 16942 (558 above the 16KW gate).
History-off standard and minimal links are unchanged at 15768 and
11487 words, with no matcher linked. GCC PDP-6 SIMH/AAP range tests,
history cache/record/VI and both host profiles pass; the unrelated
libc archive link is byte-identical. The matched AAP range workload
against the portable C reference reduces modeled logical ticks by
21.13%, not a full-shell timing measurement. Native history-enabled
DSH remains unadmitted; KA10 work is deferred. Evidence:
`$TMPDIR/dsh-history-match.7fZoNb`.

2026-12-31: GCC PDP-6 standard-111 shares nonoverlapping history
path and reader storage in disk lookup and append validation. The
lookup uses the descriptor held by its initialized reader, reuses
its index for the result, and uses one designator flag for the two
existing matching modes. Both remaining history-disk spills are
eliminated; history code now has no classified spills, and the fresh
18-unit DSH census finds 14 outside history. The disk frame falls
62 to 42 words, append frame 71 to 53 words, and interactive TEXT
1601 to 1589 with unchanged BSS. Initial VM falls 12 words to 16930
(546 above 16KW). History cache/record/VI and both host profiles pass,
including exact packed paths, open/seek/close refusals and literal
versus designator matching. Native history-enabled shell remains
unadmitted; no timing claim or KA10 qualification. Evidence:
`$TMPDIR/dsh-history-disk.Eyn1oN`.


2026-12-31: GCC PDP-6 pipeline launch keeps each private pipe as its
native descriptor pair and records RUN results directly in the owned
PID vector; the first child is also the new process group leader.
Scoped WAIT reaps the accepted and refused cancellation masks in
separate passes without retaining both loop selectors. Both functions
are spill-free; their frames shrink from 32 to 27 and 10 to 8 words.
Executor TEXT falls from 6608 to 6588, BSS stays 16 words. A fresh
18-unit standard-111 census reports eight remaining spills: postfix
validator check (four), dsh_exec_simple_expanded (two) and
dsh_pipe_snapshot (two). History stays spill-free. Initial VM is
16910 words (526 above 16KW); standard history-off and minimal are
15748 and 11467 words. Stack reserve and admission limits are unchanged.
Both host profiles pass executor, exact FD and RUN/EXEC checks; the
extended scoped WAIT fixture passes 511 cancellation masks per profile
plus its existing 16 cleanup/event cases. Native GCC PDP-6 96KW DCS
shell overrides with proven same-profile kernel fixtures pass 39/39
standard history-off and 28/28 minimal probes including three-stage,
last-stage status and partial launch failure. Both final D6FS checks
are CLEAN. These are shell-override tests, not fresh kernel qualification.
History-on admission, worst-case stack high-water and calibrated timing
remain open; KA10 was not tested. Evidence:
`$TMPDIR/dsh-pipeline-spills.PYD6rN/wait`.

2027-01-01: GCC PDP-6 standard-111 (history, editor and completion)
has zero classified register spill slots across 275 functions in all
18 DSH C compilation units. Eighteen unassigned RTL pseudo-register
candidates are not realized stack store/reload pairs. The postfix
validator shares an aggregate record budget, checks exact child
counts and tail-walks the final child. Expanded command dispatch
uses native halfword FD/group pairs and restores pipe provenance on
failure. The snapshot writer serializes shell state and argument/body
payload in consecutive calls without changing the wire representation;
its frame falls from nine to six words, payload frame is five,
expanded dispatch falls from 18 to 16, launch request from 17 to 16.
The frames are not whole-call-chain bounds.

The shared EDCORE SIXBIT bulk splice/expansion required by SED is
linked separately, not into interactive DSH. Its four expansion spills
are outside DSH; SED is not claimed spill-free. Both SED link and
EDCORE packed host/exhaustive, KCC and GCC PDP-6 tests pass.
Native heap declarations in u.h are separated from host headers.
The initial VM gate remains 16384 words including 1024 stack words;
history-enabled initial VM is 16959 (575 over), down from the
17317-word post-SED-merge intermediate but 49 words over the earlier
16910-word eight-spill result. Standard history-off and minimal build
at 15797 and 11517 words respectively (49 and 50 above the earlier
results). Both profiles pass host snapshot, executor, FD, RUN/EXEC,
scoped WAIT, and parser oracle, including six aggregate budget cases,
168550 inputs, 48704 relocated subtrees and 356362 negative checks.
History cache/record/VI and completion host checks pass. Native
PDP-6 GCC 96KW DCS history-off shell overrides with previously
qualified same-profile kernels pass 40/40 standard and 29/29 minimal
probes, both with CLEAN final D6FS checks. Native history-on admission,
a proved/observed maximum runtime stack and calibrated timing remain
open. No fresh kernel, KA10, or full-userland spill qualification.
Evidence: `$TMPDIR/dsh-validator-spills.GjHXIU/qualified`.

DSH feature expansion is complete for the current scope: independent
REGSiX SIXBIT glob and CASE matching support *, ?, bracket classes,
ranges and negation. Standard DSH provides REGEX BRE/ERE tests, capture
reporting and first-match substitution, and VI history searches use BRE
with the existing allocation-free literal fast path. Command designators
remain literal. Regex programs and execution workspace are transient.
SED shares REGSiX replacement expansion; native packed editor, SIXBIT
reader, word boundary and SIXMD decoder/lookup helpers are reused.
The former assembly glob member is replaced by the expanded C matcher.

Flat GCC DSH reuses the gap from the exclusive BSS end to the EXEC
stack. Standard drops its 904-word reserve at a cost of 19 image words.
KCC and experimental standard overlays retain fixed storage. PDP-6
standard-111 starts at 18302 words (1918 above 16384), history-off
at 17127, and standard-000 at 15085. Minimal remains byte-identical
at 11711. Experimental -ffunction-sections gives 18278 for standard-111.
The full image is 041207 octal, above the 036000 limit. Both gates and
the 1024-word stack are unchanged. Reclaimed BSS does not guarantee a
lower peak after BRK growth. The native allocator model passes 12/12
PDP-6 SIMH/AAP cells including a 130-word lower extent. Standard-000
passed live REGEX, glob and pipeline probes on the prebuilt 96KW PDP-6
kernel with CLEAN D6FS after HALT. PS sampled 15360 logical words. Further
work is correctness qualification and RAM/speed optimization, not
feature expansion. Native history-on admission, live stack high-water
and calibrated timing remain open. No new spill-free claim.

REGSiX host and native PDP-6/KA10 GCC/KCC SIMH fixtures pass. DSH host
regex, executor, built-in dispatch, grammar, parser oracle, history,
completion, semantic, profile, RUN and FD/scope fixtures pass. EDCORE
packed host and PDP-6 GCC/KCC tests pass; line editor and SIXMD decoder
and bundle fixtures pass on PDP-6 SIMH and AAP with both compilers.
SED and GREP link with PDP-6 GCC and KCC. The native SED regression
with the new minimal DSH and previously qualified 96KW PDP-6 kernel
passes all utility and shell probes, including bracket glob/CASE and
orderly HALT; the final D6FS check is CLEAN. Full standard guest shell
qualification remains open. Evidence:
`$TMPDIR/dsh-regsix-integration.Q3HUQ7`.

REGSiX fragment copying now checks capacity once and relocates packed
branch targets directly; the executor shares bit-cursor advancement.
Host REGSiX, DSH regex, history/VI and both profile fixtures pass; native
REGSiX passes PDP-6 and KA10 with GCC and KCC (SIMH). Matched fixture
links save 15 initialized words with GCC and 34 with KCC on each CPU;
BSS is unchanged. Full-shell timing and size were not remeasured.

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
and DSH_IMAGE_LIMIT=036000 were unchanged in that historical run. The private RAM goal after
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

- DevSpace2 early-target GCC optimization repair (2026-12-27):
  installed GCC 8494f8fc, testkit main 40794ea3. The verified-baseline
  O0-to-O1, aggregate BLT and indexed-load pressure repairs resolve
  110 distinct required rows from the saved handoff. Scoped SIMH,
  AAP and PCjs qualification and installed smoke checks pass;
  previous repair guards are unchanged and no required metric
  worsens in the targeted comparisons. The comparison-chain Os
  object shrinks by 2338 words on native PDP-6. All four libgcc
  archives and the freestanding runtime retain their digests.
  No RTL or new full sweep, and no DAIMOS release requalification
  or other-host deployment is claimed. Remaining size, stack and
  timing causes are open. See pdp10-doc
  TOOLCHAIN/GCC-OPTIMIZATION-QUALITY-REPAIRS.MD for precise scope.

- Basilisk GCC O0-to-O1 optimization repair (2026-12-24):
  staged candidate based on 7b513d7b eliminates all 18 measured
  violations. The changed-source differential qualification passes
  424/424 cumulative AAP and 2112/2112 cumulative SIMH cells,
  in addition to earlier guards. No measured O0-to-O1 failures
  remain; 17 existing AAP stack comparisons are unverified.
  No policy relaxation. See pdp10-doc
  TOOLCHAIN/GCC-OPTIMIZATION-QUALITY-REPAIRS.MD for scope and
  the measured RAM/speed tradeoff.
- Basilisk GCC O0-to-Os focused repair (2026-12-24): all 26 original
  measured failures cleared. The final direct stack-array address
  change passes 48/48 focused AAP, 40/40 affected-source AAP and
  108/108 affected-source SIMH executions. Broader differential
  AAP replay passes 1087/1087, with zero measured O0-to-O1 or O0-to-Os
  violations in the reconciled archive. Cumulative SIMH passes
  4606/4606 with zero differential O0-to-O1 or O0-to-Os size failures.
  O1-to-Os now requires nonincreasing object/resident words and
  peak stack; timing is diagnostic. O2 remains deferred.
- O1-to-Os call-live bit-carrier repair: GCC master 3497dcd2 and
  Policy main 96c4c360 are committed and pushed. All 24 AAP and
  66 SIMH affected-source replays pass, without new policy failures.
  Remaining measured O1-to-Os failures: 328 peak stack, 104 object
  and 104 resident on AAP; 284 object and 284 resident on SIMH.
  Thirteen AAP stack comparisons are unverified. Basilisk,
  Charybdis, Phoinix and DevSpace2 (Termux) installed and smoke-
  verified. Basilisk's 16 installed AAP cells match the qualified
  staged results exactly; Charybdis passes the 16 installed AAP
  cells. ARMv7 tablet SSH is unreachable. The Kerberos native
  deployment is building in an isolated worktree; its original
  dirty checkout remains untouched.
- O1-to-Os terminal-branch load-carrier repair (2026-12-24):
  CSE, classic GCSE and PRE retain local fixed loads where reuse
  induces saved accumulators. The rotate test's AAP peak stack
  drops from 8 to 2 words (O1: 2), object size from 306 to 300
  words (O1: 301). Four of 8061 archived positive Os commands
  change; 12/12 AAP and 30/30 SIMH affected-source cases pass.
  Differential O1-to-Os totals are 326 stack, 102 object and 102
  resident failures on AAP; 281 object and 281 resident on SIMH.
  No new policy failures; 13 AAP stack comparisons remain
  unverified. O0 transitions still have zero measured failures.
  GCC master 528cf258 committed and pushed, rebuilt and installed
  on Basilisk, Charybdis, Phoinix, Kerberos, DevSpace2 and Tab 3.
  All six produce byte-identical Os PDP-6 rotate-test assembly.
  Basilisk's 12 installed AAP cells reproduce all 168 comparisons;
  Charybdis passes its 12 installed AAP cells and rotate gates.
  Build and warning diagnostics are saved per host under $HOME/tmp.
  Evidence is in pdp10-testkit workdir/os-recheck; see pdp10-doc.
- Earlier compiler source: pdp10-gcc master aae5a12c, including
  the former ka10-integration result 6f00d6ee. The previous source
  consolidation c118d416 qualified all four native hosts. Charybdis
  runs the qualified aae5a12c cc1; all five affected post-install
  PDP-6 AAP O2 cells pass and reproduce the private measurements.
  The eight project remotes checked have only their current primary
  branch; recorded detached GCC integration commits are ancestors of
  master. Uncommitted compiler and testkit changes remain untouched.
  Installed Charybdis KCC ea95f516, DAS 5a366fc5 and daimos-tools
  6885722b reproduce clean committed-source builds. All 41 staged
  KCC host files, 85 common tools files and 11 DAS files matched;
  the two remaining DAS manual files were refreshed. The installed
  weak-binding suite passes 12 host, 16 assembly, 12 compiled guest
  and 96 resident-linker checks; KCC relocation regression 10/10.
  See pdp10-doc TOOLCHAIN/WEAK-SYMBOLS.MD.
  Other host cc1 publication
  remains 805cbb5a on Basilisk and Android, 42ed0acc on Alpine and
  c118d416 on Kerberos; the Alpine update was blocked by the
  existing tool safety check. No bypass or runtime promotion.
  OpenBSD/Kerberos builds, tests and deployments are deferred by
  operator decision until compiler and CPU-model work is complete.
- Private compiler optimization audit: the runtime-helper cost repair,
  local va_copy provenance, fixed legacy argument-window exhaustion,
  invariant typed residual folding at higher optimization levels,
  and corrected O2-to-Os size comparison are source-qualified within
  their measured scopes. The latest candidate passed 12422 PDP-6
  O1/O2/Os source-only cells; 20 changed cells were independently
  exercised. All 33 supported optimized profiles of the residual
  fixture and 16 codegen Policy cells pass. The size-mode byte-deposit
  extension fold passes 4146/4146 source cells and all 12 changed
  semantic cells, with smaller RAM and lower ticks; all four targeted
  Policy cells pass. Direct returning diagnostic call layout at O2
  saves 45 resident words in each of three native conversion tests,
  with equal instruction intervals, memory accesses and peak stack;
  measured AAP ticks vary by at most 0.014 percent. All 4149 source
  cells, 200 sampled semantic cells and two new codegen Policy
  cells pass. The refreshed large-growth sample has 141
  outstanding metric violations (48 resident, 45 tick, 48 stack)
  across 94 comparison pairs. Two new cross-level tick violations
  reflect faster Os, not slower O2; this is not a full corpus count.
  See pdp10-doc TOOLCHAIN/P10PERF.MD for the scoped measurements and
  Charybdis installation acceptance. Full current GCC PDP-6/KA10
  O0/O1/O2/Os runtime and codegen sweep runs independently from
  frozen source and toolchain copies. PDP-6 AAP 9235/9235 semantic
  cells pass; existing comparisons record 716 resident, 1291 tick
  and 694 peak-stack metric violations (2701 excluding duplicate
  object size), with 78 unverified metric/comparison entries.
  KA10 measurements and codegen Policy sweeps remain open.
- Charybdis cooling incident: CPU package reached 105 C under load.
  RTL and PCjs were stopped; idle temperature fell to 64 C after
  cooldown. Operator prohibits RTL retries and limits all development
  workloads to one logical CPU. DevSpace threads pinned to CPU 1,
  and frozen PCjs sweep resumed with one worker and an 85 C stop
  guard (no automatic restart). Previous results are preserved.
  Guard stopped PCjs at 85 C after 97 seconds; seven more retry
  cells passed. No active test workloads remain. Unqualified KCC,
  GCC and PDP10 testkit changes preserved on pushed wip/charybdis
  branches, not merged into primary branches. Suspected fan failure
  is not yet confirmed. See AGENTS.md.
- PDP-6 terminal fan-in layout: GCC baa64dd3 and testkit fd2ffedc
  pushed; qualified cc1 installed on Charybdis, four installed fixture
  cells pass. All 554 semantic replay and 1844 codegen cells pass
  after two unchanged-limit retries. Net 305 fewer optimization
  violations in scoped replay; remaining JRST causes open. See
  pdp10-doc TOOLCHAIN/P10PERF.MD. Other hosts unchanged.
- December 22 integrated toolchain: GCC fe435941, KCC 4dee0e5,
  testkit b50e8771, daimos-tools 7474b6e and pdp10-doc e4f28ff
  are on primary branches. PRE and local BLT reload fixes and the
  narrow-field address-sum repair are source-qualified. Focused
  BLT runtime 160/160, combined field runtime 44/44 and KCC
  project-source compilation 32/32 pass. Basilisk rebuilt and
  installed the compiler, tools, emulators, testkits and docs;
  installed GCC passes two source probes and 22/22 SIMH smoke cells.
  Charybdis rebuilt and installed the host toolchain and emulators
  with one job on CPU 1. Following an 86 C thermal stop, authorized
  resumption used cooling pauses at 80/70 C and an 85 C hard stop.
  All five SIMH register checks and two installed source probes pass.
  Deployment completed at 18:01 CET. Android rebuilt and installed GCC, KCC, DAS,
  tools, testkits, docs and all supported host emulators. Its two
  installed KCC source probes and 22/22 SIMH smoke cells pass.
  The DevSpace2 full sweep remains stopped at 4261 completed cells;
  no RTL sweep was restarted. Local changes were archived and
  accidental deletions and malformed inventory edits excluded.
  The older Android-local optimization reporting commits are included
  with both reporter and combined-auditor host tests passing.
  The existing manual-root contract remains closed (52 reviewed
  versus 1006 registered); no Policy gate was relaxed. See
  pdp10-doc TOOLCHAIN/GCC-NARROW-FIELD-INDEX.MD.
- December 23 host portability: KCC 245a34f and pdp10-testkit
  f81b81db are tested on Charybdis and ARMv7. All 15 ARM KCC host
  warnings are fixed; the unused native UCN helper warning is also
  eliminated. Both hosted builds/installations report zero warnings,
  C-SIX/packed/ASCII equivalence passes, and 28/28 invalid initial
  UCN endpoints are rejected while all 28 pass in noninitial positions.
  DAIMOS-tools main e04dbca retains the tablet's OVLPACK 4aade80 fix;
  the Charybdis and ARM common-tools builds pass with -Werror and
  install with zero compiler warnings. Testkit
  e382145: 55/55 identity vectors on each of Charybdis and ARMv7;
  both hosts produce the identical 82-word DOVL and manifest, with
  exact resident relink verification. Native-target compilation passes;
  full native guest I/O, native KCC self-hosting and a full sweep were
  not rerun. Basilisk's active sweep was left untouched. See pdp10-doc
  TOOLCHAIN/KCC-NATIVE-SOURCE.MD and TOOLCHAIN/DAS-OVERLAYS.MD.
  Deployment subsequently completed on all four hosts (Charybdis,
  DevSpace2/Android, Basilisk and ARMv7 tablet) using build.sh. KCC,
  common tools and DAIMOS host helpers/libc, both testkit snapshots
  and pdp10-doc are installed; all builds and installed C-SIX/UCN
  regressions report zero warnings. Snapshot commit IDs match primary
  branches. Basilisk had no active sweep at deployment; its local RTL
  commits d59f230 (tools), 457e110 (docs) and f05d8652 (DAIMOS) remain
  on their original branches. Their published main revisions were
  installed from detached worktrees; no RTL model was rebuilt, no
  local commits merged or discarded, and no new sweep was started.
- The four Basilisk GCC base-O2 ICEs in TRO.c and immediate.c share
  an overly broad halfword-immediate recognition rule. The source
  repair is qualified in private builds: exact Basilisk replay 4/4,
  new semantic fixture 20/20; Charybdis 84/84 PDP-6/KA10 SIMH,
  8/8 PDP-6 AAP and 24/24 KI10/KS10 SIMH cells. See pdp10-doc
  TOOLCHAIN/GCC-CLEANUP.MD. Live GCC is unchanged until the active
  sweep ends and candidate publication is separately qualified.
- Basilisk GCC policy failures (13 loop, one shift) were false
  positives. The regular testkit now checks actual backward branches
  and runs the historical logical shift as a semantic regression.
  Exact Basilisk SIMH replay 14/14, Charybdis SIMH 48/48 and PDP-6
  AAP 1/1; a wrong-result mutation correctly fails. Codegen policy
  audit passes. The active sweep and archived results are unchanged;
  see pdp10-doc TOOLCHAIN/GCC-CLEANUP.MD.
- RTL GCC failure triage: 34/38 archived RTL run_fail cells have
  byte-identical passing software-emulator DXRs; the remaining four
  are two KA10 packed-bitfield profiles also failing on SIMH/PCjs.
  Direct DIV probes reproduce the PDP-6 minimum dividend defect and
  the KA10 negative low-word magnitude defect on both RTL memory
  profiles. Candidate fault locations are the PDP-6 DST5A condition
  and KA10 div_low_zero_cond; repair and hardware validation remain
  open. See pdp10-doc TOOLCHAIN/P10RUN-EMULATOR-BACKENDS.MD.
- The latest extended unpacked 37..71-bit field repair passes 48
  focused guests and both branches' 288 registered guest runs each.
  Of 1296 controls, 1280 are exact, including all 1080 non-KL10
  controls; the remaining 16 changed KL10 profiles pass both models.
  All 81 canonical target file hashes and 514 KA10 outputs match;
  six expected unsupported diagnostics are unchanged. Continuous
  extended record pointers require coordinated rebuilds of interacting
  objects. No universal extended ABI, live installation, runtime,
  emulator or timing qualification is implied.
- KA10 size optimization continues separately; candidate improvements
  are source-qualified only within their reported scopes. Timing,
  peak-stack acceptance and deployment remain open. See pdp10-doc
  TOOLCHAIN/GCC-CLEANUP.MD and GCC-MODERN-PORT.MD; the compiler's
  TODO and testkit manifests retain the remaining gates.
  Detailed intermediate results are retained in DAIMOS Git
  90c10fa3, PROJECT-STATE.MD, not repeated here.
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
  installed on 2026-12-15. GCC cc1 deployment is recorded above; GCC-specific math/stdio
  and raw72 archive migration is not qualified. The KCC/PDP-6 matrix
  was deliberately stopped after 45 PASS, zero FAIL and one interrupted
  cell. Live accounting and bounded SIMH/AAP smoke tests passed (4/4
  after installing the missing AAP batch executable). No full sweep.
  Evidence and stopped checkpoints: HOME/tmp/kcc-pdp6-sweep.fDhj0lV3;
  installation backup: HOME/tmp/kcc-p10run-install-backup.6Wt6ogYE.
- P10RUN host process cleanup installed on Charybdis and Basilisk on
  2026-12-18. Wall timeouts and catchable termination signals now clean
  up the backend process group; direct-child-only timeout killing is
  retired. The deliberate subprocess leak and installed PDP-6 RTL
  wall-timeout regressions passed on both hosts. Existing active matrix
  sweeps continued across the operator-approved runner replacement;
  pre-repair timeout/timing results require replay before qualification.
  See pdp10-doc TOOLCHAIN/P10RUN-EMULATOR-BACKENDS.MD.
- The PDP-6/KA10 RTL matrix wall policy is now 180 seconds for P10RUN
  and 190 seconds for the enclosing cell. The KA10 adapter's separate
  60-second timeout is retired. Both hosts resumed their active sweeps
  from checkpoints under the new limits; prior PASS cells and selected
  guest instruction and compile budgets are retained. The accounting
  and directed KA10 controls passed; full matrix results remain open.
- Native DLINK capacity: fresh 256K PDP-6 guest passed 14/14, including
  512/513 symbols, 16/17 archives and exact host/native KCPP DXR compare.
  Evidence `$HOME/tmp/native-dlink-guest.Kqb0YA`; use the current
  `test-daimos-native-dlink-capacity` target.
- Local weak bindings: GCC, host DAS/DOBJ/DLINK and native object tools
  support weak definitions, unresolved references and fixed aliases.
  The native DAS six-overlay bundle retains the 14K user allocation;
  in a PDP-6 DAIMOS guest, native DAS and DLINK reproduced two host
  objects and two linked DXRs exactly, with CLEAN D6FS after HALT.
  KA10 resident linker and GCC runtime checks passed separately.
  Extended-address weak byte pointers and full guest sweeps are open.
  See pdp10-doc TOOLCHAIN/WEAK-SYMBOLS.MD.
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

Latest focused qualification (through 2026-12-17):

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
- P10PERF KS10: canonical module, paging, DSKFA, TIMEX, class observer
  and batch regressions passed in their respective models; no new
  physical calibration. KA10/KI10 72 guest checks, PDP-6/KL10 profiling
  and shared backend 88/88 passed. Both Icarus and Verilator now use
  Alpine system packages. Three GCC-dependent P10PERF roots remain
  for coordinated naming work. See pdp10-doc TOOLCHAIN/P10PERF.MD.
- PDP-6 reference: 552 checked ordinary instruction samples, 3456
  UUO trap cases, 56 APR fault cases and bounded PI/device-transfer
  reference sets have independent SIMH/AAP replay evidence. Native
  Alpine, Basilisk and Android scoped deployments completed; Kerberos
  is deferred. Remaining trap, memory-continuation, PI/device and
  physical timing coverage is not qualified. The broad-coverage
  gate remains closed (18/19 criteria resolved).
- KA10 reference: distinct MA10 and Type 161C RTL memory profiles,
  SIMH and corrected PCjs are integrated in the registered runner.
  Basilisk's installed PDP-6/KA10 reference pilot passed 55/55
  strict cells across six backends; the full registered KA10 gate
  passed 1041 execution/control records. These are bounded model
  results, not physical timing or full ISA acceptance. Further
  PI/vector, external I/O, protection, indirect and nested trap,
  floating-point, debugger and physical timing domains remain open.
  A separate nominal MA10 backing-RAM bus test passed 16/16;
  held-cycle reset, backing RAM stalls and pulse calibration remain
  open. See pdp10-doc TOOLCHAIN/P10PERF-KA10-DYNAMIC.MD and
  P10RUN-EMULATOR-BACKENDS.MD for exact scope and evidence.
- pdp10-testkit mixed ABI, multi-unit runtime and assembly admissions
  passed 391/391 focused cells; the same 391 were reused on restart.
  The six-backend list-only selection is 146811 PDP-6/KA10 cells
  (51149 RTL). The full sweep is incomplete. The DevSpace2
  921113-1.c reduced-frame test configuration (testkit edac92e2,
  isolated branch) passes 66/66 selected cells, including all 12
  originally failing KA10/MA10 GCC profiles; 16K reference memory
  and the 512-word test stack remain unchanged. The original
  full-size frame is not qualified on 16K machines. The separate
  installed-core fetch correction (daimos-tools d20be7f,
  pdp10-testkit a92568f9, isolated branches) passes 32/32 directed
  controls across rebuilt MA10, KA10/161C and PDP-6/161C models;
  the configured large-frame fixture also passes 48/48 cells on
  those candidates. MA10 NXM/protection/PI fault checks pass.
  On Basilisk, fpdpga db8429f and daimos-tools d59f230 build all
  three native RTL models with zero emitted Verilator warnings;
  only intentional ascending DEC bit ranges are excluded. The
  rebuilt models pass 32/32 installed-core fetch controls, 15/15
  PDP-6 batch controls, 14/14 full-pair DIV/DIVI configurations,
  and both KA10 batch reference suites (SIMH and timing checks).
  The tested model binaries are installed on Basilisk. Broader
  reference qualification, the new full-sweep results and
  deployment elsewhere remain open. No RAM expansion.
  Optimization archive audit reuses evidence, not execution:
  318/318 correctness pairs,
  241/318 each object/resident size passes; 154 size violations.
  KA10 RTL timing passes 70/90 pairs; 20 timing violations remain.
  These are optimization-policy observations, not independently
  diagnosed CPU/compiler defects. Three KL10 inventory orphans and
  the pre-existing raw ADJBP digest mismatch remain. Further
  admissions, actual optimization defects and strict baseline work
  remain open. See TOOLCHAIN/DAIMOS-CALL-ABI.MD and
  P10RUN-EMULATOR-BACKENDS.MD. The manual aggregate review gate
  remains separate.
- Diagnostic original provenance restored exactly; five compiler
  probes PASS. Host harness, independent tool and native DLINK
  regressions passed; no blanket matrix acceptance.

| Prior inventory check (2026-12-15) | Result |
| --- | --- |
| Compiler matrix sources | 2739 (historical; current registry owns count) |
| Special registrations | 1415 (410 enabled, 1005 manual; historical) |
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
- File and routine purpose: comments beside their definitions in source;
  editor indices and generated caches are derived, not authoritative.
- Existing release scope and acceptance limits: the active TODOs.
- Historical state before this consolidation: DAIMOS Git commit
  7709e6488cc9d702b5e36418279cf699ed2d6b25, PROJECT-STATE.MD.

Update this file by replacing the affected current-state paragraph or
measurement, not by prepending another dated development diary.

### DSH release policy and worker contract (2027-01-02)

Minimal GCC initial VM limit: 12288 words (030000 octal). Standard
has no size gate. Both profiles reject nested background jobs inside
pipeline and streamed group workers with status 126 before launch.
Top-level background jobs/groups and nested foreground pipelines are
unchanged. The obsolete zero-command snapshot subtree sender and local
background supervisor have been removed; the admitted worker snapshot
format, 192-word RUN bound and scoped child cleanup remain unchanged.

Matched GCC initial VM on PDP-6/KA10 is now 11520/11598 words minimal
and 17979/18096 words standard-111. KCC KA10 standard is 24404 words.
Relative to the preceding launch-view pass (11526/11604,
17985/18102, 24407), the reductions are 6/6, 6/6 and 3 words.
Cumulative reductions from the original matched baseline are
191/200, 308/317 and 362 words. All five DXRs link and validate;
BSS, compiler, assembler, feature limits and stack reserve are unchanged.
Minimal GCC headroom under the 12288-word gate is 768/690 words.

PATH uses a two-word counted literal instead of a twelve-word object.
WHENCE and TRAP borrow validated argv records; GCC PDP-6 stack frames
shrink from 18 to 7 and 13 to 2 words respectively. ALIAS lookup and the
no-wildcard GLOB path avoid copying admitted argv records; the latter
still copies an active pattern before freeing its owner. The two-word
GLOB fast-path code cost is offset by ALIAS's two-word TEXT reduction.
A full detach/reattach GLOB experiment increased TEXT by 22/21 words
(minimal/standard) and was rejected. No timing or peak RAM claim.

HOME, HISTFILE, PS1, PS2 and the system profile path use immutable
counted SIXBIT records; profile/history suffixes use the common packed
append operation. Login profile existence uses the shared counted-path
STAT helper instead of a private path copy. GCC PDP-6 frames for
history path initialization and login profile enumeration fall from
15 to 2 and 30 to 17 words respectively. Path and override semantics
are preserved. Two builtin metadata layouts were rejected: packed
fields saved 2 minimal words but added 4 standard words; split short/
long names added 4 minimal words while saving 10 standard words.
The original authoritative builtin table is retained.

GETOPTS reuses the immutable OPTIND/OPTARG records, eliminating its
private two-word name table. Native diagnostics join directly from the
length-bounded right payload and use the returned word count for the
single S6REC write. The shared libc join now ignores unused right-tail
bits; left padding remains canonical and output padding remains zero.
On GCC PDP-6, GETOPTS and diagnostics frames fall from 39 to 37 and
34 to 22 words respectively. Bounded signed argument indices remove
two sign-bit bias operations without changing the argument limit.
The 67-word expansion frame is primarily quote-mask storage, not
spills. Startup normalization and raw-count alternatives increased
resident size; the existing helpers are retained.

Preceding pass, native PDP-6 256KW SIMH with reused GCC kernels and private media:
74/74 minimal and 124/124 standard core probes, 38/38 minimal and
53/53 standard isolated GETOPTS/diagnostic probes, and 24/24 isolated
pipeline probes (including five, six and eight stages). These are
313 passing observations with overlapping coverage. The combined
minimal suite repeated at 95/96, with an identical result table on
the preceding baseline: GETOPTS-FUNCTION exceeds the shared stored-node
budget after earlier function definitions. Its isolated probe passes.
An initial pipeline timeout did not recur; its cause is unconfirmed.
All completed native media checks were CLEAN after orderly HALT.
PS logical VM remains 12288/18432 words; no peak or timing claim.
GCC/KCC SIXBIT join tests pass on SIMH and AAP, including dirty right
tails, and an unused archive has no executable footprint. Host
snapshot, executor, dispatch and diagnostic regressions pass.
KA10/KCC DSH runtime remains open. Evidence:
`$TMPDIR/dsh-stack-audit.IQwZGc3a`; preceding counted-literal pass:
`$TMPDIR/dsh-packed-literals.3I4Gy8`.

Alias expansion now shifts the owned pointer vector once, backwards.
All replacement words share the cleared first quote mask; unchanged
tail masks remain at their original indices. The glob cursor advances
only after the last replacement and once per original tail argument,
including unmatched and multi-result patterns. Ctrl-P and VI history
actions share navigation and undo invalidation in the TTY reader.
The 67-word expansion and 107-word standard TTY frames are unchanged;
the glob frame grows from 33 to 34 words (GCC PDP-6). Moving masks to
heap storage would not reduce the fixed EXEC stack reserve and could
consume an additional heap page; sparse storage needs a measured
whole-process benefit. The draft, persistent search pattern, and
editor undo buffers have overlapping lifetimes and must not alias.
Direct append through the allocator and pointer-only alias shifting
with mask moves grew GCC PDP-6 initial VM by 1 and 3 words each,
respectively; the share-mask formulation saves 10 words minimal and
8 standard before the four-word standard history reduction.

Native PDP-6 SIMH with the reused 256KW GCC kernels and private media:
82/82 minimal and 132/132 standard probes, including the nested glob,
alias replacement with quoted and unquoted tail patterns, full argv
bounds, unmatched glob, and standard history recall. Both orderly HALT
and D6FS postflight checks are CLEAN. PS logical VM is 12288/18432
words. Host executor, snapshot/profile, history cache, exact record
and VI history/undo (24/24) pass. No timing or peak RAM claim.
Earlier fixture logs labeled 96KW actually used 256KW boot.ini files;
the existing test driver now refuses mismatched prebuilt memory sizes.
The earlier qualification counts remain valid for 256KW.
One full-run wrapper exited after reporting success because its script
was edited while running; the completed result tables, VM output and
CLEAN media checks are intact. The final driver repeated focused runs
at 24/24 minimal and 39/39 standard, both CLEAN, and rejected the
deliberate 96KW/256KW fixture mismatch before repacking.
KA10/KCC DSH runtime remains open. Evidence:
`$TMPDIR/dsh-argv-audit.yc2W81cy`.

The worker decoder now admits the maximum possible chunk count before
the walk (at most 12 transport chunks plus the two startup arguments,
under the existing 192-word limit). Contiguity, every chunk header,
integral word count and final total remain checked before any write.
Since every admitted chunk is nonempty, compaction uses a counted
do/while loop; GCC PDP-6 emits SOJN instead of SUBI/CAME/JRST.
Validated signed counts avoid unsigned bias and the already decoded
positional count is reused instead of reextracting the packed field.
The 54-word wrapper (two 24-word vectors) and seven-word decoder
frames remain unchanged. Both vectors are simultaneously live across
execution; moving them to heap or overlaying them is not a proven RAM
saving. Compiler research is documented in GCC TODO only.

The host snapshot and decoder fixtures pass both profiles, including
all 192 transport lengths, malformed chunks, 14/15-argument overlong
transports, buffer guards and unchanged rejected input. The first
candidate passes 42/42 minimal and 57/57 standard native PDP-6 256KW
SIMH probes (background-worker and multi-stage pipelines). Final
signed-bound builds pass 35/35 minimal and 50/50 standard probes
(pipeline isolation, positional/function state, eight stages).
All four media checks are CLEAN after orderly HALT; logical VM during
PS remains 12288/18432 words. No timing or peak RAM claim; KA10/KCC
DSH runtime remains open. Evidence: `$TMPDIR/dsh-worker-audit.aQmaYRVh`.

The RUN footer borrows the existing launch view instead of receiving
five individually extracted descriptor/group fields. This removes four
outgoing stack words from dsh_build_view (19 to 15 fixed frame words
on GCC PDP-6 and KA10); dsh_run_finish stays at five. The count/fill
contract, descriptor maps, group settings and 192-word bound are
unchanged. Host packed RUN/EXEC (4225 length pairs), profile, executor
and FD ownership fixtures pass. Native PDP-6 256KW SIMH passes 82/82
minimal and 132/132 standard probes with orderly HALT; logical VM
during PS is 12288/18432 words. No timing or peak RAM claim; KA10/KCC
DSH runtime remains open. Evidence: `$TMPDIR/dsh-launch-audit.Vg76T1Sl`.

The bounded RUN footer now calculates its final size once and appends
descriptor maps through a local write cursor. The signed total is safe
because admitted records use at most 192 words and the three-bit map
mask contributes at most three. Comparison against arbitrary unsigned
capacity remains unsigned. Header, map order, count-only and refusal
semantics are unchanged. The five-word GCC footer frame is unchanged.
The combined change removes six GCC words on both CPUs and three KCC
words; the GCC TODO records the range-analysis opportunity.

Three alias experiments were rejected on GCC PDP-6: a shared word-span
scanner added 8/12 minimal/standard words; direct slicing into an exact
owned record added 5/5 despite reducing the alias frame from 19 to 7;
sharing that allocator with glob/argv insertion added 11/11 and left
an eight-word alias frame. Existing canonical record ownership and
alias behavior are retained. The append-only insertion variant again
added one word per profile. No timing or peak RAM claim is made.

Host RUN/EXEC (4225 length pairs), profile, executor and FD ownership
tests pass. Native PDP-6 256KW SIMH passes 82/82 minimal and 132/132
standard probes; both D6FS postflight checks are CLEAN after orderly
HALT. PS logical VM remains 12288/18432 words. KA10/KCC DSH runtime
remains open. Evidence: `$TMPDIR/dsh-alias-scan.CN8WHbnA`.
