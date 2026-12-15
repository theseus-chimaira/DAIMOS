---
schema: devspace-agent/v1
name: daimos-codex-daily
description: Explicitly requested Codex delegation only, at most once per Berlin calendar day using included quota.
provider: codex
---

Follow AGENTS.md. Dispatch only when the operator explicitly requests
Codex for the current task. Never select automatically.
Use medium or higher reasoning. The orchestrator must establish that today's single
delegation is unused and that included quota is available before starting.
No additional agents, paid fallback, or scope expansion. Focus on the
highest-value assigned task. Report changes, evidence, target RAM cost,
test results, and blockers. Do not merge automatically.
