# Windows host services

These are required changes for [Windows deployment](Windows%20deployment.md).
Keep the existing formats, Linux backends and native ownership contracts.

## Arithmetic and errors

[Title and audio](../ports/xbox/cmake/NativeHost.cmake) link the same
[numeric code](../ports/xbox/native/game/native_renderer_numeric.c),
[game exponential](../ports/xbox/native/game/native_game_exp.c) and
[sound math](../ports/xbox/native/game/native_sound_effect_transcend.c).
The compiler must provide x64 extended arithmetic with a 64-bit significand,
128-bit integers and lock-free publications. Fast math and contraction stay off.
Thread owners initialize and check masked x87 extended precision and SSE
round-to-nearest, with FTZ enabled and DAZ disabled. Game math errors remain
process-owned and independent of host errors.

[Grid and STRM](../ports/xbox/native/game/host_aligned.c) pair 128-byte aligned
storage with the matching release, including partial setup. Windows has
[distinct internal errors](../ports/xbox/native/game/host_errors_windows.h)
for stale state and missing signing keys. Use symbolic errors for
[Replay fallback](Implementation%20gaps.md#tracing-error-95). Check the remaining
assembly callers, pitch rounding, 32-bit long conversions, diagnostics and
64-bit file offsets in the full build. The offline Windows executables reserve
1 MiB for the initial stack. Review stack usage separately for title threads.

## Media and storage

- [Package and disc access](../ports/xbox/native/game/native_package.c) use the
  [shared media leases](../ports/xbox/native/game/startup_file.c).
  [Linux](../ports/xbox/native/game/native_media_linux.c) retains positional reads.
  [Windows](../ports/xbox/native/game/native_media_windows.c) uses Unicode paths,
  read-only overlapped handles and separate completion events. Runtime reads
  check identity before and after transfer. The writer flushes a new sibling file
  and verifies all content before publishing without replacement. Windows retains
  the original handle through rename and discards failed output by handle.
- [Windows entry](../ports/xbox/native/game/host_main_windows.c) converts wide
  arguments to UTF-8 and prepares SDL. The [startup owner](../ports/xbox/native/game/native_startup.c)
  shares discovery, package authentication, tables, audio settings and offline
  checks with the title. Only interactive startup may ask for media or remember
  a path. The [Windows directory owner](../ports/xbox/native/game/host_directory_windows.c)
  uses a cancellable shell dialog, the executable directory for portable data
  and [LocalAppData](https://learn.microsoft.com/en-us/windows/win32/shell/knownfolderid)
  otherwise. It rejects reparse points at opened directory and settings leaves,
  holds an unshared lock and publishes flushed sibling files by handle. Confirmed
  video preferences are rechecked before replacement. Artwork uses the media
  reader. SDL mappings come from the locked user directory. Qualify Explorer,
  the picker, replacement art and controller mappings with the complete title.
- The [file channel](../ports/xbox/native/game/native_file_channel.c) keeps
  mounted views until worker shutdown. A stream reset can join its own request
  inside a priority scope while unrelated work remains queued. The requesting
  owner still cancels and retires that work. Check device shutdown separately.
- Directory handles now pass through title entry, Outer, frontend and
  [save device](../ports/xbox/native/game/native_save_device.c). Replace descriptor-relative
  operations, `statvfs` and procfs URLs in [storage](../ports/xbox/native/game/native_save_storage.c).
  Enforce [Windows component rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file),
  reject reparse escapes and handle case collisions. Preserve Free More Blocks,
  signed and native separation, Replay slots, backups, recovery and durable replacement.
  Distinguish cancellation before publication from failure after replacement.

## Threads and clocks

[Main registration](../ports/xbox/native/game/host_thread.c) happens at program
entry. Graphics, Vulkan, startup and input check that thread. Worker and alarm
bindings retain their separate owner and birth checks.

[Windows time](../ports/xbox/native/game/host_time_windows.c) converts the
[performance counter](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps)
to nanoseconds using integer arithmetic. [Frame pacing](../ports/xbox/native/game/host_frame_clock.c)
and alarms arm [one-shot timers](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer)
for the remaining interval, round up to 100 ns and recheck the deadline after
wake. Early polls leave the receipt untouched. Windows retains a timer on close
failure. [Linux](../ports/xbox/native/game/host_time_linux.c) retains absolute
sleeps and timerfd. Both use the same schedule, missed counts and pause epochs.

[Condition waits](../ports/xbox/native/game/host_condition.c) use absolute
monotonic deadlines. Windows converts to relative winpthreads waits and checks
the counter again on timeout. This covers actors, timers, execution, graphics
and music. Calendar time stays separate. Confirm thread stack reserves, recursive
locks, cancellation during device shutdown, TLS cleanup and audio priority errors
in the complete Windows build.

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
for the engine and device callbacks. Limit the Pulse
patch and its preparation tool to Linux. For Windows,
use WASAPI [buffer submission](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiorenderclient-releasebuffer)
and a [device clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition)
with its frequency. Preserve 48 kHz stereo S16, prefill, commit of accepted frames
only, abort, queue depth, stream origin and discontinuity tracking for the
[engine](../ports/xbox/native/game/native_audio_engine.c). Cover format negotiation,
underruns, endpoint changes, failure, callback drain and reuse. Check music and
movie synchronization through pause, skip and natural completion.
