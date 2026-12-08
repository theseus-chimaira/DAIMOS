# KCORE feature TODO (K01-K17)

Updated: 2026-12-08 V104. Open implementation work only.

K01-K04 closed v1718/v1730/v1803/v1801, K05-K09 closed through
v1959 and the scoped basic KA10 K17 milestone closed v1974.
The staged K10-K14 contracts are accepted. Their completion
evidence remains in PROJECT-STATE.MD, KCORE.MD and the respective
design reports; no completed checklist is repeated here.
RAW PURE and mode3 remain OFF by default. Outstanding release and
broader profile tests are owned by TODO.MD. Feature-specific tests
belong in daimos-testkit. No physical hardware test requirement.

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

## Optional KCORE: compressed mutable memory (mode3)

- [ ] **K15 - Compressed process lifecycle.** Retain accepted v1981-v1999
  staged lifecycle, exact owner/finalizer accounting, known-pin retry,
  healthy PI6/READY_ONCE, nonresident TERM, EXEC and bidirectional
  placement. Default-OFF; keep destroy refusal for unsafe contexts.
  Open: foreground pressure (stock/marked ECHO timeout before child
  publication), broader physical-model lifecycle and active RT FULL/DROP
  latency. Preserve actual terminal wake/WAIT, slot/u-area identity,
  written-stack guards, MM ownership, root integrity and negative
  traces. Representative stack high-water now; exhaustive bound deferred
  until feature stabilization. No maximum capacity claim.
- [ ] **K16 - Failure recovery.** Preserve v1989-v1993 exact FULL count/
  phase, known-pin rollback, idle retry, physical-model FREE/SOURCE
  rollback and native dirty DROP REBASE/UNPIN/HOLD. Complete physical-
  model dirty DROP, ambiguous owner, irrecoverable source loss/corruption,
  allocation/refusal and cancellation matrix; no damaged-text resumption,
  leak or double release. Keep HOLD quarantined, original source/pin
  authority, bounded retry and default OFF. Controller loss/return
  policy after K16. See design/kcore-k16-physical-full-v1992.md and
  design/kcore-k16-dirty-drop-v1993.md.

## Execution boundary

K01-K09 and basic K17 closed in scoped contracts. Broader release
matrices and RAM optimization remain in TODO.MD/SIZEOPT.MD.
K10-K14 staged contracts accepted; K15/K16 optional and default OFF
until safe. Full KA10 post-0.9. Historical implementation detail at
Git d98cc543 and PROJECT-STATE.MD/KCORE.MD, not open tasks.
