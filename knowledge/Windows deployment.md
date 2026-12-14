# Windows deployment

The target is a native x64 Windows desktop build with the same private USA
media, save formats and Vulkan renderer as [Linux](Native%20installation.md).
Only the source review is complete. No Windows build or run has been qualified.
The [checklist](Work%20checklist.md#windows-deployment) tracks delivery.

## Build and dependencies

Start with a native Windows build using CMake, Ninja and GCC in
[MSYS2 UCRT64](https://www.msys2.org/docs/environments/). This is a proposal.
It keeps the GNU C and assembly dialect in use. Require the
[numeric contracts](Windows%20host%20services.md#arithmetic-and-errors)
before accepting a compiler. Keep Linux builds and dependency paths independent.

- [NativeTitle.cmake](../ports/xbox/cmake/NativeTitle.cmake) currently configures
  the entire title before defining the importer. Separate the importer and shared
  media sources so they need only the C toolchain, threading and OpenSSL Crypto.
  Keep the normal title build as the default. Scope compiler flags, system libraries,
  pkg-config and linker options to the target. Use separate out-of-tree builds.
- Extend the [dependency lock](../ports/xbox/dependencies.lock.json) with reproducible
  Windows inputs, build options and versions. Pin the compiler, threading library,
  SDL2 2.24 or newer, libpng and zlib, OpenSSL, FFmpeg avcodec and avutil with
  [MAD decoding](../ports/xbox/native/game/runtime_mad_ffmpeg.c), audio and Vulkan tools.
  Keep Python, shader compilation and validation on the build host.
- [Vulkan.cmake](../ports/xbox/cmake/Vulkan.cmake) refuses Windows and uses Linux
  include and library paths. Split [shader preparation](../ports/xbox/scripts/vulkan_shaders.py)
  from hardware discovery. Use target headers and loader import library, retain
  Vulkan 1.1 validation and embedded shaders, and leave driver selection to runtime.
  Keep existing Linux audit checks. Cross builds must never invoke a target importer
  as a host tool through `ssx3_package`.
- Adapt [validation](../ports/xbox/scripts/validate_native.py) before the first build.
  Support the importer target and exact executable path including `.exe`, exclusive
  locking, child process cleanup on timeout or interruption, hashes and build-only
  isolation. Replace Linux process groups, inherited descriptors and `fcntl` on Windows.
  Port [resource sampling](../ports/xbox/scripts/native_resources.py) separately
  from Linux procfs and DRM metrics. Report unavailable counters explicitly.

## Acceptance order

1. After reviewing the [media provider](Windows%20host%20services.md#media-and-storage),
   build the importer through the wrapper. Use private copies and fresh destinations.
   Import a genuine XISO, compare bytes with the existing Linux package and verify
   both with `--verify`. Cover Unicode paths, truncation, corruption, write failure,
   concurrent destination creation, refusal to overwrite, cleanup and retry.
2. Complete the other [host services](Windows%20host%20services.md). Port the
   [lifecycle harness](../ports/xbox/native/tests/renderer_process.c), including
   temporary storage, file identity, sysfs physical device checks and thread CPU measurements.
   Review all callers before a combined title and lifecycle build. Use optimized
   Debug, four jobs and audits off. Check affected Linux paths at the same checkpoint.
3. Check direct XISO and package startup with `--check`, portable and user settings,
   artwork and disposable save roots. Exercise numeric, clock, storage, renderer
   and audio lifetimes separately. Offline checks end before the window opens.
4. Once authorized, qualify the installed candidate on real Windows hardware.
   Cover first launch, movies, menus, riding, pause, restart, save and Replay
   round trips, interrupted operations, return, close and relaunch. Compare timing
   and input with Linux. Keep shared gameplay gaps under their existing owners.

## Distribution

The current install copies programs and optional artwork. For a versioned ZIP,
stage both programs separately from the private import target. Include required
non-system DLLs including indirect dependencies, instructions, checksums and
[notices](../ports/xbox/THIRD_PARTY.md). Review the exact FFmpeg configuration,
source obligations and optional signing before distribution. Keep SDKs, GPU drivers,
media, private packages, artwork, keys, saves, logs and debug symbols outside the ZIP.
On a clean standard-user machine without development tools, check prerequisites,
missing dependencies, read-only install locations, relocation, update, rollback
and removal while preserving user files. Record supported Windows and driver versions
from those results. Release still depends on [L1–L3](Port%20backlog.md#release-preparation).
