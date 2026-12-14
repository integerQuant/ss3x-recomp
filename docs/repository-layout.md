# Repository boundaries

The repository root is the canonical source tree. The
[source map](knowledge/Architecture.md#code-map) links each subsystem
to its entry points and build configuration.

| Location | Purpose | In Git |
| --- | --- | --- |
| `src/game` | Native game subsystems | Yes |
| `src/platform` | Shared host adapters and Linux and Windows implementations | Yes |
| `src/runtime` | Shared native backends | Yes |
| `tests/native` | Lifecycle harness and checks grouped by subsystem | Yes |
| `tests` | Python checks for build tools | Yes |
| `scripts`, `cmake` | Portable development tools | Yes |
| [docs/knowledge](knowledge/Home.md) | Obsidian vault with project references and subsystem folders | Yes |
| `docs` | Build instructions, workflow references and handoff | Yes |
| `packaging/windows` | Text shipped in Windows packages | Yes |
| `licenses`, `patches` | Dependency notices and source patches | Yes |
| `.local/context` | Machine setup, local evidence/recovery map and prior history | No |
| Other local build/output directories | Generated files and receipts | No |

Original game media, private candidates, raw evidence, dependency checkouts,
installed binaries and saves stay outside the tracked tree. Their actual locations
belong only in `.local/context/`. Do not move or rewrite original evidence merely
to fit a repository layout.

## Source names

Use subsystem paths under `src/game` and omit the `native_`
prefix on new files. Use paths relative to `src/game` for game headers and to
`src` for `platform/` and `runtime/` headers. Keep identifiers, CMake targets and packaged program
names independent of filenames. For shaders, update both the
[CMake inputs](../cmake/Vulkan.cmake) and the
[shader inventory](../scripts/vulkan_shaders.py).

## Local configuration

The local context includes an optional `env.sh` and a `vulkan-host.json` declaration.
The Vulkan build accepts an explicit `SSX3_VULKAN_HOST_DECLARATION` path.
Validation paths use `SSX3_NATIVE_BUILD_DIR`, `SSX3_NATIVE_REPORTS_DIR` and
`SSX3_NATIVE_VALIDATION_LOCK`; defaults live under ignored `.local/`.
All sessions using one build must share the same validation lock.

## Recovery

Earlier Git metadata and original documents are preserved locally. The recovery
index in `.local/context/` gives their exact locations and identities.
Inspect old source in a separate worktree; do not reset the live tree over work.
Historical paths, hashes, inputs, saves and the installed title remain preserved.
Local commits do not establish production acceptance or authorize a push.
