# Runtime and startup

The runtime must initialize and own the services used by normal game callers:
files, input, clocks, threads, graphics, audio, configuration and saves.
The title and its services retain original inputs for their actual lifetimes.

The actual title now passes opening movies, normal character selection/setup and
Peak/Mode/Event menus using virtual controllers; [frontend selection](Frontend%20selection.md)
records the scoped acceptance. Normal event launch, loading and gameplay remain
unqualified. Normal window close after frontend navigation now completes all
retirement and exits successfully. Render commands preserve the actual graphics
host-close outcome. File waits report requests consumed by callbacks during the
wait, so music shutdown can join its real stream without a false I/O failure.
Gameplay shutdown and other Replay branches retain their separate open acceptance.

## Production initialization

Original startup constructors and configuration decoding are part of a dependency.
A working algorithm is incomplete when production never initializes or calls it.
The rider speed table now uses its existing original initializer during Player
process construction; it is shared by subsequent World/rider lifetimes.

The affected moving-rider run progressed to real air and an active trick. Complete
motion/HUD and course-transition acceptance is still blocked by Replay behavior.

## GameModule loading and retirement

Game loading owns its real UI before publishing the module task. Career uses
controls or out-of-Lodge; quickplay/multiplayer use course or rider pictures.
Live mapped values and frontend rules drive multiplayer refresh. These loading
corrections are integrated, unverified; normal title entry remains unqualified.

Native process-state retirement joins actual current/queued/partial frontend,
loading and module owners after their worker. It retains incomplete cleanup and
consumed errors. Title entry uses this shared owner; additional real caller joins
are integrated with separate operation/cleanup outcomes. Saved Playback retains its real stream through roster rebuild
and publication, independently of the guarded alternate Replay selector.

## GameModule loading

Game loading constructs the real loading UI before publishing the module task.
Career selects its authored controls or out-of-Lodge screen; quickplay and
multiplayer retain their course or character pictures. Multiplayer refreshes use
live mapped character values and actual frontend rules. The source corrections
remain unverified.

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
Normal/saved construction, cancellation, final retirement and reentry remain
unverified through the actual title path.

Code: [game loading](../ports/xbox/native/game/native_loading_game.c),
[frontend return loading](../ports/xbox/native/game/native_loading_frontend.c) and
[return statistics](../ports/xbox/native/game/native_loading_return_context.c).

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

Code: [process context](../ports/xbox/native/game/native_game_process_context.c), [rider process](../ports/xbox/native/game/native_player_process.c),
[title entry](../ports/xbox/native/game/native_title_main.c), [title lifecycle](../ports/xbox/native/game/native_title_entry.c), and shared native backends.
Build/launch commands: [native reference](../ports/xbox/native/README.md).
