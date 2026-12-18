# SSX3 port knowledge

Native x64 reconstruction of the USA Xbox game, with Vulkan rendering.
The port is incomplete. The current handoff defines work authorization.

## Understand the port

- [Port status](Port%20status.md): what exists and what remains unproven.
- [Implementation gaps](Implementation%20gaps.md): bounded missing-function searches and confirmed remaining contracts.
- [Gameplay status](gameplay/Gameplay%20status.md): current normal-entry evidence, failures and development entry points.
- [Gameplay frames](gameplay/Gameplay%20frames.md): frame ownership, source repairs and open dependencies.
- [Gameplay speech](gameplay/Gameplay%20speech.md): course announcements, reset ownership and interrupted updates.
- [Architecture](Architecture.md): runtime responsibilities and ownership.
- [Runtime and startup](host/Runtime%20and%20startup.md): native services and initialization.
- [Xbox dependencies and performance](host/Xbox%20dependencies%20and%20performance.md) separates compatibility requirements from avoidable work.
- [Windows deployment](host/Windows%20deployment.md) covers the x64 preview, host services and remaining qualification.
- [Controller input](input/Controller%20input.md): device capability, feedback and disconnect/reuse.
- [Rider loading](gameplay/Rider%20loading.md): loading/reset ownership and Mission dependencies.
- [Riders and world](gameplay/Riders%20and%20world.md): motion, contacts and course changes.
- [Graphics presentation](presentation/Graphics%20presentation.md): Source/MAIN presentation ownership and the current runtime stop.
- [Terrain rendering](presentation/Terrain%20rendering.md): patch publication, queued readers and streaming retirement.
- [Replay](replay/Replay.md): recording, restoration, statistics and reset; [native contract](replay/Replay%20contract.md).
- [HUD and frontend](presentation/HUD%20and%20frontend.md): real navigation, display and results.
- [UI lifetime](presentation/UI%20lifetime.md): allocation retirement and teardown; [Replay UI](replay/Replay%20UI.md).
- [Known behavior](Known%20behavior.md): preservation decisions and corrections.

## Work on it

- [Component history](Component%20history.md): previously accepted native scopes and limits.
- [Work checklist](Work%20checklist.md): completed work, next responsibility and open checkpoints.
- [Port backlog](Port%20backlog.md): foreseen engine, content, qualification and release work.
- [Development plan](Development%20plan.md): where to resume and production checkpoints.
- [Evidence](Evidence.md): source references, useful receipts and historical limits.
- [Documentation rules](Documentation%20rules.md): how this vault stays useful.
- [Current handoff](../next-agent-handoff.md) and [workflow](../active-workflow.md).

Open this directory as an Obsidian vault. The top level keeps the source map,
project plans and evidence index. Browse the host, input, gameplay, Replay,
presentation and behavior folders for system notes. Notes use portable Markdown links;
no plugin, generated dashboard or documentation server is needed.
