# HUD and frontend

The frontend must pass genuine session, event, rules, profile and device state into
the game. HUD and result screens consume real gameplay state and own their screens,
fonts, textures, viewports, audio and input continuations through retirement.

## Current state

There is real-resource evidence for pre-event UI, software controller input,
selected HUD effects, Pause/Options/Audio, map navigation and module reuse.
These exercised paths are not a complete frontend or HUD implementation claim.

Current moving-rider work depends on complete [Replay](../replay/Replay.md) behavior before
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

[Widescreen layout](../../../src/game/frontend/menus/menu_layout.h)
moves the title, frame and help left and the actions, character stats and
map panel right. Rows, highlights, guides and desktop targets follow the
same offsets. Select Event keeps markers attached to the map. Game Options
moves the selector arrows with the values. Settings uses its own measured
columns. Actions retain their authored geometry between draws. The title
and list offsets apply only on wider displays.

The shared widescreen header fits the orange 3 above the character guides
and places the heading beside it. The divider starts after the measured
label and stops before the right wordmark. The main menu adds row spacing
and a left inset. [Row layout](../../../src/game/frontend/ui/context.c)
uses the same placement for drawing and pointer bounds.

The [frontend context](../../../src/game/frontend/ui/context.c) pairs
visible button icons with the matching label rows in the standard footer.
Prompts descend to the left in the original order and at the original
angle. The vertical step increases from 15 to 20 logical units. Each label
fits its own remaining width to the right. The last prompt clears the orange
frame. These changes also apply at 4:3.
Controller help uses the white widescreen footer style. The new prompt
layout was inspected only on the English 1920 × 1080 Remix frontend.

The [pause menu](../../../src/game/gameplay/ui/choice.c) uses
animated geometry for its original action icons. With the optional
[Remix sheet](../host/Native%20installation.md#remix-v0), only the active command
icons are replaced. Selection turns the icon orange. Both styles keep the
original sliding panel and labels. The five to seven actions stay 40 units
apart. The [layout](../../../src/game/frontend/menus/menu_layout.h) shifts
the panel and labels left by 1.8 times the capped side margin. Remix icons
use 30 units on widescreen and retain 37 at 4:3. The footer keeps the
diagonal button arrangement.

[Pause Options](../../../src/game/gameplay/ui/pause_options.c)
keeps the arrows with the controls. Solo play uses a single localized camera
label and skips the second selector. Split-screen uses player numbers.

The 1920 × 1080 English v0.6 preview covered all five Snow Jam highlights,
Options, moving directly from Camera to Music/MC volume, and returning to
the race. The final build removed a pre-animation positioning change that
had no visible effect. Only the build was checked after that cleanup.
Closing the window after resuming logged a World retirement error despite
a successful process exit. Shutdown remains open under
[D6](../Port%20backlog.md).

Menu inspection covered Main, Settings, Options, Game Options, character
selection and setup, Peak, Mode and Event at 16:10 and 16:9. The isolated
display change returned to the frontend after Keep. CPU pointer checks
cover both shapes and 4:3.

The [event menu shutdown](../behavior/Scene%20and%20menu%20fixes.md#closing-from-event-selection)
uses the live renderer to retire map textures.

## Message Center

The inbox and reader kept their 4:3 widths on wider screens. The reader
left the edges undimmed and exposed part of the inbox footer. Dark header
text also made sender and subject hard to read.

On widescreen, the [inbox and reader](../../../src/game/gameplay/hud/message_center.c)
use the [menu margin](../../../src/game/frontend/menus/menu_layout.h) to
space the columns and wrap text. Folder icons and scroll arrows follow
the sender column. The reader expands its frame while preserving the
corners, uses white labels and shades the full display. Opening it hides
the inbox rows and prompts until the reader closes. The original 4:3
positions and type sizes are preserved.

Linux checks covered Pause → Messages in English with Remix at 1280 × 800
and Classic at 1920 × 1080. Both showed aligned folder rows and a readable
FAQ, then restored the list and returned to Pause. The 16:10 check also
covered scrolling and the 16:9 check covered switching folders. The layout
test covers column offsets at 4:3, 16:10 and 16:9. Physical Deck testing
and the delete prompt for earned messages remain open.

## Widescreen HUD spacing

The gameplay camera expands the 640 × 480 canvas by 40 units per side. After
aspect compensation, the outer HUD anchors still sat 60 units from the edges.
The [draw layout](../../../src/game/gameplay/hud/layout.c) now moves the
left and right groups outward by another 40 units in single-view widescreen.
Top and bottom corner groups also reclaim the vertical border. The boost bar
and its cap stay together. Centered prompts, split-screen rules and the
original 4:3 rows are unchanged. Scoped CPU checks covered 4:3 and widths of
1920, 2560 and 3840 at 1080 high. Visual clearance still needs an owner run.

See the [controller mappings](../input/Controller%20mappings.md) for riding, grabs,
frontend actions and Replay with either preset.

## Widescreen course indicator

The course-position indicator previously retained its activation-time viewport while
rank and speed used the adapted widescreen draw scope. This left the indicator
floating inward. [The course join](../../../src/game/gameplay/hud/course_join.c)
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

The font/interface export adds all four original FFN bitmap-font resources: frontend,
HUD, general and debug. General and debug share identical payloads, giving three
unique font files. Source sheets, native padded atlases, alpha masks, 428 glyph slots
and JSON/CSV origin, advance and offset metrics preserve the original mapping.
Zero-sized glyphs retain zero geometry in metadata; NBSP records both authored and
runtime space metrics. No TTF/OTF outlines, kerning or baseline are inferred.
Four-bit font alpha passed exact byte reconstruction and every glyph crop matched
its atlas. Character maps are labeled enlarged previews, not enhanced source art.

The expanded lossless package also includes 76 additional menu/loading, background
and shared effect/particle images with original XSH files. Shared effects are not
HUD-exclusive. The existing 40 UI atlases and 538 sprite crops are regrouped with
refreshed names; all 154 gameplay HUD crops have meter/combo, rank/countdown,
controller, marker and message categories. Raw FFN/XSH/LUI inputs, source identities
and crop maps are retained. All UI crops, image/link inventories and ZIP integrity
passed; the complete package is below 10 MB. Runtime composition, authored colored
geometry and replacement loading retain their existing limits.

The remaster handoff also includes five 1024×256 sky panoramas assembled without
resampling from a four-column, two-row layout of the eight rectangular pieces.
The square sky caps remain separate. Full RGBA pixels, original compressed texture
blocks and raw UI archives are preserved. Saved source identities and proportional
crop maps allow a returned 4:1 panorama to be split at its new resolution; all forty
source crops and a fourfold-resolution split passed exact pixel comparisons.
Keep the full canvas, orientation and alpha when remastering. These are editable
source images before game geometry, tint and lighting; rendered sky parity and
replacement loading remain open. Delivery paths and verification receipts stay in
ignored local context.

Creator-pack sky review contains all 45 matched textures from Bl4ckH4nd's PS2 HD
pack and Leonel Vidal's GameCube UHD pack. Five panoramas per pack retain their
4096×1024 and 12288×3072 source scales, with square caps separate. All downloaded
DDS members and decoded RGBA pixels remain unchanged; RGB-only gallery thumbnails
are labeled display aids. Bl4ckH4nd's supplied solid-pixel alpha is approximately
128–134, so ordinary image viewers can display those raw PNGs as translucent.
Ninety DDS/PNG comparisons and eighty stitch crops passed exact pixel checks.
These are fan enhancements for review, not recovered original master paintings
or textures installed in the native game.

## Radio banner sizing

The owner reports that the event-start radio background does not cover the song
text and other rows. [Banner layout](../../../src/game/gameplay/hud/notice_frame.c)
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

See [final standings](../behavior/Racing%20and%20Replay%20fixes.md#final-standings)
for the missing Snow Jam rows. Single Event displayed all six ranks, names
and times during automatic Replay at 90 Hz. Cancelling Quit retained the
same order and times, including Zoe in fifth at 03:44. See [Career results](../gameplay/Gameplay%20status.md#career-results)
for heat progression. Save failures and multiplayer remain unqualified.

Code: [result selection](../../../src/game/gameplay/states/state_transition.c),
[pre-event/results UI](../../../src/game/gameplay/ui/screen9.c),
[HUD owner](../../../src/game/gameplay/hud/notice.c),
[HUD draw](../../../src/game/gameplay/hud/draw.c), and
[UI runtime](../../../src/game/gameplay/ui/ui_runtime.c).
See [development plan](../Development%20plan.md) and [gameplay status](../gameplay/Gameplay%20status.md).
