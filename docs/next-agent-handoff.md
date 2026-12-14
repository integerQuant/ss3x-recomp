# Current handoff

One Main owns Replay, gameplay and integration. Read AGENTS, the
[workflow](active-workflow.md), [checklist](../knowledge/Work%20checklist.md)
and [plan](../knowledge/Development%20plan.md). The owner handles gameplay.
Handle frontend work personally. Menu passes are complete. Preserve media,
saves, installed title, recovery and unrelated sky notes. Local commits only.

## Windows deployment

The [Windows component checks](../knowledge/Windows%20deployment.md) cover
installation, mounted workers, storage, Replay slots, calendar conversion,
display setup and controller discovery offline on Linux and Wine. The
standard title entry cross-compiles and the Windows display component links.
Both Linux targets linked. The full Windows title remains guarded. The owner
deferred the separate legacy startup. Keep standard disc and package support.

[MAD decoding](../knowledge/Windows%20deployment.md#movie-decoding) matched
Linux through two complete movies. Next [W6b](../knowledge/Work%20checklist.md#windows-deployment)
needs [Windows audio submission and playback](../knowledge/Windows%20host%20services.md#audio-and-movies).
Preserve stream origin, accepted frames, device clock, cancellation, drain
and reuse. Verify movie and music timing separately. Hardware presentation
and physical input remain open under W5b.
Keep large scratch data off disk. No game or window launch.

## Native installation

[Native installation](../knowledge/Native%20installation.md) covers private USA import,
host preferences, replacement art and separate native save storage. See the
[remaining scope](../knowledge/Work%20checklist.md#native-installation) for migration
and qualification. Preserve the installed title, original inputs and saves. No gameplay launch.

[Remix v0.8](../knowledge/Native%20installation.md#remix-v0) keeps the
original left panel and replaces only the pause icons. Preserve the diagonal
prompts with wider spacing. The [panel alignment](../knowledge/HUD%20and%20frontend.md#widescreen-menus)
passed layout checks and a solo Snow Jam capture. Longer lists remain open.
[Loading fades](../knowledge/Known%20behavior.md#loading-screens-and-overlay-labels)
and start gate flags were checked at 1080p with 60 and 144 FPS caps. The
brief dark loading intervals and the World close diagnostic remain.
Artist review and live verification of alternate designs remain open.
Saved video profiles, 4∶3 edges, other aspect ratios, gameplay and Deck checks
remain open. Preserve the private art and original comparison captures.

## Current checkpoint

[Draw, timing and audio repairs](../knowledge/Known%20behavior.md#draw-rejection-input-timing-and-sound-recovery)
passed both builds and component checks. The racing stop remains unconfirmed.
[Timed Autoload](../knowledge/Replay.md#timed-file-publication) now accepts
validated files with compatible rider bindings. The [computer input](../knowledge/Known%20behavior.md#player-input)
and [high-pass filter](../knowledge/Known%20behavior.md#software-voice-high-pass-filter)
repairs need owner observation.

## Next checkpoint

Check motion with delayed input, pause and resume, repeated shadow views,
character speech retries and World audio teardown. Test [disposable Replay slots](../knowledge/Known%20behavior.md#numbered-replay-saves).
Qualify [low-space handling](../knowledge/Implementation%20gaps.md#free-space-and-save-recovery)
with disposable saves, including backup failures and return from Free More Blocks.
Check [extended Replay rejection and retry](../knowledge/Known%20behavior.md#extended-replay-validation)
with disposable files, including Save Failed after a rejected capture.
Verify [timed publication](../knowledge/Replay.md#timed-file-publication)
with the loaded roster, busy retry, camera controls and exit.

Compare a second race past tick 9,121 at 90 Hz, 1080p, no AA and a 400 FPS
limit. Check `NATIVE_SIM_FAILURE`, moving object exits, shadows, combined
clears and frame intervals against the 3.80 ms median.

Check Snow Jam Look Back and Idle, overrides, return, Lazy and Direction N.
Qualify original class 22 import, re-save and reload with an authentic file.
Trace [player statistics](../knowledge/Known%20behavior.md#world-script-player-statistics)
and check interrupted streaming capture.

Check [Snow Jam fireworks](../knowledge/Known%20behavior.md#audible-fireworks-without-a-visible-burst)
at the first ramp and after restart. Inspect lights behind scenery, shadows
at a distance and under bridges. Compare the intro and countdown with
143.5 and 143.7 FPS at 90 Hz. Check High and Maximum terrain, 4K up to
400 FPS, pause spacing, resume and countdown shutdown.

Check [Next Event](../knowledge/Known%20behavior.md#next-event-during-results-playback)
after timed playback with moving objects. Confirm a second race and cleanup.
Separately let [automatic Replay](../knowledge/Known%20behavior.md#snow-jam-automatic-replay-camera)
cross tick 3,441 and return to results. Compare flight and landings at both
physics rates. Keep unsupported cameras and incompatible roster changes
guarded. Preserve the [Replay storage](../knowledge/Replay.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
