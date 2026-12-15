# DAIMOS current project state

Updated 2026-12-15. Current implementation and scoped acceptance only.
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

Native CAT/CMP, MAKE, DARC/DLINK/OBJDUMP and the core utility sources
exist. The source-linked tool-specific acceptance requirements and
remaining utility work are in TODO_USERSPACE.MD. Do not equate source
presence or a host build with native acceptance. LOGIN password-hash
migration, installation/recovery and clean native self-hosting are
release blockers. Manuals/SIXMD metadata are optional for execution.

## Toolchain and native self-hosting

- Installed development GCC cc1 at
  `$PDP10_PREFIX/lib/gcc-lib/pdp10-dec-none/3.2/cc1`: SHA256
  `3d7610f1b4003a2481f9db5ea22f0ecab3cedae60c12f207456363d2a3c5de8e`
  (verified 2026-12-15). Qualified installed source tree was published
  at 9ceef9a0c98cdc88eb4ca4f30194df0e946d7fad. The current GCC
  checkout is afefe202448bf83df95e17b507d4d138f58a6ace; do not infer
  that its entire tree or concurrent private candidates are installed.
- GCC O2 and Os candidate campaigns are tracked in pdp10-doc
  TOOLCHAIN/GCC-PDP6-O2-OPTIMIZATION.MD and
  TOOLCHAIN/GCC-PDP6-OS-OPTIMIZATION.MD. Independent KCC, direct physical
  access, cross-CPU and clean full-build qualification remain separate.
  Compiler/assembler defects take priority over other development.
- Latest private GCC candidate (2026-12-15): keep inner initialization
  constants local instead of extending their carriers across calling
  outer loops. Operator-approved RAM-first timing policy permits at
  most 1 percent additional ticks per matched Os/O2 profile if at
  least one RAM metric decreases and neither increases. Compare
  predecessor, installed baseline and fixed pre-exception anchor;
  all correctness and applicable physical gates remain strict.
  Four Indirect Root O2 profiles each save three resident words and
  two peak-stack words for 118576 additional ticks (0.534/0.535
  percent nofold/legacy). H1024 both modes, G462 exact462, canonical
  DAS4, existing Os/O2 observer32, directed72, field-offset eight
  negative/eight corrected and sibling36 pass. Four explicitly
  accepted RAM tradeoffs per mode; no rejected regressions. O0/O1/Os
  unchanged. Four relative Os size deficits (12 words in aggregate)
  reopened because O2 became smaller; these are diagnostic. Os stack,
  O2 timing and admissible equal-size Os timing remain closed.
  Two equal-size stack-priority conflicts remain (19360882 ticks
  per mode); Indirect Root peak Os/O2 now 12/13, with O2 three words
  smaller. Independent production qualification remains open;
  observer not exhaustive. Not installed or published. Evidence
  `$HOME/tmp/gcc-local-initializer-carriers.f90WeKNO`,
  manifest SHA256 `2ccc217c0768c3efee6b4022e89323caad84c1161b25ea0f1441be61f54e1acd`,
  cc1 SHA256 `43614ab97f0024db0f67d0be5c1a7277f3df8ed6ed4d7b0245d954dedb735e42`.
- Live prefix: current host KCC, its canonical runtime and shared
  freestanding archives, P10RUN and its canonical backend entry points
  installed on 2026-12-15. GCC cc1 unchanged; GCC-specific math/stdio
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
  TOOLCHAIN/DLINK-NATIVE-CAPACITY.MD. The host mirrors and OVLPACK core
  remain independent; no new native guest qualification is implied.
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
  host-tool consolidation. The two host source copies remain identical.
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
