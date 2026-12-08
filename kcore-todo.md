# KCORE feature TODO (K01-K17)

Updated: 2026-12-07. Open implementation work only.

K01-K04 closed v1718/v1730/v1803/v1801, K05-K09 closed through
v1959 and the scoped basic KA10 K17 milestone closed v1974.
The staged K10-K14 contracts are accepted. Their completion
evidence remains in PROJECT-STATE.MD, KCORE.MD and the respective
design reports; no completed checklist is repeated here.
RAW PURE and mode3 remain OFF by default. Outstanding release and
broader profile tests are owned by TODO.MD. Feature-specific tests
belong in daimos-testkit. No physical hardware test requirement.

## P0: remaining interrupt-latency and terminal qualification

- [ ] Requalify wider physical storage/terminal overlap and full pressure.
  V91 repairs the reproduced background SOURCE/WAIT root-I/O HALT:
  old DCS PI2 blocks Type-136 PI3, DSK reports DRL. PDP-6 DCS PI4
  plus stopped/armed source guard corrects the priority ordering;
  KCORE/DSK MRES identical, +2 DCS TEXT only. V54/V90 GCC/KCC
  eight-repeat suites PASS CLEAN,196 actual nested DCT RX intervals,
  zero DRL. Sequential three-TTY routing passes; simultaneous burst
  remains unqualified (both old/new time out in bounded control).
  Keep root fail-stop; no new retry. Do not equate older untraced
  V63/V64/V65 storage HALTs with this proven cause. Their evidence
  stays in PROJECT-STATE.MD and versioned reports. Requalify tape,
  pressure, physical Type630 and remaining storage priority paths.
  See pdp10-doc/KERNEL/DCS-DCT-PRIORITY-20261208-V91.MD.

## Post-0.9: full KA10 support (not a 0.9 release gate)

- [ ] **K17 follow-up - Full KA10 architecture and qualification.**
  Implement both relocation registers and the optional high segment,
  evaluate shared TEXT, define KA10-native executable and reverse PDP-6
  compatibility policy, support additional native controllers and direct
  non-paper-tape read-in, and complete the wider hardware, drum-root,
  root and swap,
  RAW PURE, multi-process pressure, failure/recovery and measured RAM
  qualification matrix. Qualify optional features before enabling them.
  Do not make these tasks prerequisites for the basic 0.9 KA10 milestone.

## Optional KCORE: compressed mutable memory (mode3)

- [ ] **K15 - Compressed process lifecycle.** Complete RUN, EXEC,
  SLEEP, wake, WAIT, EXIT, PI6 retry, terminal detach and VM destroy
  for mode3, with exact finalizer/owner accounting. Keep the existing
  mode3 destroy refusal until the lifecycle is demonstrably safe.
  v1981 staged slot-zero service selection and clean retry subgate
  accepted: native PDP6/KA10 each46 calls, five unsafe controls and
  K14 regression PASS. +173 staged TEXT (combined2180), zero DATA/BSS.
  v1982 terminal exact-span PREVM identity and staged VM destroy
  accepted: existing dying BRK word0407 retains encoded,,base;
  word067 RH remains EXIT status. Native each65 direct +65 staged VM
  operations/CPU, six unsafe controls and RAW/K14/service regressions
  PASS. +336 MRES TEXT, staged VM -8, default OFF byte-identical.
  v1983 source-built experimental package accepted: strict swapless
  TSFS, mutually exclusive with old codec, GCC/KCC mode switching
  byte-identical. Net incremental resident2093/2508 words. 64K SIMH
  installed PURE and admitted three children before bounded timeout.
  v1984 actual slot3 mode3 restore/finish and checked8 directory/
  9 RAW guest WAITs. Observer stopped before final MM/HALT; fixed
  parser, independent trace and eight negative controls PASS.
  Physical PI6/READY_ONCE, EXEC/nonresident terminal/finalizer remain
  open. Native GCC FULL/service/terminal and RT fallback PASS.
  Capacity regression: directory8 vs RAW9, seven239 vs RAW3584,
  equivalent net21322 saved but largest aligned3584 with31078 free.
  v1985 lower-sector placement during original pinned DROP accepts
  native/source-build gate. Exact proposed destination escrow, no
  extra owner/descriptor or published RAW/bitmap relocation. GCC5460/
  KCC6504 MRES, fixed KCORE and RAW byte-identical. Matched 64K
  aligned-capacity replay PASS:12 children (fixture ceiling) vs9 RAW
  and8 old placement, four239-word bitmap owners, actual moved-source
  FULL/finish and12 checked WAITs, final MM/HALT. Net equivalent
  saving11186; no maximum-capacity claim. PI6/READY_ONCE, EXEC,
  nonresident terminal and K16 still open before live activation.
  v1986 native actual selector44/service16 per CPU/compiler, six
  unsafe selector mutants per compiler reject. Actual healthy physical
  PI6 in TAPE during relocated mode3 restore, READY_ONCE and first
  dispatch, all12 WAITs and exact final MM/HALT PASS. Ten corrupted
  trace controls reject. Healthy PI6 gate closed, no production growth.
  v1987 actual healthy 64K stopped mode3 foreign TERM: slots4/5/6
  each251 words, no restore, all10 exact TERM/WAITs; actual restored
  slot3 marked-to-unmarked EXEC4096->2048, same slot/u-area and new
  record, reservation retired. All12 waits, final MM/HALT, unchanged
  root tapes, eleven corrupted traces reject. Native regression
  v1934/v1681/v1982/v1985 PASS, v1681 real stack guard linked.
  Healthy EXEC/nonresident terminal accepted. v1988 full original
  native finalizer21 calls/CPU/compiler, eight mutants reject.
  Actual 64K known external pin PREVM retry slot4 063000/251,
  real idle delay16->32->64, exact original span/status/payload,
  release only test pin; all12 waits, restored EXEC, final MM/HALT.
  Eleven corrupted trace controls reject. Known-pin physical PREVM
  accepted; K16 dirty FULL/DROP and broader physical faults follow.
  v1995 healthy 48K physical directory and matched RAW lifecycle
  both five children, exact WAIT/final MM/HALT/root integrity PASS;
  directory three nonresident TERMs, FULL/EXEC4096->2048, eleven
  negative traces reject. Free4950->16088 (+11138) but rounded APR
  2048->3072, no sixth child. Lower-only placement leaves four small
  bitmap owners in separate APR regions. Real DSH test-only marked
  relink/login/SET pass; ECHO times out, no physical DSH mode3 proof.
  v1996 bidirectional exact placement accepts higher leading fragment
  without sacrificing a full APR. GCC/KCC optional TEXT +33/+36,
  zero permanent data, fixed KCORE unchanged. Native placement/FULL/
  terminal and v1993 dirty DROP regressions pass both CPUs/compilers.
  Matched 48K RAW/lower/bidirectional 5/5/8 children; all8 exact waits,
  four nonresident TERMs, FULL/EXEC and final MM/HALT. 64K retains12
  with exact lifecycle. Eleven trace mutants reject per profile.
  Matched 48K capacity subgate accepted; not maximum capacity.
  v1997 real 48K DSH controlled terminal wake accepted: unchanged
  program payload, test-only PURE/mutable flags, independent CTY
  pressure parent; actual mode3 242 words vs3200 RAW suffix, FULL
  APR16384, stable identity/variable, two typed WAIT57s and HALT.
  Replay/MM checkpoint/hash verification and six mutants PASS.
  Stock ordinary/marked ECHO both time out before child publication;
  foreground pressure remains open.
  v1998 continuous physical DSH MM high-water accepted for the
  controlled workload: 71 watches, 103 writes, 21 stable states,
  peak42402/49152 (free6750), max MM13/32. FULL extra498 words
  (bitmap242 + workspace256); DROP copy bound42031. Source-linked
  exact writer objects, snapshots, eight negative controls, typed
  WAIT/HALT and source hashes PASS. Not a general maximum or RT
  measurement. v1999 corrected sparse written-stack watermark,
  same-tree diagnostic mode invalidation and private EXIT/idle FULL
  scan boundaries. Native both CPUs, old bounds/canary regressions,
  same-tree inner0/1/0 and actual 48K DSH lifecycle PASS. Private
  written113/205, idle110/255, no default object growth. Separate
  uninstrumented actual DROP PI boundary inner369029/outer369318
  SIMH time units, no active RT owner; four negative controls reject.
  Controlled written-stack subgate accepted. Keep diagnostic
  overflow/bounds regressions and representative workload watermarks;
  investigate near-capacity results or substantial increases.
  Exhaustive worst-case AC17 analysis and stack sizing are deferred
  until feature stabilization, not K15 acceptance gates.
  RT-active/FULL latency remains open.
  Experimental option only, default OFF.
- [ ] **K16 - Failure recovery.** Handle corruption, source loss,
  allocator refusal, torn or overlapping data, uncertain MM ownership,
  restore cancellation and terminal failure without leaks, double
  release or unsafe process resumption.
  v1989 staged exact FULL count/phase and BRK target escrow accepted
  natively, zero persistent words. Explicit slot0 rollback only on
  known pins and exact geometry; HOLD remains quarantined. Host
  16,777,216 round trips, native82 FULL/80 recovery per CPU/compiler,
  nine mutants reject. Optional TEXT +377 GCC/+458 KCC, stage OFF
  byte-identical. v1990 native original idle deadline/armer/backoff
  and tagged service accepted, HOLD skipped, mixed RAW/directory.
  Linked package GCC5917/KCC7055 (+457/+551 vs v1988), zero fixed
  or per-slot growth, reproducible switch, experimental flag OFF.
  v1991 bootable physical FULL known-pin PAIR failure/rollback
  accepted; actual idle retry16->32->64, restored EXEC and all12
  waits/final MM/HALT. Matched12, free1789->1332 (-457), aligned
  gap512 unchanged. No production changes. FREE/SOURCE physical
  faults, dirty DROP and source-loss policy remain open.
  v1992 actual 64K source-built FREE/SOURCE physical rollback
  accepted; target free refused twice after unpin, source unpin
  refused twice after target retirement. Five scoped refusals,
  four original idle retries16->32->64->128->256; exact full
  MM/bitmap/BRK, subsequent FULL/EXEC, all12 waits and final
  MM/HALT PASS. Fifteen negative traces reject. MRES5917/BSS0,
  no production change. Dirty DROP, ambiguous ownership physical
  tests and irrecoverable source-loss/corruption remain open.
  Controller loss/return discussion deferred until K16 complete.
  See design/kcore-k16-physical-full-v1992.md.
  v1993 staged dirty DROP exact original-pin REBASE/UNPIN/HOLD
  accepted natively. Bounded disjoint prefix write failure or refused
  candidate commit may convert exact original PROCESS to RAW; never
  run damaged text. Existing backing/067 preserve suffix, full length,
  credential; revoke authority before each MM operation, reauthorize
  exact unchanged refusal only. Original slot-zero idle clock, no
  new pin/allocation/I/O or permanent process words. GCC/KCC PDP6/KA10
  each25 counted DROP plus actual reclaim, six mutants reject.
  Provisional FULL SOURCE tag collision fixed by two-bit marker.
  Linked GCC6377 (+460)/KCC7620 (+565), BSS0, fixed KCORE
  unchanged; both OFF/ON/OFF/ON repeatable, GCC OFF identical to
  v1992 physical package. New explicit flag requires directory idle.
  Physical dirty DROP, ambiguous owner physical qualification and
  irrecoverable source-loss/corruption remain open. Default OFF.
  See design/kcore-k16-dirty-drop-v1993.md.

## Execution boundary

1. Finish K01-K04 correctness prerequisites.
2. Finish K05-K09 mandatory PDP-6 RAW PURE implementation.
3. Finish K17 basic native KA10 boot and PDP-6-equivalent acceptance for 0.9.
   Full KA10 support follows after 0.9.
4. Implement K10-K16 only as the optional compressed-memory feature;
   mode3 stays disabled until safe and accepted.

Each item is a feature-completion task, not a claim of a newly reproduced
bug. Full physical test matrices, RAM tuning, optimization, other hardware
backends, filesystem features and post-feature release work are tracked
separately in the consolidated `TODO.MD` and related documentation.
