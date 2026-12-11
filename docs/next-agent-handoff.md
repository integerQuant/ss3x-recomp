# Current handoff

One Main owns native Replay, gameplay, software input and integration. Apply
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and AGENTS. Local commits authorized.
PR #2 merged; Settings/widescreen branch active. Uber deferred. No further runs.

## Current checkpoint

The authorized single Metro City profile reached 41% and ordinary close/retirement
exited 0. Actual settings: 1080p borderless output, SSAA 3840×2160 backing, High
terrain, 16× anisotropy, FIFO. Source stayed frozen. CPU perf lost no samples;
real GPU command cumulative totals were exercised with no unavailable queries.
Leading sampled user CPU leaves are numeric exception work (~6.3%), Vulkan draw
preparation (~6.1%) and mesh decode (~5.5%). GPU spans are ~200–243 ms/s, with
renderer CPU fence waits ~236–271 ms/s. These are not exclusive GPU busy or frame
wall-times. Full game-frame critical-path attribution and FPS cause remain open.

Storage filled before racing because the save copy expanded sparse images.
Restoring zero holes preserved bytes and freed the copied allocation before the
course recording. Original saves/settings/media are unchanged. Initial menu perf
and incomplete resource sampling are excluded; no race RAM/VRAM claim. Recovery
binary is back in persistent local archive. Raw evidence/hashes are in context.

The simulation periodic logger used a counter reset by scene draw and emitted
no rows; fixed to monotonic 1 Hz individual-call sampling. Final title build and
frozen preflight passed, parallel 4/audits 0. That logger correction was not run.
MSAA remains reintegrated; this SSAA route does not qualify MSAA output.

## Next work

Trace game-frame identity through Source/Main, draw/capture/Replay submissions,
fence retirement and presentation deadlines. Then evaluate measured mesh decode
and Vulkan object reuse while preserving native FP/ownership and original clocks.
Export audit confirms highest mip in selected single-mip Xbox records. No larger
same-named course-art alternative found; differently named/streamed alternatives
remain open. Pillow/native RGB565 rounding differs by at most one channel level.
Broader LOD/distance/input/90 Hz, seams/fireworks, finish/ice-tunnel, lifecycle/audio
and sky work remain open. Media/builds/saves/evidence stay outside Git.
