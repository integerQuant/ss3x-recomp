# Documentation rules

This vault explains the port, not the history of agent activity.

## Write

- One system or concept per note, with a clear title and purpose.
- State behavior, ownership, dependencies and exact remaining uncertainty.
- Use ordinary language. Name a function or file only when it helps find the code.
- Distinguish private proposal, integrated code, reviewed readiness and verified behavior.
- Put original-code addresses, disassembly, hashes and raw logs in evidence references.
- Link related notes. Keep one maintained home for each fact.
- Keep completed/current tasks in the work checklist and foreseen work in the backlog.
  Preserve stable IDs and scoped historical acceptance; update status with the work.

## Keep it small

Aim for 30–70 lines per system note. Split by responsibility when necessary.
Checklists may be longer; keep each task brief and link its system note for detail.
A handoff describes current work and its next checkpoint, not previous runs.
Replace stale claims. Archive superseded detail; do not append progress diaries.
No checkbox totals, invented percentages, checkpoint-number prose or opaque chains
of addresses and internal shorthand. No generated dashboard or plugin is required.

## Evidence

A useful claim states what the code does, what was actually observed and its limit.
A passing fixture is evidence for that path, not proof of an entire native service.
Keep raw files outside the vault; cite only the relevant receipt or original analysis.
Keep machine names, absolute host paths, local receipt filenames and recovery
locations in ignored `.local/context/`. Portable notes describe the finding and limit.
Do not copy credentials, private keys, game media or large dumps into documentation.

## Maintenance

Update the relevant system note and handoff when the responsibility or evidence
changes. Commit documentation with the implementation it describes, or as a separate
coherent correction. Historical notes never override current owner instructions.
