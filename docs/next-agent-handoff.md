# Current handoff

One Main owns native Replay, gameplay, software input and integration. Apply
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md),
[plan](../knowledge/Development%20plan.md) and AGENTS. Local commits authorized.
PR #2 merged; Settings/widescreen branch active. Uber deferred. No new game runs.

## Current checkpoint

Recovery takes priority. Owner reported loading freeze and roughly five-second
frame updates after MSAA integration and its initial display-drain correction.
The entire active native tree now exactly matches the prior owner-confirmed
Off/FXAA/SMAA/SSAA baseline. The complete MSAA candidate, including GPU budget,
resolve/capture/cache changes and its connected HUD/diagnostic changes, is preserved
in Git and an ignored recovery archive; it is excluded from the active build.
No preferences, original inputs, installed title or actual saves were changed.

Main and independent whole-native-tree comparisons and frozen-source preflight
passed. Owner closed the slow manual session and authorized recovery compilation.
The optimized Debug title build passed, parallel 4/audits 0. Its executable is
byte-for-byte identical to the successful owner-run binary. Exact
baseline, hashes, archive and build receipt are in local context. No agent game
run is authorized, and MSAA must not be described as available in recovery.

The owner's successful prior fullscreen 1080p Snow Jam circuit had no tiling and
60 FPS except the final ice-tunnel drop. Finish draw EIO remained unattributed.
Those open defects are not fixed by this recovery. The new HUD margin changes
and extra failure logs were rolled back together with the candidate for exact
baseline identity. Existing scoped baseline CPU/build evidence retains its limits.

## Next work

Recovery compilation and exact executable identity are verified.
MSAA is a preserved, unqualified candidate (PC8c);
isolate its regression before integrating it again. Do not launch another game.
Broader GPU/visual/lifecycle/resource/performance qualification, object LOD,
independent visual residency/distance, desktop input, translations, Auto/ultrawide,
fixed 90 Hz/high-refresh, seams/fireworks, lifecycle/audio and sky work remain open.
Media/builds/saves/evidence stay outside Git.
