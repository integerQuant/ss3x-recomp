# Runtime and startup

The runtime must initialize and own the services used by normal game callers:
files, input, clocks, threads, graphics, audio, configuration and saves.
The title and its services retain original inputs for their actual lifetimes.

## Production initialization

Original startup constructors and configuration decoding are part of a dependency.
A working algorithm is incomplete when production never initializes or calls it.
The rider speed table now uses its existing original initializer during Player
process construction; it is shared by subsequent World/rider lifetimes.

The affected moving-rider run progressed to real air and an active trick. Complete
motion/HUD and course-transition acceptance is still blocked by Replay behavior.

## Host boundaries

Vulkan handles rendering and presentation. Audio/movie behavior must preserve
content, ordering, timing, cancellation and ownership. Input has real device and
consumer lifetimes. Software uinput evidence does not qualify physical delivery.
Keep actual game data, signing capabilities, installed builds and saves outside Git.
Never fabricate missing keys or values to make startup succeed.

## Before declaring a service ready

Trace construction and configuration through every required consumer, then
partial failure, cancellation, shutdown and reuse. Shared clocks and callbacks
must preserve original synchronization. A pending resource is not completion.

Code: [process context](../ports/xbox/native/game/native_game_process_context.c), [rider process](../ports/xbox/native/game/native_player_process.c),
[title entry](../ports/xbox/native/game/native_title_main.c), [title lifecycle](../ports/xbox/native/game/native_title_entry.c), and shared native backends.
Build/launch commands: [native reference](../ports/xbox/native/README.md).
