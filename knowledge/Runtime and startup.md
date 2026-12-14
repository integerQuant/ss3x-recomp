# Runtime and startup

The runtime must initialize and own the services used by normal game callers:
files, input, clocks, threads, graphics, audio, configuration and saves.
The title and its services retain original inputs for their actual lifetimes.

Normal frontend entry and frontend window-close retirement pass. Native event
loading, module activation and initial gameplay now have actual-title evidence;
[gameplay status](Gameplay%20status.md) owns its observed boundaries and failures.
Render commands preserve originating cancellation, and file waits report actual
callback retirement rather than manufacturing an I/O failure. Full gameplay return,
reentry and normal shutdown remain unqualified. Runtime launches require the
owner’s explicit request.

## Production initialization

Original startup constructors and configuration decoding are part of a dependency.
A working algorithm is incomplete when production never initializes or calls it.
The rider speed table now uses its existing original initializer during Player
process construction; it is shared by subsequent World/rider lifetimes.

The affected moving-rider run progressed to real air and an active trick. Complete
motion/HUD and course-transition acceptance is still blocked by Replay behavior.

## Frontend audio

The [sound process](../ports/xbox/native/game/audio/sound_process.c) reads the
frontend bank list and loads each file into slot zero through the
[effect loader](../ports/xbox/native/game/audio/sound_loader.c). The
[bank registry](../ports/xbox/native/game/scripts/script_sound_bank.c)
decodes [instrument ranges](../ports/xbox/native/game/audio/audio_instrument_ranges.h)
from retained bank bytes. The [voice pool](../ports/xbox/native/game/audio/audio_voice_pool.c)
owns the voices and per-channel rate stages until playback ends or is cancelled.
First-state shutdown releases the configuration and resets the bank cursor.

## Audio output

The [device](../ports/xbox/native/game/audio/sound_device.c) prepares the
actor and attaches its buffers before publication. The [audio layer](../ports/xbox/native/game/audio/audio_layer.c)
uses the shared pitch table. The [output ring](../ports/xbox/native/game/audio/audio_output_ring.c)
renders through the actor. The [stream registry](../ports/xbox/native/game/audio/audio_stream_registry.c)
stops the voice before closing the stream and tracks incomplete work separately
from operation and cleanup errors.

## GameModule retirement

Native process-state retirement joins actual current/queued/partial frontend,
loading and module owners after their worker. It retains incomplete cleanup and
consumed errors. Title entry uses this shared owner; complete gameplay return,
abort and reentry still require qualification across the real callers.

## GameModule loading

Game loading constructs the real loading UI before publishing the module task.
Career selects its authored controls or out-of-Lodge screen; quickplay and
multiplayer retain their course or character pictures. Multiplayer refreshes use
live mapped character values and actual frontend rules. Single Event loading and
activation reach the real pre-event scene; broader variants remain unqualified.

Module readiness requires the real World, player roster, Replay/input, Sound/HUD,
initial course phase and final managers, followed by actual worker join and
activation. Allocation and early module publication do not establish readiness.
Saved Playback retains its loaded stream and restored mode through roster rebuild
and publication; its save status is distinct from the guarded alternate mode.

Normal return to the frontend retains the real session and published mode owner.
Its completed-results flag chooses the authored statistics screen for quickplay
or multiplayer; otherwise the existing hints remain. Result, rank, profile and
locale-sensitive time values come from their native owners. Hints use the mapped
selection snapshot; multiplayer statistics use two direct snapshot portraits.
The UI, picture/provider, texture, sound and worker owners retire before reuse.
Normal/saved return construction, cancellation and reentry remain unqualified
through the actual title path.

Code: [game loading](../ports/xbox/native/game/frontend/loading_game.c),
[frontend return loading](../ports/xbox/native/game/frontend/loading_frontend.c) and
[return statistics](../ports/xbox/native/game/frontend/loading_return_context.c).

## Host boundaries

Vulkan handles rendering and presentation. Audio/movie behavior must preserve
content, ordering, timing, cancellation and ownership. Input has real device and
consumer lifetimes. Software uinput evidence does not qualify physical delivery.
Keep actual game data, signing capabilities, installed builds and saves outside Git.
Never fabricate missing keys or values to make startup succeed.

## Save signing initialization

The title derives the save signing key from its authenticated executable
certificate and a supplied genuine platform certificate key. An explicit derived
key remains supported. The outer process owns the result until actual save,
autoload and service users retire, including failed startup and cancellation.
Absent capabilities preserve the real signed-operation failure. Key files and
saves remain external inputs. This initializer is integrated, source-reviewed
and unverified; signed UI save/load qualification is still open.

## Before declaring a service ready

Trace construction and configuration through every required consumer, then
partial failure, cancellation, shutdown and reuse. Shared clocks and callbacks
must preserve original synchronization. A pending resource is not completion.

Code: [process context](../ports/xbox/native/game/services/game_process_context.c), [rider process](../ports/xbox/native/game/player/player_process.c),
[title entry](../ports/xbox/native/game/services/title_main.c), [title lifecycle](../ports/xbox/native/game/services/title_entry.c), and shared native backends.
Build/launch commands: [native reference](../ports/xbox/native/README.md).
