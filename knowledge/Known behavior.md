# Known behavior and corrections

Preserve original gameplay, including quirks, unless the owner explicitly approves
an exception. Proven non-gameplay defects may be corrected with downstream review.
Unknown behavior keeps its applicable guard until backed by original evidence.

## Preserve or investigate

| Behavior | Decision |
| --- | --- |
| Script function-map keys ignore function index | Preserve original key equality/hash behavior |
| Missing course timing produces unsigned/wrapped timeout behavior | Preserve; use the correct authored event/course in production |
| Competition penalty lookup exceeds its five entries | Preserve backed reads; retain the guard beyond real backing |
| AI missing-jump-marker output is unwritten | Retain explicit unsupported behavior; do not invent a value |
| Stream monitor speech names overwrite adjacent fields | Preserve meaningful original effects within established native bounds |
| Negative Replay path index forms a before-table pointer | Keep unsupported/unresolved behavior guarded; do not create a native invalid pointer |
| Original landing normalization can receive zero velocity | Preserve arithmetic; fix missing native production causes, not physics by guess |

## Authorized corrections

- Initialize Replay checkpoint masks at construction/reset; explicitly approved.
- Correct the Sky queue reuse aliases and mission-list link corruption; explicitly
  approved, including their affected streaming/mission behavior.
- Normalize proven-unused serialized allocator lanes without changing meaningful
  Script identity, fields or saved-data consumers.
- Correct proven non-gameplay ownership, cleanup, audio/UI and memory-safety defects.

Existing native corrections also cover Sound resume/retirement, first-error
preservation, aliased Player fields, Replay query/Script loan retirement and typed
controller ownership. Each remains qualified only by its recorded evidence.

This is a behavior/policy summary, not a complete bug inventory or completion list.
The full original analysis is preserved in the recovery archive and baseline Git
commit. [Evidence](Evidence.md) links the detailed records. Do not reinterpret an
old component-closure exception as permission to omit a production dependency.
