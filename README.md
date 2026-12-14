# SSX3 native port

Native x64 reconstruction of the USA Xbox game, using Vulkan exclusively.
The port is incomplete; a reliable complete game session has not been established.

Start with the [knowledge vault](knowledge/Home.md),
[current handoff](docs/next-agent-handoff.md) and [AGENTS](AGENTS.md).
Current implementation responsibility: complete native Replay and its production callers.

See [native installation](knowledge/Native%20installation.md) for the Linux XISO and
private package modes, replacement fonts and loading art, settings and save storage.
The [standalone Windows x64 importer](ports/xbox/native/README.md#standalone-windows-importer)
cross-builds and has been checked under Wine. The [Windows title](knowledge/Windows%20deployment.md)
remains unavailable.

## Development

Pick up work → implement → missing dependency → build it natively → repeat.
Verify only substantial components reviewed as production-ready, then commit.
See the [workflow](docs/active-workflow.md) and
[production checkpoints](knowledge/Development%20plan.md). Track completed/current
work in the [checklist](knowledge/Work%20checklist.md), and foreseeable work in the
[backlog](knowledge/Port%20backlog.md).

## Build reference

Requires C11, CMake, Ninja, Python, SDL2, Vulkan, shader tools, FFmpeg, libpng, OpenSSL
and external miniaudio. Portable requirements and source pins are in
[dependencies.lock.json](ports/xbox/dependencies.lock.json).
No guest-code generation is required.

Machine setup belongs in the ignored `.local/context/` directory. It holds the
local environment, Vulkan SDK declaration, input locations and recovery/evidence
index. Supply your own local configuration when cloning; it is not in Git.
See the [native reference](ports/xbox/native/README.md) for the configuration interface.
Documentation changes do not require a build or game launch.

## Repository

`ports/xbox/native/game` contains game code; `ports/xbox/runtime` contains shared
native backends. `knowledge/` is an Obsidian-compatible vault with ordinary Markdown
links and no required plugins. The optional MkDocs preview uses the same notes.

This is an unverified source checkpoint, not a release. Canonical source is tracked;
private proposals and the preserved installed title have separate integration states.
See [port status](knowledge/Port%20status.md).

Original media, credentials, tooling, builds, saves and raw evidence stay outside Git.
[Repository boundaries](docs/repository-layout.md) and
[attribution](ports/xbox/THIRD_PARTY.md) describe what belongs in the source tree.
