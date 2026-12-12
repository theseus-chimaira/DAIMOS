# Native LLM provider setup V1

2026-12-10: operator initialized Pi authentication on Charybdis via the
supported interactive login procedure. The encrypted password store on
Kerberos is operator-managed; the coordinator never retrieves API keys.
Pi owns authentication and its local credential file. Build workers do
not need provider credentials.

Operator confirmed no payment information, purchased credits or billing
activation for Groq, OpenRouter and Gemini. This is operator confirmation,
not an independent billing-dashboard audit. Stop on quota exhaustion; no
paid fallback or model overrides. Codex daily policy remains unchanged.

All three exact model IDs were returned by `devspace agents models pi`:

| Profile | Model | Minimal Pi inference |
| --- | --- | --- |
| daimos-free-groq-v1 | groq/openai/gpt-oss-120b | PASS |
| daimos-free-review-v1 / daimos-free-research-v1 | openrouter/openrouter/free | PASS |
| daimos-free-gemini-v1 | google/gemini-3.5-flash | PASS |

Test ran in an empty private temporary directory with Pi 0.80.10,
`--offline --no-tools --no-context-files --no-extensions --no-skills
--no-prompt-templates --no-session --model MODEL --print`, a single
constant synthetic prompt and an exact response marker. All three
completed; no DAIMOS source or project instructions were sent. Evidence:
`$HOME/tmp/pi-free-smoke-v1.0ZqcL5` (private logs). No Codex session used.

The named profiles are enabled for selection. This is not authorization
to submit project material. Confirm provider data-handling conditions and
operator-approved data scope before any repository-context delegation.
Native DevSpace dispatch with project context and the distributed worker
workflow have not yet been qualified end-to-end. Use read_only for reviews,
isolated worktrees for approved writing tasks and no automatic merges.

If authentication is lost, the operator runs the installed Pi CLI and
uses `/login` for the relevant provider. Do not access or transfer keys
in coordinator commands, prompts, logs, Git, or worker snapshots.
