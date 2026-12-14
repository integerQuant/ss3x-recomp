# SSX3 native port

Native x64 reconstruction of the USA Xbox game, using Vulkan exclusively.
The port is incomplete. A full game session remains unverified.

## Getting started

- [Native installation](knowledge/Native%20installation.md) covers private USA
  disc images, packages, replacement art, settings and saves.
- [Windows x64](knowledge/Windows%20deployment.md) is a development preview.
  The title and lifecycle harness cross-build. Offline checks passed under Wine.
  Native Windows hardware qualification remains open.
- [Build instructions](ports/xbox/native/README.md) cover Linux, Windows cross
  builds, packaging and offline diagnostics.
- [Source map](knowledge/Architecture.md#code-map) links the main systems to
  their entry points. The [knowledge vault](knowledge/Home.md) contains
  subsystem notes and the [port status](knowledge/Port%20status.md).

Supply your own USA game media. The repository contains source and documentation.

## Development

Read [AGENTS](AGENTS.md) and the [current handoff](docs/next-agent-handoff.md)
before changing the port. Review complete production dependencies before
verification. See the [workflow](docs/active-workflow.md) and
[production checkpoints](knowledge/Development%20plan.md). Track completed/current
work in the [checklist](knowledge/Work%20checklist.md), and foreseeable work in the
[backlog](knowledge/Port%20backlog.md).

## Build reference

Requires C11, CMake, Ninja, Python, SDL2, Vulkan, shader tools, FFmpeg, libpng, OpenSSL
and platform audio support. Linux uses patched miniaudio with PulseAudio.
Windows uses WASAPI. Portable requirements and source pins are in
[dependencies.lock.json](ports/xbox/dependencies.lock.json).
No guest-code generation is required.

Machine setup belongs in the ignored `.local/context/` directory. It holds the
local environment, Vulkan SDK declaration, input locations and recovery/evidence
index. Supply your own local configuration when cloning.
See the [native reference](ports/xbox/native/README.md) for the configuration interface.
Documentation changes do not require a build or game launch.

## Repository

`ports/xbox/native/game` contains game code. `ports/xbox/runtime` contains shared
native backends. `knowledge/` is an Obsidian-compatible vault with ordinary Markdown
links and no required plugins. The optional MkDocs preview uses the same notes.

Original media, credentials, tooling, builds, saves and raw evidence stay outside Git.
[Repository boundaries](docs/repository-layout.md) and
[attribution](ports/xbox/THIRD_PARTY.md) describe what belongs in the source tree.
