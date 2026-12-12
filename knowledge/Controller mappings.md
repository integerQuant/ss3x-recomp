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
| Punch left or right | LT or RT | X or Y |
| Press or pivot the board | Right stick vertically or horizontally | Same |
| Handplant | LB or RB | Same |
| Ollie hold | Click and hold the right stick | Same |
| Prewind a spin or flip | D-pad left/right or up/down | Left stick or D-pad left/right or up/down |
| Adjust rotation in the air | Left stick | Left stick or D-pad |
| Spin or flip in the air | D-pad left/right or up/down | Prewind before takeoff. RT controls late spin |
| Balance on a rail | Left stick left/right | Left stick or D-pad left/right with RT released |
| Spin on a rail | D-pad left/right | Left stick or D-pad up/down with little sideways input |
| Balance a handplant | Left stick left/right | Left stick or D-pad left/right |
| Tweak a grab | LT | LT |
| Über grind inputs 1 through 4 | B, Y, RT, LT | B, Y, A, X |
| Reset path | Back or View | Same |
| Pause | Start or Menu | Same |

## Grabs

Press the listed buttons together in the air. The names follow the labels in
the game maps. The current trick set and rider state determine the animation.

| Grab | Default | Pro |
| --- | --- | --- |
| Method | X | X |
| Mute | Y | Y |
| Stalefish | RT | A |
| Indy | B | B |
| Nose | X + RT | X + Y |
| Melancholy | X + Y | X + A |
| Stiffy | X + B | X + B |
| Lein | Y + RT | Y + A |
| Swiss Cheese | Y + B | Y + B |
| Tail | RT + B | A + B |
| Stalemasky | X + Y + RT | X + Y + A |
| Seatbelt | X + Y + B | X + Y + B |
| Chicken Salad | X + RT + B | X + A + B |
| Spaghetti | Y + RT + B | Y + A + B |
| Shifty | X + Y + RT + B | X + Y + A + B |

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

The [SDL controller reader](../ports/xbox/native/game/native_controller.c)
and [input sampler](../ports/xbox/native/game/native_input_sample.c) supply the
[game action owner](../ports/xbox/native/game/native_game_action_owner.c).
The tables follow the original US Xbox files `data/config/input.map` and
`data/config/input2.map`. The [controller options](../ports/xbox/native/game/native_fe_controller_options.c)
select a scheme for each player. The launcher leaves that setting to the game.
