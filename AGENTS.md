# SSX3 agent instructions

Owner directive: 2026-12-03. Maintain a checklist of completed, current and foreseen
work. Build complete native production responsibilities and their dependencies;
verification follows substantial implementation and readiness review. Read the
handoff for authorization; documentation work does not resume stopped implementation.

Read this file, [handoff](docs/next-agent-handoff.md), [workflow](docs/active-workflow.md)
and [work checklist](docs/knowledge/Work%20checklist.md). The
[development plan](docs/knowledge/Development%20plan.md) defines production checkpoints.
Open only relevant system notes/source afterward. Historical checklists retain
their evidence and original acceptance limits; use the maintained tracker for work.

## Work loop

1. Pick a substantial production responsibility from the handoff and work checklist.
2. Work on the real native implementation.
3. When a dependency is missing, implement that dependency's full native contract.
4. Follow its dependencies recursively, then return to the original responsibility.
5. Review the complete component for production readiness before any testing.
6. Run minimal, planned verification, commit it and update the checklist/system note.

A full dependency includes original initialization, real producers, required
variants and consumers, ownership, failures, cancellation, shutdown and reuse.
Do not narrow its contract to a chosen fixture, asset or observed happy path.
Do not replace production initialization with fixture setters or prepared state.
Unsupported guards stay until their backing is implemented; guarded paths remain
unfinished. A component pass never establishes completion of its parent service.

## Implementation and verification

One Main session owns native Replay, gameplay, connected dependencies, software
input and build/runtime integration. No Second or Third main session is active.
Use the current handoff for authorization; documentation cleanup does not resume
stopped implementation or authorize another game run.
When authorized development resumes, Main may use up to two Terra 6.1 medium
subagents for bounded responsibilities. They are part of Main's session, not
independent main owners. Keep canonical source immutable during qualification;
Main admits staged changes before verification. Preserve prior evidence, original
inputs, installed title and actual saves.

- Use original Xbox evidence and existing native owners before designing behavior.
  Saved analysis first; targeted REA or authenticated mapped bytes when necessary.
- Work through the whole connected responsibility before verification. No early
  test, fixture, startup, per-helper build, repeated prefix run or diagnostic run
  to discover the next missing implementation. Review incomplete code statically.
- At a production-ready checkpoint, record what is implemented, the real entry
  path, all dependencies, remaining uncertainty and the minimal verification plan.
  If the component is still incomplete, keep implementing it.
- After a failed verification, repair the connected cause and review the complete
  affected component before another run. Do not create assertion-by-assertion loops.
- Reuse relevant saved evidence. Do not rerun unchanged behavior or generate new
  tests, reports or frameworks as a substitute for implementation.
- Use the existing optimized Debug build, parallel 4, with runtime audits off.
  Enable audits only for an explicit owner request or an identified checker defect.
- Serialize canonical integration/build/runtime with the shared lock selected by
  local configuration; use the existing validation wrapper when
  the checkpoint is ready. Preserve the installed title until a replacement is
  intentionally validated. Build/run only after the active readiness checkpoint.
- One owner per responsibility. Default to solo work. Delegate only independent
  responsibilities; no duplicate investigations or delegation trees. Isolation is
  temporary staging; integrate coherent implementation promptly into production.
  Main composes shared interfaces before canonical verification.

## Native fidelity

Reconstruct the USA Xbox game with native x64 calls, pointers, ownership and typed
services. Preserve gameplay, control flow, arithmetic widths/order/rounding,
thread synchronization, randomness, saves and original movie/audio timing.

No emulated Xbox registers/stack/dispatch, runtime address arena, pointer facade,
SDK execution facade or compatibility-only history in the finished port. Decode
packed data at I/O boundaries. Keep real API failures and CPU/GPU synchronization.
Use one native FP policy per thread, without result-changing fast math or FMA.
Vulkan is the only rendering/presentation backend. No frame generation, altered
clocks or artificial GPU completion. Native correctness precedes 144 Hz work.

Never fabricate events, inputs, progress, scores, payloads, frames or completion
to reach a path. Keep component-only test inputs clearly separated from game
behavior. Unknown original state must be investigated, not filled with guesses.

The owner authorizes all bug fixes when documented and reversible (2026-12-03).
Record original behavior, the defect, resulting behavior and evidence in
[known behavior](docs/knowledge/Known%20behavior.md), with raw evidence in local context.
Keep fixes reviewable and reversible in Git; preserve original inputs and recovery
archives. Gameplay-affecting corrections are included in this authorization.
Unknown state must still be investigated rather than replaced with guesses.
The prior constructed audio-fixture exception applies only to its named audio
cases, not permission to substitute fixture state for production dependencies.

## Repository and Git

The repository root is the sole canonical source tree. Use the local environment
when present. Keep machine setup, paths and the recovery/evidence index in ignored
`.local/context/`. Keep original media read-only; private candidates and raw
evidence stay outside Git at the locations recorded in local context.
Tools, SDKs, builds, installed title and actual saves also stay outside Git.
No PS2 work, other projects, global tool/configuration changes or permanent deletion.

Commit after significant milestones with substantial, coherent scope. Keep connected
implementation and its documentation together until that milestone; do not create
per-helper, small-fix or routine WIP commits. Preserve the recovery archive and
keep unrelated work separate. Do not run preemptive tests merely to make a commit. Inspect exact staged
paths and diffs; do not sweep other owners' edits into a commit. An unverified
baseline must be labeled unverified. A commit does not mean production acceptance.
Never commit game media, credentials, private keys, saves, generated output or logs.
GitHub authentication, remote selection and publishing are separate from local
tracking. The owner authorizes remote pushes for port work in this session.

## Knowledge and communication

The [knowledge vault](docs/knowledge/Home.md) is the maintained port reference.
Use plain language, system names and code links. Describe behavior and ownership.
Keep raw addresses, hashes and disassembly in evidence references, not narrative.
No chronological run diaries, checkpoint-ID prose, duplicated status or percentages
based on checkboxes. Each fact has one home. Keep notes short and link them.
Maintain the work checklist and future backlog as responsibilities change. Record
partial integration honestly, add discovered dependencies and preserve historical
component acceptance. Stable checklist IDs are navigation, not completion evidence.
Machine names, absolute host paths and local receipt filenames belong in ignored
`.local/context/`, never maintained portable documentation or dependency pins.
Update the handoff with the current responsibility, exact open issue and next
production checkpoint. Do not reproduce the investigation history there.
No comments or docstrings added to code. Do not do unrelated refactors or formatting.
Report implementation honestly: private, integrated, reviewed, verified are distinct.
