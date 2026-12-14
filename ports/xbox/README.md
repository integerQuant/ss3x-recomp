# Native Xbox port

This tree contains the USA Xbox game's native x64 reconstruction.
Vulkan is the only rendering/presentation backend.

- `native/game`: game and service owners.
- `native/tests`: existing verification harness.
- `runtime`: shared native Vulkan, audio, numeric and host-service backends.
- `cmake`, `scripts`, `patches`: build and shader/audio preparation.

Use the [source map](../../knowledge/Architecture.md#code-map) to find
implementation entry points. [NativeTitle.cmake](cmake/NativeTitle.cmake)
assembles the executable and service targets. [NativeTitleSources.cmake](cmake/NativeTitleSources.cmake)
orders the [game sources by subsystem](cmake/title).
Read [AGENTS](../../AGENTS.md), the [knowledge vault](../../knowledge/Home.md),
[native reference](native/README.md) and [attribution](THIRD_PARTY.md).
