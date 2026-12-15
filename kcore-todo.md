# KCORE feature follow-up

Only feature-specific open work. K01-K09 and basic K17 are accepted in
their scoped contracts. General release matrices and RAM accounting are
owned by TODO.MD. Current KCORE architecture: KCORE.MD.

## P0. Interrupt latency and terminal qualification

- [ ] Requalify storage/terminal overlap, simultaneous paced CTY/DCS/GE,
  pressure and tape. The PDP-6 DCS priority correction (PI4) and
  stopped/armed guard are integrated; sequential three-TTY passed,
  concurrent burst timed out. Preserve root fail-stop, no retry. Match
  driver and emulator; diagnose rather than infer cause from old HALTs.
  See pdp10-doc/KERNEL/DCS-DCT-PRIORITY.MD.

## Post-0.9. Full KA10 architecture

- [ ] Implement both relocation registers and optional high segment;
  evaluate shared TEXT, native executable and PDP-6 compatibility
  policy, additional controllers and direct non-paper-tape read-in.
  Complete broader root/drum/swap, RAW PURE, pressure, recovery and
  RAM qualification. Qualify optional features before enabling them.
  Do not make this a basic 0.9 KA10 prerequisite.
