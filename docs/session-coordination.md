# Session ownership

Main owns shared source, Replay, gameplay, integration and Linux verification.
The Windows machine agent owns Windows implementation and qualification.
Record changes to shared interfaces in the [handoff](next-agent-handoff.md)
so both machines can work from the same contract.

[Current handoff](next-agent-handoff.md) records authorization and next work.
[Work checklist](../knowledge/Work%20checklist.md) records scope and acceptance.
[Workflow](active-workflow.md) governs implementation and verification.

Main may use bounded subagents under [AGENTS](../AGENTS.md) when development is
authorized. They report to Main; Main admits changes and owns the shared build/run
slot. Past worker assignments are historical evidence, not current work claims.
Documentation maintenance does not resume stopped development or game runs.
