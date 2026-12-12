# D6 block codec: residual qualification

The v1464 production decision supersedes the historical v054 staging
plan. The canonical v1421 block codec is production-integrated in
Stage-1, KCORE, EXEC/PURE, TSFS and host executable producers. D6LZ36
has been removed; no mixed-format fallback. See KCORE.MD,
PROJECT-STATE.MD (v1464/v1488), and the versioned codec design reports.
The obsolete migration checklist is in Git history, not active work.

- [ ] Requalify current source-matched linked codec consumers where
  required by the remaining boot/profile and fault-pressure matrices
  in TODO.MD. Include exact decoded length, malformed input, overflow,
  partial-output refusal, source/pointer bounds and failure-atomic
  publication; preserve original ABI and fixed low-core layout.
- [ ] Measure wrapper-inclusive stack and transient MM high-water for
  current decoder/producer paths under relevant worst-case input,
  refill, malformed-stream and resource-pressure tests; include
  alignment and stack reservations. No additional permanent RAM
  without measured net benefit. Retain the 32K kernel-only regression;
  full 32K userspace is a separate deferred size goal.
- [ ] Keep all current host producers and native readers source-matched;
  test bit-exact round trips and linked ABI preservation in the
  remaining toolchain/host-image regression gates. Do not revive
  obsolete v053/v054 routines or D6LZ36.
