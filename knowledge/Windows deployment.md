# Windows deployment

The target is a native x64 Windows desktop build with the same private USA
media, save formats and Vulkan renderer as [Linux](Native%20installation.md).
The full Windows title cross-links. The [private ZIP](#distribution) has passed
offline checks under Wine. Native hardware qualification is open. The
[checklist](Work%20checklist.md#windows-deployment) tracks delivery.

## Build and dependencies

[Importer configuration](../ports/xbox/cmake/NativeImport.cmake) separates media
and cryptography from the normal Linux title build. The
[Windows cross build](../ports/xbox/native/README.md#standalone-windows-importer)
uses Clang and LLD with the [MSYS2 UCRT64](https://www.msys2.org/docs/environments/)
headers and runtime. Only Windows system and UCRT libraries appeared in the PE
import tables for the importer and CPU check.

The [host check](../ports/xbox/native/README.md#standalone-host-services)
links the production [CPU and scheduler libraries](../ports/xbox/cmake/NativeHost.cmake).
Linux and Windows under Wine matched the sound filter results on main and worker
threads. Both passed rounding, exception flags, aligned pool reuse, counter
leases, frame waits, alarm cancellation and retirement, graphics queue timeout,
fixed clocks, timer exhaustion and execution shutdown and reopen. Both Linux
programs linked.

The [offline checker and file component](../ports/xbox/native/README.md#offline-installation-check)
share the [startup library](../ports/xbox/cmake/NativeStartup.cmake) with Linux.
Both cross-built programs import SDL2 alongside system libraries. The pinned
SDL2 DLL imports system libraries. Linux and Wine verified a private disc and
package, stock fonts, a Unicode install directory, portable restart, remembered
media, settings replacement, lock contention and rejection of duplicate keys.
Two real workers, a short read, BIGF mount, scoped STRM reset and process shutdown
passed on both platforms. The picker, physical devices and Windows storage
durability remain unqualified.

The [storage check](../ports/xbox/native/tests/test_storage.c) passed on Linux
and Wine with disposable roots. It created profiles and Replay slots through
the real preview loader, transferred multi-block payloads, rejected corruption,
cancelled a staged write and reopened both roots. A blocked fifth backup
preserved the current payload. Independent inspection verified both archived
payloads, checksums, metadata and previews. The signed path used a temporary
key. Native NTFS interruption, actual capacity exhaustion and the in-game
save interface still require qualification.

The [Windows display build](../ports/xbox/native/README.md#standalone-display-and-input)
compiles the standard title entry and links the shared graphics and input
services into a [component check](../ports/xbox/native/tests/test_display.c).
The executable imports SDL2 and the system Vulkan loader. Linux and Wine
passed offline calendar, display configuration, driver selection and controller
enumeration and teardown checks. Neither environment had a controller.
Window creation, real input and GPU work remain open. The separate legacy
multi-file entry stays on Linux.

[Vulkan preparation](../ports/xbox/cmake/Vulkan.cmake) uses build-host Python,
`glslc` and `spirv-val` with target headers and a loader import library.
All 69 retained Vulkan 1.1 modules matched Linux byte for byte. The Linux
hardware audit remains separate. The [dependency lock](../ports/xbox/dependencies.lock.json)
pins the UCRT64 Vulkan inputs. Keep the cross-built importer out of host
package generation.

- [Validation](../ports/xbox/scripts/validate_native.py) hashes the executable
  selected by CMake. [Windows stages](../ports/xbox/scripts/windows_validation.py)
  use a byte-range lock and a job object for child cleanup. Windows Python under
  Wine verified the hash, successful and rejected runs and timeout. Port
  [resource sampling](../ports/xbox/scripts/native_resources.py) separately.
  Windows counters are explicitly unavailable.

## Movie decoding

The [Windows movie build](../ports/xbox/native/README.md#standalone-movie-decoding)
uses a pinned FFmpeg source archive with the EA MAD decoder. The
[movie library](../ports/xbox/cmake/NativeMovie.cmake) connects
the title's packet decoder to the mounted stream and two frame buffers.
The [offline check](../ports/xbox/native/tests/test_movie_decode.c) read
EABIG and THX from a private disc on Linux and a package under Wine. The
digests of all YUV planes and visible RGBA rows matched for both movies
across 75 and 332 frames respectively. Both reached end of stream and
released their packets, codec, files and buffers. The check excludes audio,
display and playback timing.

## Audio output

The [audio check](../ports/xbox/native/tests/test_audio_device.c) constructs
the sound device through the normal process, settings, file and clock owners.
It runs the graph and periodic game audio thread with the initialized output
ring. [WASAPI](Windows%20host%20services.md#audio-and-movies) under Wine and
PulseAudio on Linux both advanced accepted frames, stream read position and
device time with a valid ring cursor, then shut down through the exit callbacks
and repeated. Linux denied real-time priority and continued on the normal
schedule. This covers the live endpoint with a cleared ring. Audible playback,
device changes, underruns, sleep and music and movie timing need hardware checks.

## Acceptance order

1. The [media provider](Windows%20host%20services.md#media-and-storage) produced
   byte-identical packages under Wine and Linux from a private USA image. Both
   verified the other platform's package. Wine covered a long Unicode path,
   truncation, corruption, existing and competing destinations, missing directory,
   staging cleanup and retry. Linux also covered a short write. Confirm native
   Windows build and filesystem behavior under W2a.
2. Port the [lifecycle harness](../ports/xbox/native/tests/renderer_process.c)
   and [resource sampling](../ports/xbox/scripts/native_resources.py), including
   temporary storage, file identity, physical device checks and thread CPU time.
   Review all callers before a combined title and lifecycle build. Use optimized
   Debug, four jobs and audits off. Check affected Linux paths at the same checkpoint.
3. On native Windows, check disc and package startup with the offline checker,
   both settings locations, artwork and disposable save roots. Exercise numeric,
   clock, storage, renderer and audio lifetimes separately.
4. Once authorized, qualify the installed candidate on real Windows hardware.
   Cover first launch, movies, menus, riding, pause, restart, save and Replay
   round trips, interrupted operations, return, close and relaunch. Compare timing
   and input with Linux. Keep shared gameplay gaps under their existing owners.

## Distribution

The [private x64 preview](../ports/xbox/native/README.md#windows-title-and-private-zip)
contains the stripped optimized Debug title, importer, checker, SDL2, shared
avcodec and avutil, checksums, [instructions](../ports/xbox/native/windows-README.txt),
[notices](../ports/xbox/THIRD_PARTY.md) and matching FFmpeg source, configuration
and build recipe. The [packager](../ports/xbox/scripts/windows_package.py)
checks PE imports including those of the DLLs. The driver supplies Vulkan.
The ZIP excludes private media, artwork, keys, saves and development tools.
Extracted file digests matched. From a Unicode path under Wine, the packaged
checker verified the USA disc with user settings and the package in portable
mode. The packaged importer verified that package. The title was never launched.

Review linked dependencies, source obligations and signing before distribution.
On a clean standard-user machine without development tools, check prerequisites,
missing dependencies, read-only install locations, relocation, update, rollback
and removal while preserving user files. Record supported Windows and driver versions
from those results. Release still depends on [L1–L3](Port%20backlog.md#release-preparation).
