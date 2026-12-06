# Production development workflow

Owner directive: 2026-12-03. Maintain checklists for completed and upcoming work.
Implement full native dependencies; verification follows production readiness.
A documentation/planning task does not resume stopped port implementation.

One Main session owns implementation, dependency work, integration, verification
and publishing. There are no parallel main sessions. Bounded subagents, when used
under [AGENTS](../AGENTS.md), report to Main and own no independent runtime slot.

## The loop

Pick up work → implement → missing dependency → build that dependency natively →
repeat → review production readiness → minimal verification → commit.

Start from the [handoff](next-agent-handoff.md) and
[work checklist](../knowledge/Work%20checklist.md) and
[development plan](../knowledge/Development%20plan.md). Choose a complete production
responsibility and record its dependencies. Use the
[backlog](../knowledge/Port%20backlog.md) for foreseen work outside the active checkpoint.

## Before implementation

Define the original responsibility and its native owner. Identify entry points,
initialization, data producers, all required variants, consumers and shutdown.
Trace dependencies into the actual game path. Use existing code and original
analysis to resolve uncertainty. Keep one owner for each responsibility.
Add missing dependencies to the tracker and implement them through their full
native contracts. Update partial/blocked status without marking the parent done.

## While implementing

Build missing services as real native services with their complete contracts.
Connect their production initialization and every required caller. Include failures,
cancellation and reuse. Keep unsupported behavior visibly unfinished.

Document bug fixes and preserve their reversibility in Git; the owner authorizes
these fixes, including gameplay changes. Investigate unknown behavior before fixing.

Do not add fixture-only state to compensate for missing production code. Do not
run incomplete components to find the next missing join. Do not repeatedly build
helpers or rerun title/fixture prefixes. Use static review and original evidence.

## Production checkpoint

The component is ready to verify only when:

- Its original contract, native ownership and required variants are implemented.
- Production startup and real producers reach its consumers.
- Errors, partial work, shutdown and reuse are implemented and reviewed.
- Changed interfaces and all callers have been reviewed together.
- Remaining uncertainty and a small verification plan are written down.

Then build once and run the smallest meaningful integrated check. A source-only
review is not runtime evidence; a component pass is not parent completion. A failed
run sends the connected cause back through implementation and review, not an
incremental test loop. Reuse unchanged evidence.
Check off the named deliverable only after its implementation/review and appropriate
verification are complete. Existing scoped component evidence keeps its limits.

When ready, use `ports/xbox/scripts/validate_native.py` to serialize integration,
build and execution and retain the actual binary hash. Production compilation uses
`--target ssx3_native_title --build-only`; it hashes the resulting title and runs
no preparation or execution command. The default target remains the lifecycle
executable. Use optimized Debug, parallel 4 and audits off. Do not configure,
install or launch routinely.

## Visual evidence and context use

Defer image viewing until a major implemented component is ready for visual
qualification, or the owner explicitly requests it. Routine launch/status checks
use process/window state and logs without opening screenshots. Reuse existing
captures and inspect only the relevant image or region at a major checkpoint.
Between checkpoints, use bounded source/log excerpts and focused tool results.
Avoid repeated full-document reads, complete PR diffs and raw analysis dumps.
Give any authorized subagent a bounded handoff; share only the context it needs.

## Current integration boundary

The owner has requested consolidation of all current implementation into production.
The current source batch has been integrated, including its concrete missing joins.
Isolated edits are temporary staging; integrate coherent source promptly.
Do not wait for whole-port completion. Review the connected batch, then perform the
combined build and substantial runtime checkpoint. Integration alone is unverified.

## Local Git

Inspect the working tree before starting. Commit after significant milestones,
covering a substantial coherent responsibility, its native dependencies and concise
knowledge updates. Accumulate connected work until that milestone; no per-helper,
small-fix or routine WIP commits. Do not test early merely to make a commit.
Stage reviewed paths or hunks. Preserve other owners' changes. Record the real
verification performed and any limits. Never describe a baseline or unfinished
component as production-ready. Keep credentials, assets, builds, saves and logs out.

Use a branch or isolated worktree for independent work. Shared integration and
runtime still have one owner and one validation lock. Store host-specific settings
and evidence/recovery locations in ignored `.local/context/`. Push only when the
owner authorizes publishing. The owner has authorized remote pushes for port work
in this session.

## Documentation

Use the [vault rules](../knowledge/Documentation%20rules.md). Replace stale status
instead of appending history. Keep raw evidence outside the maintained narrative.
Documentation cleanup needs only static content/link review, not a port build.
