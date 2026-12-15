## Current policy: Pi retired (2026-12-14)

All Pi dispatch and external-provider screening discontinued by operator.
Direct primary-assistant work with normal DevSpace tools is the default.
Codex only on an explicit operator request for the current task, subject
to the existing daily included-quota limit, medium-or-higher reasoning
and 1800-second inference deadline. No automatic delegation. All eight
remaining Pi profiles disabled; Codex profile retained with explicit
request requirement. Installed Pi and stored authentication unchanged.
All entries below are historical evidence, not current dispatch authority.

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
| daimos-free-groq | groq/openai/gpt-oss-120b | PASS |
| daimos-free-review / daimos-free-research | openrouter/openrouter/free | PASS |
| daimos-free-gemini | google/gemini-3.5-flash | PASS |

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


## Groq task restriction (2026-12-14)

Operator restricted GPT-OSS-120B to non-programming tasks. In a bounded
DAS pilot with fresh isolated Pi calls, two synthetic tasks were tested
with and without fixed skill excerpts; all four raw answers failed
public DAS. Manual inspection also found nonexistent instructions,
incorrect register numbers, addressing and stack errors. This is a
limited programming pilot, not an assessment of general reasoning.
Retain the profile for approved non-programming research,
summarization and organization only; do not dispatch code generation,
review, debugging, optimization or further programming evaluation.
Free-account and data-scope rules remain unchanged.


## Gemini availability observation (2026-12-14)

The approved programming-skill evaluation could not obtain a response
from google/gemini-3.5-flash. A 55-second bounded task request and a
30-second synthetic marker check both timed out without output.
No explicit HTTP, authentication or quota cause was established.
Treat the profile as temporarily unavailable for this evaluation;
do not infer programming quality or change its billing status.
Do not retry indefinitely. No paid fallback or alternate provider
dispatch was performed. Evidence HOME/tmp/pdp10-asm-ab-gemini.p4Bivm.


## OpenRouter programming screening (2026-12-14)

The configured free router returned no source at medium effort
(stopReason=length, 4096 thinking tokens). In a new off-effort
screening, four raw answers across two synthetic tasks with/without
compact skill excerpts produced zero correct solutions. Three failed
DAS; the assembled answer failed on all three CPU/emulator backends.
The actual routed model is not reported by Pi, so this is not a
controlled same-model programming or skill evaluation. Do not select
the free router for reproducible skill evaluation without identifying
and fixing the underlying free model under the applicable policy.
No general provider-quality conclusion or profile disablement.
NVIDIA and Cloudflare minimal inference history is not sufficient
proof of current free-only account entitlement; no requests sent.
Evidence HOME/tmp/pdp10-asm-ab-openrouter.5QRgxt and
pdp10-asm-openrouter-low.7aGn3K. No paid fallback.


## NVIDIA, Cloudflare and Gemini parallel screening (2026-12-14)

The operator confirmed no payment information for NVIDIA and Cloudflare
and approved bounded synthetic programming evaluation for both and
Gemini. No independent billing audit or paid fallback. Data scope
remains synthetic prompts and approved skill excerpts only.

Extended medium-effort screening with the same frozen DAS task:
- Gemini: four HTTP 503 high-demand errors, no tokens, 145.55 s
  including Pi internal retries. Temporarily unavailable.
- NVIDIA: active thinking stream for 600.22 s, no final source.
  Total timeout. No programming-quality conclusion.
- Cloudflare: completed baseline in 67.05 s, invalid DAS; compact
  skill treatment stopped at 16384 output tokens without source
  after 78.06 s. No correct answer.

The 45-second deadline was too short to judge streaming availability.
The new results indicate excessive reasoning output rather than
connection failure on NVIDIA/Cloudflare. For future bounded tests,
consider low/off effort and enforce the first-token deadline even
after an interim provider error. Do not retry quota or auth errors.
No model change or profile disablement. No successful programming
A/B pair. Evidence HOME/tmp/pdp10-asm-ab-parallel.YsvxOS.


## Cloudflare disabled (2026-12-14)

Operator disabled daimos-free-cloudflare (GPT-OSS-20B) for all tasks.
The low-effort screening returned invalid DAS without skill in 12.44 s
(1662 output tokens); with compact skill excerpts it stopped at 16384
output tokens after 121.47 s, without a complete source answer. Previous
medium-effort screening also failed. No successful programming answer.
Evidence HOME/tmp/pdp10-asm-ab-low.MiFSXR/cloudflare.
The repository-local profile has disabled: true and AGENTS.md also
prohibits direct Pi dispatch. Credentials and account remain unchanged.
Reactivation requires operator approval. Other profiles are unaffected.


## Disabled-provider requalification (2026-12-14)

Operator requested a bounded requalification of Z.AI, ModelScope and
Vercel without reactivating their normal dispatch profiles. Verified
the advertised free GLM-4.7-Flash and Nemotron free routes and the
ModelScope community inference allowance/model listing (not an
independent account or billing audit). Used only the exact existing
model identifiers, with tools and project context disabled and one
synthetic marker request per provider in parallel. No project material,
skill excerpts, test drivers or reference code were sent. No retries
or paid fallback.

- Z.AI glm-4.7-flash: HTTP 429, provider code 1305.
- ModelScope DeepSeek-V4.1-Flash-1017: HTTP 401, authentication failed.
- Vercel nemotron-3.5-lightning-free: HTTP 403, credit-card verification
  required.

All three failed before generating output. No programming-quality
assessment. All three profiles remain disabled pending resolution of
their access blockers and explicit approval for normal use.
Evidence HOME/tmp/pdp10-asm-ab-requalify.DN0DvG.
Free-route references: https://docs.z.ai/guides/overview/pricing,
https://www.modelscope.ai/models/deepseek-ai/DeepSeek-V4.1-Flash-1017,
https://modelscope.ai/posts/434362,
https://vercel.com/changelog/nemotron-3-5-lightning-now-available-on-ai-gateway-for-free.


## Z.AI removed; remaining setup blockers (2026-12-14)

Operator requested complete local removal of Z.AI. Removed its
repository-local DevSpace profile, browser provider entry, custom Pi
models.json provider override and stored Pi API key using the supported
pi auth logout command. No credential values read or disclosed.
AGENTS.md prohibits future Z.AI dispatch without explicit approval.
Historical test records remain evidence. No external account deletion
or remote key revocation was attempted.

ModelScope and Vercel remain configured but disabled pending operator
setup. ModelScope returned HTTP 401 authentication failed; Vercel
returned HTTP 403 requesting credit-card verification. The exact
ModelScope authentication defect is not established, and the Vercel
verification requirement is not proof of a mere local misconfiguration.
No billing activation, credentials changes for other providers or
requalification calls. Other provider entries retained.


## NVIDIA low-effort screening concluded (2026-12-14)

The frozen negative-interval baseline completed in 227.37 seconds
(18321 output tokens), but failed public DAS (unsupported .RADIX,
invalid BPL/MOV and register syntax). The compact skill treatment
reached the 600-second limit with only thinking events, no source text.
No correct solution, no usable A/B optimization score. Medium effort
also timed out. Low effort did not resolve the excessive analysis.
No new provider request, profile disablement or paid fallback.
The evidence does not establish suitability for other tasks.
Evidence HOME/tmp/pdp10-asm-ab-low.MiFSXR/nvidia.


## Minimum reasoning effort (2026-12-14)

Operator prohibits low reasoning everywhere. Minimum medium applies
to all tasks, including direct Pi, DevSpace, Codex, synthetic marker
checks and programming evaluations. Low, minimal and off are prohibited.
Use an explicitly supported medium-or-higher setting or skip dispatch.
Previous low/off evaluations are historical evidence only. Existing
Pi defaultThinkingLevel and Codex model_reasoning_effort are medium.
Use AGENTS.md as the authoritative policy; no new verifier.


## Inference timeout policy (2026-12-14)

Operator sets total inference timeout to 1800 seconds (30 minutes)
per model request. Retain 120-second first-token and 90-second
stream-idle limits; stop on explicit provider errors. Medium or
higher reasoning is mandatory. AGENTS.md is authoritative.
Earlier 45-, 55- and 600-second trials remain historical evidence.
Build, emulator and worker timeouts are unaffected.


## Groq evaluation-only exception (2026-12-14)

Operator explicitly requested adding Groq GPT-OSS-120B to the current
medium-effort synthetic assembly evaluation despite its non-programming
restriction. This is a one-run exception, not authorization for ordinary
programming or additional evaluation requests. Same frozen task pair,
approved compact skill excerpts and isolated sessions as the current
parallel screening. Medium effort; 1800-second total deadline,
120-second first-token and 90-second idle limits. Stop on provider
error. No production source, test drivers, reference solutions,
paid fallback or profile change. Evidence HOME/tmp/pdp10-asm-ab-groq-medium.97Mh9D.


## 1800-second screening completed (2026-12-14)

All requested eligible provider screenings terminated. NVIDIA
completed baseline/treatment in 229.48/428.56 s, both invalid DAS.
Groq completed in 7.74/12.36 s; baseline rejected by DAS, treatment
assembles but violates ASCII contract and fails all three emulator
backends. The evaluation-only Groq exception is exhausted.
Gemini HTTP 503 high demand after 80.09 s; OpenRouter output limit
4096 after 18.91 s. Neither latter treatment dispatched.
No timeout at the extended deadline, no correct answer or usable
matched optimization score. Prior Gemini low-effort diagnostic is
historical and not a medium-effort result. All processes terminated,
no change to profile enablement, no paid fallback.
Evidence HOME/tmp/pdp10-asm-ab-medium.STJYr9 and
HOME/tmp/pdp10-asm-ab-groq-medium.97Mh9D. Detailed test outcomes in
pdp10-testkit/refs/asm-skill-evaluation/README.md.
