# Current handoff

One Main owns native Replay, gameplay, software input and integration. Apply
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and AGENTS. Local commits authorized.
PR #2 merged; Settings/widescreen branch active. Uber deferred. No new game runs.

## Current checkpoint
MSAA 2×/4× is implemented beside existing FXAA/SMAA/SSAA with v10 preferences,
actual multisample color/depth/stencil plus 1x resolves, main/loading pipelines,
canonical full capture/Replay, copy/import broadcast, real fences and retirement.
Samples-only changes replace backing and recover actual old samples. GPU accounting
now includes D32S8/resolve planes; factory/shared ceilings are 1 GiB without upfront
allocation. CPU loading arena remains 512 MiB. Initial title/shader build and 34 CPU
configuration/capability/extent/accounting cases passed; GPU acceptance is open.

Owner's prior fullscreen 1080p Snow Jam circuit showed no tiling and 60 FPS except
large final ice-tunnel drops; draw EIO after finish remains unattributed. The
initial MSAA candidate then showed black-window startup; logs show close-time
cancellation. Static review found a real saved-resolution restore cycle: resize
quiescence waited for admitted display work while its gate blocked progression.
Typed drain now finishes admitted Replay/gamma phases through real ACK, admits no
new frame, and preserves gamma/reader/cleanup ownership. Agent runs explicitly
denied again; do not launch or claim confirmed startup recovery.

Final frozen source passed optimized Debug production-title/shader compilation.
It includes conservative tighter single-player wide HUD horizontal anchors and
precise first draw/stream-pause/readiness/drain failure logs. Retail event-icon
coordinate coupling, 4:3/split and vertical geometry remain unchanged. The finish
crash and tunnel slowdown are NOT fixed. Readiness/hashes/review and actual receipts
are in local context; unchanged configuration objects retain the 34-case pass.

## Next work
Continue from the recorded frozen qualification; no agent game run is authorized.
Actual startup/MSAA/HUD/recovery/Replay/resource/performance qualification remains.
Object LOD, independent visual distance/residency, broader desktop input, translations,
Auto/ultrawide and fixed 90 Hz/high-refresh remain. Tiling window variants, seams,
fireworks, physics child, unknown HUD senders, secondary curves, lifecycle/audio,
asset overrides and sky joins remain open. Media/builds/saves/evidence outside Git.
