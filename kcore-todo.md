# KCORE feature TODO (K01-K17)

Updated: 2026-12-08 V104. Open implementation work only.

K01-K04 closed v1718/v1730/v1803/v1801, K05-K09 closed through
v1959 and the scoped basic KA10 K17 milestone closed v1974.
The staged K10-K14 contracts were accepted historically. The
mutable-memory compression portions were subsequently retired; they
are not current requirements. Completion evidence remains in
PROJECT-STATE.MD, KCORE.MD and the respective design reports.
RAW PURE remains OFF by default. Mutable-memory compression is removed. Outstanding release and
broader profile tests are owned by TODO.MD. Feature-specific tests
belong in daimos-testkit. No physical hardware test requirement.

## Fixed KCORE production scope V20261211.37

The operator stopped the 8K/9K reduction campaign on 2026-12-11.
Use the integrated V35-P1 production baseline: PDP-6 9552 fixed words,
KA10 9568, with V345-V350 scheduler/atomic wait fixes retained. Aim for
approximately 9.5 KW, not a smaller size milestone. No artificial
padding or removal of necessary functionality. Normal 32K minimal
kernel guest PASS; 133 words beyond unchanged boot stack. Production
V35 P10FOLD min1 is default. Isolated V35 9451/9467 is historical only.
Preserve EXEC/RUN, raw swap, RAW PURE, PI atomicity and public behavior.
Prioritize remaining functional/release gates in TODO.MD; measure fixed,
configured MRES and actual RAM separately. The historical reduction
steps below are retained as evidence, not outstanding work.

- [x] Remove unused file_path_setchar/vfs_name_setchar (17 words).
- [x] Expand existing P10FOLD over fixed handwritten objects: 86 vs 68
  linked words saved, fixed decoder unchanged.
- [x] Consolidate PURE node/mount owner scans (42 linked words saved).
- [x] Consolidate MM pinned verify/transfer/shrink/grow validation
  (113 linked words saved, V12). Retain MM ownership; no extra MRES
  interface or persistent state.
- [x] Scheduler: share resident/VM_NONE/fatal-close/retry classification
  (48 linked words saved, V13). Retain intrusive run queue provisionally:
  one global word, existing descriptor RH; avoid scanning empty/sleeping
  slots on every normal dispatch. No timing benchmark yet.
- [x] Consolidate EXIT/TERM/failed RUN non-sleeping cleanup (16 linked
  words saved, V14). Share stack-owner guard, TTY/VM, u-area/runq and
  retry epoch; keep separate terminal identity and lifecycle policy.
- [x] Share VFS mount identity, owner/barrier and retirement checks
  (46 linked words saved including dead duplicate FILE move, V15).
  Preserve independent DTFS/D6FS state rules and exact-root barriers.
- [x] V16: shared FILE character/word admission and cursor lock;
  remove unnecessary AC6/7 saves from native word I/O. Complete
  MonitorFS synthetic namespace ownership, move DTFS mount and D6FS
  mount/rawread front ends into their existing MRES. 314 linked fixed
  words saved; configured fixed+MRES also decreases by 70 lowmem/20 full.
- [x] V17: shared sorted MM extent search, forward BLT deletion,
  backward insertion, allocation retry and PI restoration; eliminate
  redundant gap-scan work. Save 46 fixed words, MRES unchanged.
- [x] V18: shared VM mapping hold/release, MEMFS query/release,
  BRK extent lookup and zero-tail; single checked storage mode read
  and XOR publication. 21 fixed words saved, no MRES changes.
  Retain independent storage mode while transition metadata can be
  temporarily inconsistent. No new resident data.
- [x] V19: TTY MRES owns character read/write policy and data-path
  admission; share fixed controlling-session check with PROCCTL.
  Simplify checked ATTACH frame. Save 131 fixed words, TTY MRES +90,
  combined resident configuration -41. Normal 32K guest PASS.
- [x] V20: shared PID/group admission, event returns, WAIT report
  encoding and GETTEARDOWN delay. Save 16 fixed words; MRES unchanged.
- [x] V21: common owned-path and root-path argument frames, simplify
  PROCINFO/MEMINFO. Save 11 linked words, MRES unchanged.
- [x] V22: shared FILE free-slot scan, SEEK/word-I/O return, PIPE
  read/write frame and reference admission. Save 36 linked words;
  representation and MRES unchanged.
- [x] V23: common VFS mount-bit result and parent crossing, shared
  mapped syscall dispatch and record span helper. Save 43 linked words.
- [x] V24: MonitorFS owns read-only GETTEARDOWN diagnostics; save
  127 linked fixed words, MRES +129.
- [x] V25: direct packed process/TTY fields and CHLD state test;
  save 37 linked fixed words, MRES unchanged.
- [x] V26: register-preserving VFS read-only admission, shared
  write frame, compact MOUNT and provider admission. Save 20 linked
  fixed words, MRES unchanged.
- [x] V27: shared parent resolution/access, FILE creation frame,
  credential packing and shorter return paths. Save 27 linked fixed
  words, MRES unchanged.
- [x] V28: smaller FILE and PURE owner scan frames and direct
  packed-field extraction. Save 27 linked fixed words, MRES unchanged.
- [x] V29: incoming-link runqueue removal, shared wake commit and
  compact process/WAIT/TTY scan fields. Save 35 linked fixed words.
- [x] V30: compact RUN descriptor/startup copy, VM argv/env frame
  and redundant EXEC field operations. Save 21 linked fixed words.
- [x] V31: shared seven-register return leaf, including normalized
  EXEC local frames. Save 16 linked fixed words.
- [x] V32: PROCINFO body in pinned MonitorFS, fixed gateway retained;
  save 112 fixed words, MRES +113. MEMINFO remains fixed because of
  boot-time immediate/provider binding. No extra optional syscall.
- [x] V33: shared mapped word I/O and variable TTY/PIPE read frame,
  common mapped lookup return. Save 18 linked fixed words.
- [x] V34: shared six-register return and normalized FILE walker
  save layout. Save eight linked fixed words. P10FOLD experiment
  min1 33 words vs min2 54 words: retain min2, no toolchain change.
- [x] V35: choose compatible donor subsets instead of reserving unused
  occurrences; deterministic ordering. New min1 folds 71 vs old min2
  54, fixed -17 and GE MRES -2. Existing safety rules unchanged.
  Explicit min1 candidate build option; installed tools unchanged.
Further structural size-only work, 9 Kiword and 8K gates, and the
size-driven AAP instruction-analysis campaign are retired for this
production scope. Investigate actual compiler/assembler/kernel defects,
RAM or performance regressions as functional work; use existing Policy
and tests. Do not change mandatory resident boundaries merely for size.

## P0: remaining interrupt-latency and terminal qualification

- [ ] Requalify storage/terminal overlap, simultaneous paced CTY/DCS/GE,
  full pressure and tape. V91 fixed reproduced PI2/PI3 priority DRL
  by moving PDP-6 DCS to PI4 and guarding stopped/armed state.
  Keep root fail-stop, no retry. Sequential three-TTY passed; concurrent
  burst both old/new timed out, cause open. Do not conflate older
  untraced HALTs. Match driver/emulator; Type630 device-model checks,
  not physical hardware. See DCS-DCT-PRIORITY-20261208-V91.MD.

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

## Execution boundary

K01-K09 and basic K17 closed in scoped contracts. Broader release
matrices and RAM optimization remain in TODO.MD/SIZEOPT.MD.
K10-K14 staged contracts accepted historically; mutable-memory compression
work (K11-K16 where applicable) is retired by operator decision. Full KA10 post-0.9. Historical implementation detail at
Git d98cc543 and PROJECT-STATE.MD/KCORE.MD, not open tasks.
