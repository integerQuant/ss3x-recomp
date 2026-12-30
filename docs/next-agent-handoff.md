# Current handoff

Main owns Replay, gameplay and shared integration. The Windows machine agent
owns Windows deployment and qualification. Read AGENTS, the
[workflow](active-workflow.md), [checklist](knowledge/Work%20checklist.md)
and [plan](knowledge/Development%20plan.md). The owner handles gameplay.
Handle frontend work personally. Preserve media,
saves, installed title, recovery archives and unrelated sky notes. Local commits only.

## Career race

The [middle marker on Ruthless](knowledge/behavior/Career%20race%20transitions.md#chained-challenges-on-ruthless)
offered Seek and Slide after restarting and loading the earned autosave at
90 Hz on Linux. Take the upper route to this marker. Next finish the 14 logs,
reload for stage three and check a Ridge Runner win under T7f5u.

On Linux, [post-Metro-City travel, Happiness and timed Peak 1 Race](knowledge/behavior/Career%20race%20transitions.md)
passed with earned medals. Next check a live course crossing with an
unpublished Replay checkpoint and a heat change with outgoing speech
still active. Preserve crash reports with their matching builds. Leave
the Deck untouched pending owner direction.

[Career inbox checks](knowledge/behavior/Course%20entry%20and%20rider%20timing.md#rival-invitations-and-the-inbox)
covered both disciplines and a ten-rider profile round trip. Black Station
had only FAQ folders. Check duplicate personal messages and later invitations
with earned progress.

## Windows Installer

The [per-user MSI](knowledge/host/Native%20installation.md#windows-installer)
now includes a Start menu update check. The Windows updater verified
the published MSI and a new local package. Native Windows passed the
silent v0.3.9 to v0.3.11 upgrade and the installed update check.
Silent upgrades under Wine preserved both desktop shortcut choices.
Check the [Defender job](build.md#windows-msi),
interactive upgrade, Finish and first-launch ISO selection, cancellation,
portable refresh, repair and removal on a disposable Windows account
under [WL2a](knowledge/Port%20backlog.md#windows-release). Keep the v0.3.8
EXE detection open. No game launch or publication is authorized by this note.
Linux [Setup updates](knowledge/host/Native%20installation.md#update-setup)
still need a SteamOS check.

## Rendering performance

[Windows HUD flicker](knowledge/presentation/Frame%20pacing.md#missing-hud-on-windows)
reproduced on Snow Jam. The focused offscreen redraw and SSAA checks passed
after the command buffer fix. Windows Snow Jam also ran with the
[profiler correction](knowledge/presentation/Frame%20pacing.md#windows-profiler-overhead).
Check the HUD and color on consecutive frames
when another run is authorized. The broader renderer check hit a separate
BC2 color difference of three against a tolerance of two before the fix.

[Opponent recovery](knowledge/behavior/Course%20entry%20and%20rider%20timing.md#opponent-recovery)
keeps the single-player chase view moving on Snow Jam at 90 Hz.
[Chase camera pacing](knowledge/presentation/Frame%20pacing.md#chase-camera-between-updates)
now uses completed rider motion across short gaps in the camera history.
[Uncapped SSAA](knowledge/presentation/Frame%20pacing.md#uncapped-gpu-gaps-and-input-timing)
now uses the latest completed pose pair and combines eligible late draws.
Read the corrected latency tables. Older reports matched the previous bank.
Under PF1k and PF1z check storage ownership before preparing the main
scene while earlier GPU work runs. The [landing correction](knowledge/presentation/Frame%20pacing.md#camera-kick-at-landing)
and [return to a published view](knowledge/presentation/Frame%20pacing.md#returning-to-a-published-camera)
passed on Snow Jam. Check close scenery on the low line through segment 35
under PF1w. Keep the original camera collision and shake response.
The [draw admission close](knowledge/behavior/Cancellation%20and%20shutdown.md#gameplay-window-close)
passed at the original failure boundary. Next check [physical gamepads](knowledge/presentation/Frame%20pacing.md#gamepad-sampling)
under PF1v, steep turns and timing across starts under PF1w. Preserve the
declined contact at segment 57.
Capped and uncapped Metro City timing
remain open under PF1r. Preserve intentional camera cuts and Replay timing. Check any remaining fallback with the
[frame diagnostics](knowledge/presentation/Frame%20time%20analysis.md#frame-time-series-capture).
Both boost types advanced evenly at 120 FPS. For T7f5h establish the
affected course, pickup type and frame cap before another boost run.

The [lighting modernization](knowledge/presentation/Lighting%20modernization.md)
Stages 1–3 (SD49–SD51) are implemented and measured on Linux Snow Jam.
`SSX3_LIGHTING_MODE=beam_depth` cut Snow Jam gate `frag=21` GPU time by 71.9%
(`0.516 → 0.145 ms`) and main GPU batch time by `-0.364..-0.377 ms`
(`+16.7..+17.0 FPS` at 2× SSAA) across alternating pairs while keeping the
reference renderer as default pending explicit owner visual review of matched
stills and moving footage. Stage 3 (`SSX3_LIGHTING_MODE=beam_rate`, `2 × 2`
pipeline fragment shading rate on 2× SSAA) cut beam invocations ~74% further
(-20% total at gates) with clean AA-off fallback, but saved only `-0.010 ms` on
desktop RX 9060 XT (remaining `0.14 ms` is full-resolution depth/blend ROP
bound), so it stays experimental/opt-in pending Steam Deck measurement. Next
checkpoints: matched visual review of `beam_depth` and Stage 4 conservative
projection scissor bounds for racing (`terrain_projected` is `0.453 ms` / 35.1%
of racing GPU). Preserve the reference path and the scene submission boundary before rider shadows. A
separate earlier submission caused a GPU memory fault and was withdrawn. For [uncapped gameplay](knowledge/presentation/Frame%20pacing.md#uncapped-gameplay)
check whether input service changes with the timing of fence waits. Check BC filtering
and fallback on more drivers. Windows needs native checks of [backup staging
and allocation units](knowledge/behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks).
For SD28 repeat Snow Jam in Deck Gaming Mode at matched settings. Compare
draw and clear waits, capture wake-ups, input queue times and compositor
delivery. Native Windows uses the timed waits and needs separate qualification.

Check SSAA resize and brightness repaint separately. For authorized
automated runs on a Steam host use an in-process SDL controller. System-wide virtual input can
activate other applications even with a separate headless display.

## Steam Deck reliability

Check [Replay shutdown](knowledge/replay/Replay%20UI.md#exiting-at-the-finish)
during the results transition and at standings. The saved 60 Hz finish
passed on Linux. Compare Launch Time Web-cam near the tunnel and Mid-cam
on the cliffside approach on Xbox before adjusting camera clearance.

The next menu check is [Single Event results and Settings](knowledge/behavior/Presentation%20and%20audio%20fixes.md#single-event-results-and-settings)
with Steam Input. Verify that B on Save Records returns to standings without
opening storage and that Revert leaves the main menu responsive.

The owner requested local Linux testing of the Deck reports. See
[course entry, Lodge and rider timing](knowledge/behavior/Course%20entry%20and%20rider%20timing.md)
for verified routes and limitations. Check Steam Input after Settings,
the two Happiness physics rates and Snow Jam wall frame times on a Deck.

The [Lodge](knowledge/behavior/Course%20entry%20and%20rider%20timing.md#career-profiles-in-the-lodge)
and [keyboard](knowledge/behavior/Input%20and%20pause%20fixes.md#on-screen-keyboard)
passed a local Griff session. Check both on Deck with existing progress.

[Lodge purchases](knowledge/behavior/Course%20entry%20and%20rider%20timing.md#lodge-purchases-after-restart)
and Session → Top of run passed on Linux at 90 Hz before and after a full
restart. [Sold-out gear and attribute previews](knowledge/behavior/Course%20entry%20and%20rider%20timing.md#sold-out-gear-and-attribute-previews)
passed on desktop Linux at 60 Hz. Check the same flow on Deck with a
copied save and compare [Ubertrick Setup](knowledge/input/Controller%20mappings.md#ubertrick-setup)
with actual grabs on both presets under Steam Input.

[Career purchases and playlist navigation](knowledge/behavior/Presentation%20and%20audio%20fixes.md#career-purchases-and-playlist-navigation)
passed Linux checks at 60 Hz. Both [Lodge exits](knowledge/behavior/Presentation%20and%20audio%20fixes.md#declining-the-lodge)
returned to full-height riding. Check 16:10 and listen to the playlist
previews on Deck.

The [Message Center](knowledge/presentation/HUD%20and%20frontend.md#message-center)
passed Linux FAQ checks at 16:10 and 16:9. Check the earned-message
prompts with career progress on Deck.

All 20 Single Events reached riding at 90 FPS on Linux using a fresh
profile on Peak 1 and a separate all-peaks save on Peaks 2 and 3.
All seven affected countdowns passed locally. Launch Time kept results
through a Replay wrap, returned to Press Start on confirmed Quit and
passed a separate window close during playback. All [three peak intros](knowledge/behavior/Presentation%20and%20audio%20fixes.md#conquer-the-mountain-intro)
played with music and passed A skips on Linux. The Green Station FAQ
matched Xemu. [Rider motion and spin recovery](knowledge/behavior/Racing%20and%20Replay%20fixes.md#spin-recovery-and-rider-stutter)
and [switch landings](knowledge/behavior/Racing%20and%20Replay%20fixes.md#sideways-slide-at-touchdown)
passed locally at both rates. The [Crow's Nest plane](knowledge/behavior/Racing%20and%20Replay%20fixes.md#plane-stutter-on-crows-nest)
moved smoothly on Linux. Check board travel at touchdown and other moving props on Deck.
[Held punches](knowledge/behavior/Input%20and%20pause%20fixes.md#held-punches)
survived snow contact on Default. Check Pro and handplant priority at a lip.
[Quit during a course crossing](knowledge/behavior/Input%20and%20pause%20fixes.md#quitting-during-a-course-crossing)
returned to Press Start without saving at 60 Hz. The [Crow's Nest chain](knowledge/behavior/Racing%20and%20Replay%20fixes.md#chained-uber-tricks)
passed on Default at both rates on Linux. Check Pro and short-jump timing.

[Course scripts](knowledge/behavior/Presentation%20and%20audio%20fixes.md#conquer-the-mountain-intro)
now reload on travel. At 90 Hz on Linux the Peak 3 camera cleared the
summit and both Snow Jam and Metro-City played their Career introductions
through to racing. Xemu supplied the Peak 3 and Snow Jam references.
Check other event gates and paired challenge prompts separately, then
complete the later peaks with earned progress. No further launch or release
is authorized by this note.

## Portable setup

The [ss3x-recomp installers](knowledge/host/Native%20installation.md#portable-setup)
include the standings and World changes from PR #10. [Installer CI](build.md#continuous-integration)
builds Classic packages from source. Use the [build steps](build.md#portable-setup-previews)
for local candidates with optional artwork.
Public builds use Classic only. Keep Remix and its setup font private.
Linux setup can request a non-Steam shortcut after successful installation.
Check the actual SteamOS library entry and Gaming Mode launch under
[L5](knowledge/Port%20backlog.md#release-preparation).
The portable wizard reached Play on Arch and under Wine. Next, check
file selection, keyboard navigation and cancellation as a standard user
on SteamOS Desktop Mode. Verify
offline relocation, Play, settings and saves only with owner-authorized
gameplay and disposable data. [In-place updates](knowledge/host/Native%20installation.md#update-an-existing-game)
passed command-line checks on Linux and under Wine. Check folder selection
and interrupted updates on a Deck and Windows. Keep media repair under L2.

## Repository organization

The [source map](knowledge/Architecture.md#code-map) covers game, platform,
runtime and harness paths, including profile, Replay and course restart
ownership. Keep Windows edits on the new paths. Use the [build reference](build.md)
for a fresh cross build. Package entry points stay unchanged.

All ten Linux targets built after the moves and audio cleanup. The title,
lifecycle harness and audio test linked after the service split and final
filename change. [Source checks](build.md#continuous-integration) cover
the shared game list, standalone Linux builds, Python tests and docs.
Review the [organization changes](knowledge/Port%20backlog.md#repository-organization)
together before integration. Preserve the remaining uncalled operations
pending work on audio and Replay.

## Windows deployment

The Windows machine agent takes over from `v0.2.0`. See the
[verified scope](knowledge/host/Windows%20deployment.md) and
[diagnostics instructions](../packaging/windows/DIAGNOSTICS.txt).
Next [W7c and W8c](knowledge/Work%20checklist.md#windows-deployment)
cover native counters, hardware and clean installation with disposable data.
Legacy multi-file startup stays deferred. No further game launches authorized.

The [Snow Jam quarter](knowledge/behavior/Host%20and%20installation%20fixes.md#windows-4k-pacing)
averaged 292.45 FPS at the former 300 FPS limit with 4K internal rendering.
The opening 12% averaged 293.30 FPS. Short duplicate requests fell to zero.
Two gaps over 12 ms coincided with empty camera history. The owner accepted
the measured performance and chose a 240 FPS ceiling across resolutions.
Version 11 profiles set to 300 or 400 load at 240. Lower limits are unchanged.
Offline checks covered preference migration, fixed clocks, camera history
during busy resets and real controller changes, and all three Windows builds.
The effect on live timing is unknown.

World retirement and cleanup reported errors despite a clean process exit.
Follow W7j and the separate out-of-date swapchain error on minimize.
Audible clipping and intermittent visual artifacts still need live verification.

## Native installation

[Native installation](knowledge/host/Native%20installation.md) covers private USA import,
host preferences, replacement art and separate native save storage. See the
[remaining scope](knowledge/Work%20checklist.md#native-installation) for migration
and qualification. Preserve the installed title, original inputs and saves. No gameplay launch.

[Remix v0.8](knowledge/host/Native%20installation.md#remix-v0) keeps the
original left panel and replaces only the pause icons. Preserve the diagonal
prompts with wider spacing. The [panel alignment](knowledge/presentation/HUD%20and%20frontend.md#widescreen-menus)
passed layout checks and a seven-action Career capture at 1280 × 800.
Check six actions and revisit the shorter Snow Jam list at 1080p.
[Loading fades](knowledge/behavior/Scene%20and%20menu%20fixes.md#loading-screens-and-overlay-labels)
and start gate flags were checked at 1080p with 60 and 144 FPS caps. The
brief dark loading intervals and the World close diagnostic remain.
Artist review and live verification of alternate designs remain open.
Saved video profiles, 4∶3 edges, other aspect ratios, gameplay and Deck checks
remain open. Preserve the private art and original comparison captures.

## Current checkpoint

[Career results](knowledge/gameplay/Gameplay%20status.md#career-results) reached
standings, Next Heat and a new profile save and reload on Linux at 90 Hz.
[Save Replay](knowledge/replay/Replay%20UI.md#save-replay-failure) wrote two
separate slots. Live playback returned to results and a loaded file returned
to Press Start.

[Draw, timing and audio repairs](knowledge/behavior/Presentation%20and%20audio%20fixes.md#draw-rejection-input-timing-and-sound-recovery)
passed both builds and component checks. Two consecutive [Snow Jam races](knowledge/gameplay/Gameplay%20status.md#consecutive-snow-jam-races)
finished at 90 Hz with Next Event between them. Automatic Replay passed
tick 3,441 and confirmed Quit returned to Press Start.
[Timed Autoload](knowledge/replay/File%20publication%20and%20playback.md#timed-file-publication) now accepts
validated files with compatible rider bindings. The [computer input](knowledge/behavior/Input%20and%20pause%20fixes.md#player-input)
and [high-pass filter](knowledge/behavior/Save%20and%20playback%20fixes.md#software-voice-high-pass-filter)
repairs need owner observation.

## Next checkpoint

Check [automatic port save conversion](knowledge/behavior/Save%20and%20playback%20fixes.md#local-save-conversion)
on Windows and SteamOS with disposable originals. Include failed publication,
restart and a new gameplay checkpoint. Linux verified menu conversion and
new manual saves. Keep signed Xbox files separate.

Verify podium rewards and unlocks after reloading a disposable
[career autosave](knowledge/behavior/Save%20and%20playback%20fixes.md#career-autosave-and-manual-slots).
Linux covered both Crow’s Nest qualifier heats. Check Windows and SteamOS
with existing profiles and manual slot 32. Check remaining event gates and investigate the [dotted line on
Snow Jam](knowledge/presentation/Terrain%20rendering.md#evidence-and-remaining-work).
Check motion with delayed input, pause and resume, repeated shadow views,
character speech retries and World audio teardown. Check Replay overwrite
and cancellation with disposable slots.
Qualify [low-space handling](knowledge/Implementation%20gaps.md#free-space-and-save-recovery)
with disposable saves, including backup failures and return from Free More Blocks.
Check [extended Replay rejection and retry](knowledge/behavior/Save%20and%20playback%20fixes.md#extended-replay-validation)
with disposable files, including Save Failed after a rejected capture.
Verify [timed publication](knowledge/replay/File%20publication%20and%20playback.md#timed-file-publication)
with busy retry and camera controls.

Compare GPU work and fence waits with the same 1080p setup and limit.
Check moving object exits and shadows on hardware.

Check Snow Jam Look Back and Idle, overrides, return, Lazy and Direction N.
Qualify original class 22 import, re-save and reload with an authentic file.
Trace [player statistics](knowledge/behavior/Racing%20and%20Replay%20fixes.md#world-script-player-statistics)
and check interrupted streaming capture.

[Snow Jam fireworks](knowledge/behavior/Scene%20and%20menu%20fixes.md#audible-fireworks-without-a-visible-burst)
appeared at the second orange ramp on entry and restart at both rates on Linux.
Check audio alignment and shared particle effects on hardware.
Inspect lights behind scenery, shadows
at a distance and under bridges. Compare the intro and countdown with
143.5 and 143.7 FPS at 90 Hz. Check High and Maximum terrain, 4K up to
240 FPS, pause spacing, resume and countdown shutdown.

Identify the active [automatic Replay camera](knowledge/behavior/Racing%20and%20Replay%20fixes.md#snow-jam-automatic-replay-camera) at each trigger. Compare flight and landings at both
physics rates. Keep unsupported cameras and incompatible roster changes
guarded. Preserve the [Replay storage](knowledge/replay/Recording%20and%20storage.md#replay-storage)
guideline of 2–6 MiB. See L1 for host library differences.
