# HUD and frontend

The frontend must pass genuine session, event, rules, profile and device state into
the game. HUD and result screens consume real gameplay state and own their screens,
fonts, textures, viewports, audio and input continuations through retirement.

## Current state

There is real-resource evidence for pre-event UI, software controller input,
selected HUD effects, Pause/Options/Audio, map navigation and module reuse.
These exercised paths are not a complete frontend or HUD implementation claim.

Current moving-rider work depends on complete [Replay](Replay.md) behavior before
its trick, course-change and event-result callers can be qualified together.

Selection ownership and transfer contract: [Frontend selection](Frontend%20selection.md).

## Remaining responsibilities

- Normal frontend-to-event transfer, complete event/results/return behavior.
- Required HUD effects, real message producers, formatting and presentation.
- Remaining Pause/choice, Lodge and transport actions with real commit/cancel work.
- Authentic personal-best payload production, consumption and ownership.
- Real hardware input delivery; software uinput remains a separate evidence scope.

The two text-bearing HUD events (12 and 14) have typed copy handlers, but their
actual senders and payload lifetimes remain unproved. Other explicit original HUD
calls and dynamic UI forwarding do not establish those specific producers or their
absence. Events 13 and 15 clear the text. Do not fabricate strings or invocations.

The expanded timer format already has a real producer: WScript native 76 publishes
the frame flag and two arguments; the active Mission HUD consumes them, selects
timer mode 2 and sets its hundredths-format flag. This is existing implementation,
with authored activation still unqualified.

## Widescreen menus

The 16:9 review found cramped prompts, dark help on a dark footer and
a hard vertical seam at the right of Setup Character. The original
Select Mode also parks an inactive marker just beyond its 4:3 viewport.
Wider projections exposed it.

[Widescreen layout](../ports/xbox/native/game/native_fe_menu_layout.h)
moves the title, frame and help left and the actions, character stats and
map panel right. Rows, highlights, guides and desktop targets follow the
same offsets. Select Event keeps markers attached to the map. Game Options
moves the selector arrows with the values. Settings uses its own measured
columns. Actions retain their authored geometry between draws. The title
and list offsets apply only on wider displays.

The shared widescreen header fits the orange 3 above the character guides
and places the heading beside it. The divider starts after the measured
label and stops before the right wordmark. The main menu adds row spacing
and a left inset. [Row layout](../ports/xbox/native/game/native_ui_context.c)
uses the same placement for drawing and pointer bounds.

The [frontend context](../ports/xbox/native/game/native_ui_context.c) pairs
visible button icons with the matching label rows in the standard footer.
Prompts descend to the left in the original order and at the original
angle. The vertical step increases from 15 to 20 logical units. Each label
fits its own remaining width to the right. The last prompt clears the orange
frame. These changes also apply at 4:3.
Controller help uses the white widescreen footer style. The new prompt
layout was inspected only on the English 1920 × 1080 Remix frontend.

The [pause menu](../ports/xbox/native/game/native_gameplay_choice.c) uses
animated geometry for its original action icons. With the optional
[Remix sheet](Native%20installation.md#remix-v0), only the active command
icons are replaced. Selection turns the icon orange. Both styles keep the
original sliding panel and labels. The five to seven actions stay 40 units
apart. The panel and list shift left by the full widescreen margin, keeping
the same distance from the edge as at 4:3. The footer keeps the diagonal
button arrangement.

[Pause Options](../ports/xbox/native/game/native_gameplay_pause_options.c)
keeps the arrows with the controls. Solo play uses a single localized camera
label and skips the second selector. Split-screen uses player numbers.

The 1920 × 1080 English v0.6 preview covered all five Snow Jam highlights,
Options, moving directly from Camera to Music/MC volume, and returning to
the race. The final build removed a pre-animation positioning change that
had no visible effect. Only the build was checked after that cleanup.
Closing the window after resuming logged a World retirement error despite
a successful process exit. Shutdown remains open under
[D6](Port%20backlog.md).

Menu inspection covered Main, Settings, Options, Game Options, character
selection and setup, Peak, Mode and Event at 16:10 and 16:9. The isolated
display change returned to the frontend after Keep. CPU pointer checks
cover both shapes and 4:3.

The [event menu shutdown](Known%20behavior.md#closing-from-event-selection)
uses the live renderer to retire map textures.

## Widescreen HUD spacing

The gameplay camera expands the 640 × 480 canvas by 40 units per side. After
aspect compensation, the outer HUD anchors still sat 60 units from the edges.
The [draw layout](../ports/xbox/native/game/native_hud_layout.c) now moves the
left and right groups outward by another 40 units in single-view widescreen.
Top and bottom corner groups also reclaim the vertical border. The boost bar
and its cap stay together. Centered prompts, split-screen rules and the
original 4:3 rows are unchanged. Scoped CPU checks covered 4:3 and widths of
1920, 2560 and 3840 at 1080 high. Visual clearance still needs an owner run.

See the [controller mappings](Controller%20mappings.md) for riding, grabs,
frontend actions and Replay with either preset.

## Widescreen course indicator

The course-position indicator previously retained its activation-time viewport while
rank and speed used the adapted widescreen draw scope. This left the indicator
floating inward. [The course join](../ports/xbox/native/game/native_hud_course_join.c)
now derives its viewport from that same scope and refreshes the real course layout
when its bounds change. The bar, rider arrows, checkpoints, offscreen indicators
and percentage share the resulting geometry. Widescreen single-player placement
uses a shorter viewport with tighter vertical spacing beneath rank; original arrow
textures, fonts, course-distance logic, smoothing and previous-player history remain
owned by their existing services.

The original single/split bounds are preserved in source, including second-view
mirroring. Disabled/reset course state still declines normally; an active layout
uses its real initialized shared font. Aspect changes can restore original bounds
without reopening assets. Main and independent source review and optimized Debug
production-title compilation passed. A finite 1080p Snow Jam capture shows the
indicator in the left HUD column, with arrows and percentage centered on its bar;
ordinary window close exits zero. Other aspects, split/Replay and mid-event aspect
changes remain runtime-unqualified.

## Original UI texture exports

Retail UI images live in XSH atlases under the disc's `data/ui/` directory. Frontend,
gameplay overlay, game/frontend loading and startup archives have separate LUI
layout/texture tables. Local reference exports contain RGBA atlas pages and named
sprite crops from their actual UVs; the manifest records source identities, hashes,
formats, dimensions and coordinates. Raw archives and exports stay outside Git.
The selected UI, sky and course-art records contain a single mip; exports use
that full source level, not a lower mip. UI atlases are 128–512 pixels per axis,
sky pieces mostly 256×128, and course/map pictures 256×256. A bounded scan of 27
BIG archive directories found no same-named alternate course,
map or character members; 449 direct XSH entries had no matching texture-key page
larger than 256 pixels. Differently named artwork and anonymous streamed sky
resources are outside that conclusion.
Gallery thumbnails and rectangular sprite crops are reference views; the game
also filters and composes textures with geometry, masks, tint and lighting.
The Pillow exporter and native RGB565 endpoint arithmetic differ by up to one
channel value out of 255, so decoded PNGs are not asserted pixel-identical to
native output. Original blocks and full-atlas coordinates remain the authority.

Some backgrounds are colored geometry rather than image files. PNG edits currently
have no replacement loader; an original-preserving override owner is future work.

## Radio banner sizing

The owner reports that the event-start radio background does not cover the song
text and other rows. [Banner layout](../ports/xbox/native/game/native_hud_notice_frame.c)
incorrectly overwrote maximum measured width with the artist-height sum and omitted
that height from the accumulated extent. The original stack adjustment proves these
are separate locals. Every row now adds to total height while maximum text width
is retained; original wrapping, fonts, padding, animation and three-strip background
consumers are preserved. Source review and production-title compilation passed.
Visible layout and wider font/song variants remain unqualified without a game run.

## Finish/results responsibility

Both owner-run Snow Jam modes stopped at the former result10-only State 7 guard.
The native selector now follows the original record, reward, final standings and
Peak Challenge branches. Contexts 10/11/15/16/22 consume genuine ranks, stored
records, reward bitsets and mode results; no finish data is synthesized.

The shared results owner stages screen creation, borrows HUD/viewport state, and
retains Replay stop/begin and failed save construction through retirement. Menus
connect next heat, map, Next Event, Restart, Replay, records and Quit through the
existing state/choice owners. Records save uses the actual settings-save manager
and its popup/I/O cancellation contract. The results map implements its original
selection mode and joins event selection to the real pre-game loading owner.

Unlock results now store special character/accessory markers in the same ten-column
reward rows consumed by selection and listing. Reward presentation uses original
localized names and category-wide bit cursors; Continue resets the real Career
award service after consumption.

These source changes passed the combined production-title build. Runtime qualification
remains open. The owner
has requested no game launches or visual inspection. Full event/return/reentry,
failure variants, original Replay and unsupported multiplayer mode admission remain
open under `E3a` and their existing owners.

Code: [result selection](../ports/xbox/native/game/native_gameplay_state_transition.c),
[pre-event/results UI](../ports/xbox/native/game/native_gameplay_screen9.c),
[HUD owner](../ports/xbox/native/game/native_hud_notice.c),
[HUD draw](../ports/xbox/native/game/native_hud_draw.c), and
[UI runtime](../ports/xbox/native/game/native_gameplay_ui_runtime.c).
See [development plan](Development%20plan.md) and [gameplay status](Gameplay%20status.md).
