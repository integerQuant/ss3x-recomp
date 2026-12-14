# Current handoff

Main owns Replay, gameplay and shared integration. The Windows machine agent
owns Windows deployment and qualification. Read AGENTS, the
[workflow](active-workflow.md), [checklist](knowledge/Work%20checklist.md)
and [plan](knowledge/Development%20plan.md). The owner handles gameplay.
Handle frontend work personally. Menu passes are complete. Preserve media,
saves, installed title, recovery archives and unrelated sky notes. Local commits only.

## Repository organization

Main owns [repository cleanup](knowledge/Port%20backlog.md#repository-organization).
The [source map](knowledge/Architecture.md#code-map) uses subsystem
paths under `src/game`. Platform adapters live under `src/platform` and
shared backends under `src/runtime`. The harness lives in `tests/native`. Apply Windows edits to the renamed paths and follow
[the build reference](build.md) for a fresh cross build. Scripts and
CMake modules live at the root. Package entry points stay unchanged.
See the [build checks](knowledge/Work%20checklist.md#baseline-and-integration).
The combined path changes await build-only checks of all Linux targets. The Windows agent owns cross-build,
package and hardware verification. Main's next [cleanup review](knowledge/Port%20backlog.md#repository-organization)
covers shared data and platform-specific consumers. Preserve operations
that may be required by unfinished audio and Replay paths.

## Windows deployment

The Windows machine agent takes over from `v0.2.0`. See the
[verified scope](knowledge/Windows%20deployment.md) and
[diagnostics instructions](../packaging/windows/DIAGNOSTICS.txt).
Next [W7c and W8c](knowledge/Work%20checklist.md#windows-deployment)
cover native counters, hardware and clean installation with disposable data.
Legacy multi-file startup stays deferred. No game or window launch here.

## Native installation

[Native installation](knowledge/Native%20installation.md) covers private USA import,
host preferences, replacement art and separate native save storage. See the
[remaining scope](knowledge/Work%20checklist.md#native-installation) for migration
and qualification. Preserve the installed title, original inputs and saves. No gameplay launch.

[Remix v0.8](knowledge/Native%20installation.md#remix-v0) keeps the
original left panel and replaces only the pause icons. Preserve the diagonal
prompts with wider spacing. The [panel alignment](knowledge/HUD%20and%20frontend.md#widescreen-menus)
passed layout checks and a solo Snow Jam capture. Longer lists remain open.
[Loading fades](knowledge/Known%20behavior.md#loading-screens-and-overlay-labels)
and start gate flags were checked at 1080p with 60 and 144 FPS caps. The
brief dark loading intervals and the World close diagnostic remain.
Artist review and live verification of alternate designs remain open.
Saved video profiles, 4∶3 edges, other aspect ratios, gameplay and Deck checks
remain open. Preserve the private art and original comparison captures.

## Current checkpoint

[Draw, timing and audio repairs](knowledge/Known%20behavior.md#draw-rejection-input-timing-and-sound-recovery)
passed both builds and component checks. The racing stop remains unconfirmed.
[Timed Autoload](knowledge/Replay.md#timed-file-publication) now accepts
validated files with compatible rider bindings. The [computer input](knowledge/Known%20behavior.md#player-input)
and [high-pass filter](knowledge/Known%20behavior.md#software-voice-high-pass-filter)
repairs need owner observation.

## Next checkpoint

Check motion with delayed input, pause and resume, repeated shadow views,
character speech retries and World audio teardown. Test [disposable Replay slots](knowledge/Known%20behavior.md#numbered-replay-saves).
Qualify [low-space handling](knowledge/Implementation%20gaps.md#free-space-and-save-recovery)
with disposable saves, including backup failures and return from Free More Blocks.
Check [extended Replay rejection and retry](knowledge/Known%20behavior.md#extended-replay-validation)
with disposable files, including Save Failed after a rejected capture.
Verify [timed publication](knowledge/Replay.md#timed-file-publication)
with the loaded roster, busy retry, camera controls and exit.

Compare a second race past tick 9,121 at 90 Hz, 1080p, no AA and a 400 FPS
limit. Check `NATIVE_SIM_FAILURE`, moving object exits, shadows, combined
clears and frame intervals against the 3.80 ms median.

Check Snow Jam Look Back and Idle, overrides, return, Lazy and Direction N.
Qualify original class 22 import, re-save and reload with an authentic file.
Trace [player statistics](knowledge/Known%20behavior.md#world-script-player-statistics)
and check interrupted streaming capture.

Check [Snow Jam fireworks](knowledge/Known%20behavior.md#audible-fireworks-without-a-visible-burst)
at the first ramp and after restart. Inspect lights behind scenery, shadows
at a distance and under bridges. Compare the intro and countdown with
143.5 and 143.7 FPS at 90 Hz. Check High and Maximum terrain, 4K up to
400 FPS, pause spacing, resume and countdown shutdown.

Check [Next Event](knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep unsupported cameras and incompatible roster changes
guarded. Preserve the [Replay storage](knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
