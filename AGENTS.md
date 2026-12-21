# DAIMOS agent budget policy

This policy applies to orchestration in this repository. It does not
replace the DAIMOS project instructions or authorize additional scope.

For KCORE work, use the local `daimos-kcore` skill and `pdp10-asm`
for instruction-level assembly optimization. The KCORE skill routes to
current source, Policy and documentation; it is not a second specification.
For KCORE production work, read `.devspace/kcore/KCORE-AGENT-CONTRACT.MD`
and the current open work in TODO.MD and kcore-todo.md. Consult the
`KCORE-AGENT-BASELINE.MD` for reference builds only. Retain the
fixed KCORE near 9.5 KW on PDP-6
and KA10, prioritizing correctness and release qualification. No further
size-only campaign, feature removal, or artificial padding. Prefer common
implementation; measure configured KCORE+MRES and live RAM separately.

For native worker builds and distributed regression jobs, use
`.devspace/kcore/KCORE-WORKERS.MD`. The fixed baseline dispatcher
is qualified on Basilisk and Android; candidate deployment remains
separate. Use the specified versioned prefixes and one job per worker.

- Minimum reasoning effort: medium for every agent, provider, task and
  evaluation. Never select low, minimal or off, including smoke tests,
  research, direct Pi calls, Codex and DevSpace delegation. Use medium,
  high or a higher supported level. Pass the effort explicitly where
  supported; if the minimum cannot be selected, do not dispatch. Do not
  reduce reasoning to fit a timeout or quota; use bounded longer timeouts
  or stop on provider/availability errors.
- Model inference timeout: 1800 seconds (30 minutes) total per request.
  For streaming requests retain 120 seconds to the first token and
  90 seconds of stream inactivity. Do not stop a productive stream
  before the total limit solely because reasoning is lengthy.
  Stop on explicit provider, authentication or quota errors; no paid
  fallback. This does not change build, emulator or worker timeouts.
- Additional monetary budget: zero. Never purchase credits, enable billing,
  upgrade a plan, or fall back to a paid model or API.
- Default: perform all work directly with the primary assistant and
  normal DevSpace tools. No model delegation, provider screening or
  external model requests. Pi is retired from DAIMOS work: do not
  invoke it, directly or indirectly, for any task. All Pi profiles
  are disabled. The browser bridge must not be used for model dispatch.
- Codex is the sole delegation exception, and only when the operator
  explicitly requests Codex for the current task. Never dispatch it
  automatically or infer permission from a general request to continue,
  review, optimize or test. At most one delegated session per calendar
  day (Europe/Berlin), using existing included five-hour quota only.
  No parallel Codex sessions, second run or continuation that day.
  Check prior use and remaining included quota before dispatch; when
  uncertain, skip. Record dispatch in the orchestration log.
  Use medium or higher reasoning and the inference timeout above.
- Do not use any other model provider, even if free. Do not reactivate
  a retired provider without explicit operator approval and a policy
  change. Historical provider qualifications are not dispatch authority.
- Never retrieve keys from the password store or inspect credential
  values. Never transmit credentials or secrets. Do not copy credentials
  to build workers. Provider qualification history is not dispatch authority.
- If Codex is explicitly authorized, use only approved data scope,
  read_only for reviews and an isolated worktree with write-mode
  allowed for implementation. No further delegation or automatic merge.
- Read PROJECT-STATE.MD and relevant pdp10-doc material first. Prioritize
  compiler/assembler correctness, RAM words, then execution speed. Tests
  belong in daimos-testkit. Check whether Policy suffices before adding
  verification mechanisms. Reuse library functions, avoid workarounds and
  feature creep, and preserve unrelated working-tree changes.
- Require concrete evidence; verify results with the actual toolchain and
  tests before integration. No automatic merge.

## Charybdis thermal restriction

- Until the operator lifts this restriction, all DAIMOS development
  workloads on Charybdis must share a single logical CPU (CPU 1).
  Verify process affinity before starting any build, test or sweep;
  use one worker and never run parallel computational workloads.
  The DevSpace server is currently pinned; recheck after a restart.
- Do not retry or restart RTL checks. Preserve their existing results.
- PCjs may resume only after cooling down. The local guarded replay
  starts at or below 70 C and stops at 85 C or on sensor failure.
  These are conservative operational limits, not CPU specifications.
  Never automatically restart after a thermal stop.
