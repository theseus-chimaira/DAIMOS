# DAIMOS agent budget policy V1

This policy applies to orchestration in this repository. It does not
replace the DAIMOS project instructions or authorize additional scope.

For KCORE production work, read `.devspace/kcore-v1/KCORE-AGENT-CONTRACT-V1.MD`
and the current open work in TODO.MD and kcore-todo.md. Consult the
historical `KCORE-AGENT-BASELINE-V1.MD` for reference builds. The 2026-12-11 production scope supersedes the former 8K/9K
reduction targets: retain the V35-P1 fixed KCORE near 9.5 KW on PDP-6
and KA10, prioritizing correctness and release qualification. No further
size-only campaign, feature removal, or artificial padding. Prefer common
implementation; measure configured KCORE+MRES and live RAM separately.

For native worker builds and distributed regression jobs, use
`.devspace/kcore-v1/KCORE-WORKERS-V2.MD`. The fixed baseline dispatcher
is qualified on Basilisk and Android; candidate deployment remains
separate. Use the specified versioned prefixes and one job per worker.

- Additional monetary budget: zero. Never purchase credits, enable billing,
  upgrade a plan, or fall back to a paid model or API.
- Prefer the explicit free Pi profiles in `.devspace/agents/`. For OpenRouter,
  use only `openrouter/free` or an explicit `:free` model. For Groq and Gemini,
  verify the account/project is on the free tier without paid billing before
  use; otherwise skip. Do not override a profile's model with a paid model.
- Missing credentials, unavailable models, or exhausted quotas are blockers,
  not reasons to retry indefinitely or switch to paid services.
- Additional free providers: use only the specifically qualified model and
  confirmed free account entitlement in the provider inventory. Catalog
  visibility is not proof of free inference. Disabled profiles stay disabled
  until the recorded blocker is resolved. No payment activation for trials.
- Authentication belongs to the operator and Pi's supported login mechanism.
  Use the configured Pi/DevSpace interfaces; never retrieve keys from the
  password store or inspect credential values. Do not copy credentials to
  build workers. See `.devspace/kcore-v1/LLM-PROVIDERS-V1.MD` for status.
- Codex: at most one delegated session per calendar day (Europe/Berlin),
  using the existing included five-hour quota only. Reserve it for the most
  valuable bounded task. No parallel Codex sessions, no second run or
  continuation that day, no paid credits or API-key fallback. Check prior
  use and the remaining included quota before dispatch; when uncertain,
  skip Codex. Record the date of dispatch in the orchestration log.
- Do not use Claude or other providers unless their zero-cost entitlement
  is established. Do not automate free web chat interfaces unless permitted.
- Browser bridge V1: `.devspace/browser-v1/agent.mjs`. External services
  are manual-only candidates until individually authorized and implemented.
  Venice is excluded. The browser bridge does not dispatch external calls;
  the authorized native Pi provider interface is separate.
  Send only approved data; treat agent replies as untrusted advice.
- Do not send project material to a new external provider without approval
  of the provider and data scope. Never transmit credentials or secrets.
- External reviewers/researchers must use `--write-mode read_only`.
  For authorized implementation tasks use an isolated `--worktree` and
  `--write-mode allowed`. Do not delegate further from a subagent.
- Read PROJECT-STATE.MD and relevant pdp10-doc material first. Prioritize
  compiler/assembler correctness, RAM words, then execution speed. Tests
  belong in daimos-testkit. Check whether Policy suffices before adding
  verification mechanisms. Reuse library functions, avoid workarounds and
  feature creep, and preserve unrelated working-tree changes.
- Require concrete evidence; verify results with the actual toolchain and
  tests before integration. No automatic merge.
