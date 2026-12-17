# Controller mappings

Use the **Default** column after resetting controller options. **Pro** is the
second preset. Each player can select a preset separately. The labels below
use an Xbox-style controller. LB corresponds to the original White button,
RB to Black, LT to the left trigger and RT to the right trigger.

## Riding

| Action | Default | Pro |
| --- | --- | --- |
| Turn | Left stick or D-pad left/right | Same |
| Crouch or brake | Left stick or D-pad up to crouch, down to brake | Same |
| Jump | Hold A and release | Hold RT and release |
| Boost | Hold X | Hold LT |
| Recover from a wipeout | Tap X | Tap LT |
| Punch left or right | Hold LB for left or RB for right | Same |
| Press or pivot the board | Right stick vertically or horizontally | Same |
| Handplant | LB or RB at an eligible lip | Same |
| Ollie hold | Click and hold the right stick | Same |
| Prewind a spin or flip | D-pad left/right or up/down | Left stick or D-pad left/right or up/down |
| Adjust rotation in the air | Left stick | Left stick or D-pad |
| Spin or flip in the air | D-pad left/right or up/down | Prewind before takeoff. RT controls late spin |
| Balance on a rail | Left stick left/right | Left stick or D-pad left/right with RT released |
| Spin on a rail | D-pad left/right | Left stick or D-pad up/down with little sideways input |
| Balance a handplant | Left stick left/right | Left stick or D-pad left/right |
| Tweak a grab or perform an eligible Über trick | X | LT |
| Über grind inputs 1 through 4 | B, Y, RT, LT | B, Y, A, X |
| Reset path | Back or View | Same |
| Pause | Start or Menu | Same |

A [held punch](../behavior/Input%20and%20pause%20fixes.md#held-punches)
keeps its charge when you ride off a jump and land on snow. Handplants
take priority at eligible lips.

## Grabs

On **Default**, holding X through takeoff keeps the modifier held. X alone
leaves the board free. Press LT for Method and hold X with LT to tweak it.
The rider's trick set and current boost state determine which moves are available.
Press the buttons in each combination together.

| Grab | Default | Pro |
| --- | --- | --- |
| Method | LT | X |
| Mute | Y | Y |
| Stalefish | RT | A |
| Indy | B | B |
| Nose | LT + RT | X + Y |
| Melancholy | LT + Y | X + A |
| Stiffy | LT + B | X + B |
| Lein | Y + RT | Y + A |
| Swiss Cheese | Y + B | Y + B |
| Tail | RT + B | A + B |
| Stalemasky | LT + Y + RT | X + Y + A |
| Seatbelt | LT + Y + B | X + Y + B |
| Chicken Salad | LT + RT + B | X + A + B |
| Spaghetti | Y + RT + B | Y + A + B |
| Shifty | LT + Y + RT + B | X + Y + A + B |

## Menus, camera and Replay

Both presets share these bindings. Availability depends on the active screen
or camera mode.

| Context | Inputs |
| --- | --- |
| Frontend | Left stick or D-pad to move, A or Start to confirm, B to go back, Y for options and X for the screen action |
| Frontend secondary controls | LT and RT shift left and right. Click either stick for the secondary shift on its side |
| Frontend camera | Right stick to rotate or pan, LT and RT to zoom |
| In-game camera | Right stick to turn or pitch, click it to cycle, D-pad up/down to zoom |
| Replay transport | A to play, LT to rewind, RT to fast-forward, B to step or hold B for slow motion |
| Replay tools | Y to cycle cameras, X for the timeline, D-pad up/down for menu movement, Start to exit |

## Source

The [SDL controller reader](../../../src/game/input/controller.c)
and [input sampler](../../../src/game/input/input_sample.c) supply the
[game action owner](../../../src/game/services/game/game_action_owner.c).
The native [Default air bindings](Controller%20input.md#boost-binding)
swap X and LT for the grab combinations and modifier in `data/config/input.map`.
Pro uses the original grab expressions in `data/config/input2.map`.
Both presets use White and Black for punches. The [controller options](../../../src/game/frontend/options/controller_options.c)
select a scheme for each player. The launcher leaves that setting to the game.

## Ubertrick Setup

[Ubertrick Setup](../../../src/game/frontend/riders/rider_uber.c) treated
normalized texture coordinates as pixel sizes. Button icons disappeared
and each category change moved the next phrase farther right. The icons
now use the authored height and texture aspect ratio. Instructions start
from the measured text each time. Category and trick selection now show
one highlight and one help message at a time.

The Default controller diagram and grab prompts now follow the port's
X and LT swap. The original instructions also mixed up several grab
combinations. In English Classic on Linux at 1080p, Mute, Indy,
Stalefish, Method, Nose and Tail matched the table on both presets.
Repeated switches kept the whole instruction visible. Previewing Morgan
Grinder, declining the purchase and choosing Done preserved the balance
and equipped trick. The instructions were checked in menus only.
