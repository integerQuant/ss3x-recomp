# Windows host services

These are required changes for [Windows deployment](Windows%20deployment.md).
Keep the existing formats, Linux backends and native ownership contracts.

## Arithmetic and errors

[Title and audio](../ports/xbox/cmake/NativeHost.cmake) link the same
[numeric code](../ports/xbox/native/game/services/renderer_numeric.c),
[game exponential](../ports/xbox/native/game/services/game_exp.c) and
[sound math](../ports/xbox/native/game/services/sound_effect_transcend.c).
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
1 MiB for the initial stack. The
[full title](../ports/xbox/cmake/NativeTitle.cmake) reserves 8 MiB. Compiler
reports cover individual functions. Check complete call chains and actual
worker stack limits on Windows.

## Media and storage

- [Package and disc access](../ports/xbox/native/game/media/package.c) use the
  [shared media leases](../ports/xbox/native/game/startup_file.c).
  [Linux](../ports/xbox/native/game/media/media_linux.c) retains positional reads.
  [Windows](../ports/xbox/native/game/media/media_windows.c) uses Unicode paths,
  read-only overlapped handles and separate completion events. Runtime reads
  check identity before and after transfer. The writer flushes a new sibling file
  and verifies all content before publishing without replacement. Windows retains
  the original handle through rename and discards failed output by handle.
- [Windows entry](../ports/xbox/native/game/host_main_windows.c) converts wide
  arguments to UTF-8 and prepares SDL. The [startup owner](../ports/xbox/native/game/services/startup.c)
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
- The [file channel](../ports/xbox/native/game/services/file_channel.c) keeps
  mounted views until worker shutdown. A stream reset can join its own request
  inside a priority scope while unrelated work remains queued. The requesting
  owner still cancels and retires that work. Check device shutdown separately.

## Save and Replay storage

The [save device](../ports/xbox/native/game/services/save_device.c) duplicates the
startup directory handle. Local profiles and Replay have separate roots. The
signed device has its own root and key requirement. A child retains its parent
until close. The [creation owner](../ports/xbox/native/game/services/save_creation.c)
loads the original preview asynchronously before the worker writes it.

[Windows storage](../ports/xbox/native/game/services/save_storage_windows.c)
checks component spelling and rejects reserved names, reparse points and
multiply linked files before writes. It returns UTC file times and uses the
[caller's available bytes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw)
for the shared block calculation. Free More Blocks builds a percent-encoded
URL for the selected root. Opening Explorer remains unqualified.

The worker checks cancellation under its mutex before admitting publication.
[Shared publication](../ports/xbox/native/game/services/save_publication.c)
flushes the staged file, copies the existing payload once, rotates backups
and replaces the live file last. A failed rotation can change backup history
while leaving the live file intact. The result records whether replacement
occurred even if a later close or directory sync fails. Windows uses
[handle-based rename](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_rename_info)
and discards unpublished files by handle. [Linux](../ports/xbox/native/game/services/save_storage.c)
syncs the parent after rename. Local deletion archives a slot under
`.recovery` without overwriting an earlier archive. Signed storage retains
its direct writes and removal semantics.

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

## Calendar time

The standard [title entry](../ports/xbox/native/game/services/title_main.c)
uses the host timezone. The [calendar](../ports/xbox/native/game/services/system_timezone.c)
takes the date and millisecond fields for the startup random seed from one
wall clock sample. On Windows it converts both that sample and UTC file
timestamps with the [dynamic local timezone](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex).
Linux keeps localtime conversion and the existing settings-based path.
Check daylight saving transitions and the displayed save dates on Windows.

## Display and input

The [Windows entry](../ports/xbox/native/game/host_main_windows.c) requests
[per-monitor DPI awareness](https://wiki.libsdl.org/SDL2/SDL_HINT_WINDOWS_DPI_AWARENESS)
before SDL initialization and keeps pixel coordinates. The
[frame owner](../ports/xbox/native/game/host_frame_present.c) and
[Vulkan presenter](../ports/xbox/runtime/gpu_vulkan_present.c) share the
[driver check](../ports/xbox/native/game/host_video_driver.h). Windows accepts
SDL's windows driver and Linux accepts X11 or Wayland. Both require a real
SDL Vulkan surface. [Device admission](../ports/xbox/runtime/gpu_vulkan_core.c)
requires `VK_EXT_surface_maintenance1`, `VK_EXT_swapchain_maintenance1` and
its feature bit for present fences and acquired image release.

On hardware, check driver refusal, DPI, monitor changes, resize, minimize,
fullscreen rollback, focus, suspend and close during presentation. Verify
keyboard, mouse, controller identity, mappings, hotplug and rumble.
The [lifecycle harness](Windows%20deployment.md#lifecycle-harness) resolves
the SDL interface through Configuration Manager and walks the
[device parents](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_parent).
It rejects SDL virtual devices and software or root-enumerated chains before
accepting USB or Bluetooth transport under a PCI controller. Check path
availability for each SDL input driver on hardware.

## Audio and movies

The [audio libraries](../ports/xbox/cmake/NativeAudioHost.cmake) build the
title's engine, graph, device callbacks and effect converter once. The
[Linux host](../ports/xbox/native/game/audio/audio_host_miniaudio.c) requires
patched PulseAudio. Keep that patch and its preparation tool on Linux.
The shared engine and graph use pthread locks on both platforms.

The [Windows worker](../ports/xbox/native/game/audio/audio_host_wasapi.c)
owns COM, the shared render client and its event. It prefills 48 kHz stereo
S16 blocks and lets Windows convert to the endpoint format. A successful
[buffer release](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiorenderclient-releasebuffer)
advances accepted frames and commits the rendered prefix. A failed write
aborts the reservation and faults the host. The
[device clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition)
and frequency give playback time. Padding and written frames give the stream
read position independently. Empty queues, stop and device loss invalidate
the previous origin.

[Endpoint notifications](https://learn.microsoft.com/en-us/windows/win32/api/mmdeviceapi/nf-mmdeviceapi-immdeviceenumerator-registerendpointnotificationcallback)
wake the owner to check the default output. Device loss outside a write
allows bounded reopen attempts. Close unregisters notifications and joins
the worker. The [game audio thread](../ports/xbox/native/game/audio/audio_thread.c)
keeps its 10 ms schedule and records priority failures separately.
See [device checks](Windows%20deployment.md#audio-output) for qualification limits.
