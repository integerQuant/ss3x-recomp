# Graphics presentation

Native Source rendering and MAIN window presentation share typed queue, Vulkan
and captured-frame owners. [Gameplay status](../gameplay/Gameplay%20status.md) owns observed
progress; this note owns the presentation responsibility.

## Graphics topics

- [Render resolution and sky](Render%20resolution%20and%20sky.md)
- [Image settings](Image%20settings.md)
- [Anti-aliasing](Anti-aliasing.md)
- [Desktop controls and world detail](Desktop%20controls%20and%20world%20detail.md)
- [Resolution and widescreen layout](Resolution%20and%20widescreen%20layout.md)
- [Video controls and confirmation](Video%20controls%20and%20confirmation.md)
- [Rendering performance and budgets](Rendering%20performance%20and%20budgets.md)
- [Render snapshots and scene costs](Render%20snapshots%20and%20scene%20costs.md)
- [Frame pacing](Frame%20pacing.md)
- [Lighting modernization proposal](Lighting%20modernization.md)
- [Frame time analysis](Frame%20time%20analysis.md)

## Ownership

[Title entry](../../../src/game/services/startup/title_entry.c) opens the graphics
producer, creates the device and retires both on the Source thread.
[Menu actors](../../../src/game/frontend/scenes/actor.c) restore the texture
registry before the [mesh scene](../../../src/game/frontend/scenes/mesh_scene.c)
installs its collections and preloads separate variants.

[Renderer frames](../../../src/game/rendering/frames/frame.c) execute the
prior command-bank tail, present, begin capture, clear, rotate/sort, execute early
commands and flush. Actual submission/retirement precedes texture-reader release.
[Graphics](../../../src/game/rendering/startup/graphics_owner.c) retains queued draws,
targets and image operations through completion or cancellation.

[The graphics core](../../../src/game/startup/graphics.c) submits
Source jobs and retains the exact presentation ticket. MAIN pumps actual window
and GPU work, publishes the genuine presentation receipt and acknowledges it.
Failed candidates follow actual disposal rules; an already presented nonterminal
frame must finish its acknowledgement. Title entry retains MAIN, Source and cleanup
failures separately; its report now includes the original MAIN cause.
