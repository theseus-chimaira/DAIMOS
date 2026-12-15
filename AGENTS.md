# DAIMOS agent budget policy

This policy applies to orchestration in this repository. It does not
replace the DAIMOS project instructions or authorize additional scope.

For KCORE work, use the local `daimos-kcore` skill and `pdp10-asm`
for instruction-level assembly optimization. The KCORE skill routes to
current source, Policy and documentation; it is not a second specification.
For KCORE production work, read `.devspace/kcore/KCORE-AGENT-CONTRACT.MD`
and the current open work in TODO.MD and kcore-todo.md. Consult the
historical `KCORE-AGENT-BASELINE.MD` for reference builds. The 2026-12-11 production scope supersedes the former 8K/9K
reduction targets: retain the V35-P1 fixed KCORE near 9.5 KW on PDP-6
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
  to build workers. See .devspace/kcore/LLM-PROVIDERS.MD for history.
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
