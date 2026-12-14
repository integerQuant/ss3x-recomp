# SSX3 port knowledge

Native x64 reconstruction of the USA Xbox game, with Vulkan rendering.
The port is incomplete. The current handoff defines work authorization.

## Understand the port

- [Port status](Port%20status.md): what exists and what remains unproven.
- [Implementation gaps](Implementation%20gaps.md): bounded missing-function searches and confirmed remaining contracts.
- [Gameplay status](Gameplay%20status.md): current normal-entry evidence, failures and development entry points.
- [Gameplay frames](Gameplay%20frames.md): frame ownership, source repairs and open dependencies.
- [Gameplay speech](Gameplay%20speech.md): course announcements, reset ownership and interrupted updates.
- [Architecture](Architecture.md): runtime responsibilities and ownership.
- [Runtime and startup](Runtime%20and%20startup.md): native services and initialization.
- [Windows deployment](Windows%20deployment.md) covers the x64 preview, host services and remaining qualification.
- [Controller input](Controller%20input.md): device capability, feedback and disconnect/reuse.
- [Rider loading](Rider%20loading.md): loading/reset ownership and Mission dependencies.
- [Riders and world](Riders%20and%20world.md): motion, contacts and course changes.
- [Graphics presentation](Graphics%20presentation.md): Source/MAIN presentation ownership and the current runtime stop.
- [Terrain rendering](Terrain%20rendering.md): patch publication, queued readers and streaming retirement.
- [Replay](Replay.md): recording, restoration, statistics and reset; [native contract](Replay%20contract.md).
- [HUD and frontend](HUD%20and%20frontend.md): real navigation, display and results.
- [UI lifetime](UI%20lifetime.md): allocation retirement and teardown; [Replay UI](Replay%20UI.md).
- [Known behavior](Known%20behavior.md): preservation decisions and corrections.

## Work on it

- [Component history](Component%20history.md): previously accepted native scopes and limits.
- [Work checklist](Work%20checklist.md): completed work, next responsibility and open checkpoints.
- [Port backlog](Port%20backlog.md): foreseen engine, content, qualification and release work.
- [Development plan](Development%20plan.md): where to resume and production checkpoints.
- [Evidence](Evidence.md): source references, useful receipts and historical limits.
- [Documentation rules](Documentation%20rules.md): how this vault stays useful.
- [Current handoff](../docs/next-agent-handoff.md) and [workflow](../docs/active-workflow.md).

Open this directory as an Obsidian vault. Notes use portable Markdown links;
no plugin, generated dashboard or documentation server is needed.
