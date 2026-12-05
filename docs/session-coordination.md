# Session ownership

One Main session owns the port: source, native dependencies, documentation,
integration, verification, software input and publishing. There are no parallel
Second or Third main sessions and no separate runtime-frontier owner.

[Current handoff](next-agent-handoff.md) records authorization and next work.
[Work checklist](../knowledge/Work%20checklist.md) records scope and acceptance.
[Workflow](active-workflow.md) governs implementation and verification.

Main may use bounded subagents under [AGENTS](../AGENTS.md) when development is
authorized. They report to Main; Main admits changes and owns the shared build/run
slot. Past worker assignments are historical evidence, not current work claims.
Documentation maintenance does not resume stopped development or game runs.
