# Windows host services

These are required changes for [Windows deployment](Windows%20deployment.md).
Keep the existing formats, Linux backends and native ownership contracts.

## Arithmetic and errors

The CMake source lists include 44 production C files using GNU inline assembly
and eight using 128-bit integers. [Game math](../ports/xbox/native/game/native_game_exp.c)
and [sound math](../ports/xbox/native/game/native_sound_effect_transcend.c)
require x64 extended arithmetic with a 64-bit significand. The
[Microsoft C layout](https://learn.microsoft.com/en-us/cpp/c-language/storage-of-basic-types)
uses eight bytes for `long double`. Check x87 precision, rounding, exception flags
and [SSE state](../ports/xbox/native/game/native_renderer_numeric.c) on every thread.
Keep contraction and fast math off. Review C11 atomics, stack sizes, 32-bit `long`,
format strings, file offsets and paired aligned allocation and release in Grid and STRM.
Map native failures at each API boundary. Preserve distinct missing, stale, busy,
cancelled and unsupported results including [Replay fallback](Implementation%20gaps.md#tracing-error-95).

## Media and storage

- [Package and disc access](../ports/xbox/native/game/native_package.c) use the
  [shared media leases](../ports/xbox/native/game/startup_file.c).
  [Linux](../ports/xbox/native/game/native_media_linux.c) retains positional reads.
  [Windows](../ports/xbox/native/game/native_media_windows.c) uses Unicode paths,
  read-only overlapped handles and separate completion events. Runtime reads
  check identity before and after transfer. The writer flushes a new sibling file
  and verifies all content before publishing without replacement. Windows retains
  the original handle through rename and discards failed output by handle.
- Extend Unicode handling to the [title](../ports/xbox/native/game/native_title_main.c).
  Handle SDL main initialization, Explorer launch,
  drive and network roots, long paths and a cancellable native picker. Replace
  XDG and shell dialogs in [host_install](../ports/xbox/native/game/host_install.c).
  Propose [LocalAppData](https://learn.microsoft.com/en-us/windows/win32/shell/knownfolderid)
  for the user root. Preserve portable mode, root locking, remembered paths, locale,
  time zones, art overrides, controller mappings and confirmed video settings.
- Follow the save directory through title entry, Outer, frontend and
  [save device](../ports/xbox/native/game/native_save_device.c). Replace descriptor-relative
  operations, `statvfs` and procfs URLs in [storage](../ports/xbox/native/game/native_save_storage.c).
  Enforce [Windows component rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file),
  reject reparse escapes and handle case collisions. Preserve Free More Blocks,
  signed and native separation, Replay slots, backups, recovery and durable replacement.
  Distinguish cancellation before publication from failure after replacement.

## Threads and clocks

The production lists include 71 C files referencing pthreads. Check winpthreads
against [execution waits](../ports/xbox/native/game/native_execution_manager.c)
and [graphics jobs](../ports/xbox/native/game/host_graphics_jobs.c). Preserve
recursive locks, thread-local cleanup, cancellation, priority errors and joins.
Capture the entry thread once for graphics, startup and input instead
of comparing Linux thread and process IDs. Preserve worker lifetime across ID reuse.
Use a shared [performance counter](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps)
and waitable timers for [frame pacing](../ports/xbox/native/game/host_frame_clock.c).
Replace `timerfd`, `poll`, absolute sleeps and monotonic condition waits across
execution, timers, audio and input. Keep exact deadlines, nonblocking polls,
missed counts, pause rebasing, disarm and retirement. Keep calendar time separate.

## Display and input

Both [frame presentation](../ports/xbox/native/game/host_frame_present.c) and
[Vulkan presentation](../ports/xbox/runtime/gpu_vulkan_present.c) admit only X11
or Wayland. Accept the Windows SDL driver with a genuine SDL Vulkan surface.
[Device admission](../ports/xbox/runtime/gpu_vulkan_core.c) requires
`VK_EXT_surface_maintenance1`, `VK_EXT_swapchain_maintenance1` and its feature bit.
Preserve present fences, acquired image release and explicit refusal on
unsupported drivers. Check DPI, monitor changes,
resize, minimize, fullscreen rollback, focus, suspend and close during presentation.
Verify keyboard, mouse, controller identity, mappings, hotplug and rumble on hardware.

## Audio and movies

The [title host](../ports/xbox/native/game/native_audio_host_miniaudio.c) requires
patched PulseAudio. The [runtime copy](../ports/xbox/runtime/audio/native/native_audio_host_miniaudio.c)
commits during rendering and lacks the title's abort and playback contract. Resolve
the overlapping title objects and [static libraries](../ports/xbox/cmake/NativeAudioHost.cmake)
explicitly, including the engine and numeric implementations. Limit the Pulse
patch and its preparation tool to Linux. For Windows,
use WASAPI [buffer submission](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiorenderclient-releasebuffer)
and a [device clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition)
with its frequency. Preserve 48 kHz stereo S16, prefill, commit of accepted frames
only, abort, queue depth, stream origin and discontinuity tracking for the
[engine](../ports/xbox/native/game/native_audio_engine.c). Cover format negotiation,
underruns, endpoint changes, failure, callback drain and reuse. Check music and
movie synchronization through pause, skip and natural completion.
