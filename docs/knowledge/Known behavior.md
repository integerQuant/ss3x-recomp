# Known behavior and corrections

Owner directive, 2026-12-03: all bug fixes are authorized when documented and
reversible, including gameplay fixes. Record the original behavior, defect, change
and evidence; preserve original inputs and a Git path to revert. Unknown behavior
still requires investigation before removing its guard.

## Corrections by subject

- [Windows MSI update checks](host/Native%20installation.md#windows-installer) now use the MSI release asset. The old Windows wizard looked for an EXE and could not apply MSI releases.
- [Windows profiler overhead](presentation/Frame%20pacing.md#windows-profiler-overhead)
- [Missing HUD and late draws on Windows](presentation/Frame%20pacing.md#missing-hud-on-windows)
- [Command bank timing and uncapped rider motion](presentation/Frame%20pacing.md#uncapped-gpu-gaps-and-input-timing)
- [Draw scheduling and input latency](presentation/Frame%20pacing.md#scheduling-draws-before-presentation)
- [Chase camera between updates](presentation/Frame%20pacing.md#chase-camera-between-updates), [midair corrections](presentation/Frame%20pacing.md#returning-to-a-published-camera) and [the kick at landing](presentation/Frame%20pacing.md#camera-kick-at-landing)
- [Gamepad sampling and short taps](presentation/Frame%20pacing.md#gamepad-sampling)
- [Input timing and camera history](presentation/Frame%20pacing.md#input-to-rider-pose) and [Snow Jam contact](behavior/Course%20entry%20and%20rider%20timing.md#segment-57-contact)
- [Opponent recovery and board detachment](behavior/Course%20entry%20and%20rider%20timing.md#opponent-recovery)
- [Boost pickups and uneven rider motion](behavior/Course%20entry%20and%20rider%20timing.md#boost-pickups)
- [Green challenge markers](behavior/Career%20race%20transitions.md#green-challenge-markers), [saved unlocks](behavior/Career%20race%20transitions.md#chained-challenges-on-ruthless) and [Peak 2 wind and mist](behavior/Career%20race%20transitions.md#peak-2-wind-and-mist)
- [Rival invitations and inbox corrections](behavior/Course%20entry%20and%20rider%20timing.md#rival-invitations-and-the-inbox)
- [Widescreen Message Center](presentation/HUD%20and%20frontend.md#message-center)
- [Career visits, return stations and trophy ownership](behavior/Course%20entry%20and%20rider%20timing.md#career-visits-and-return-stations) and [local crash reports](behavior/Course%20entry%20and%20rider%20timing.md#local-crash-reports)
- [Course entry, Lodge and rider timing](behavior/Course%20entry%20and%20rider%20timing.md), including [post-Metro-City crashes](behavior/Career%20race%20transitions.md) and [career race selection and rival unlocks](behavior/Course%20entry%20and%20rider%20timing.md#career-race-after-metro-city)
- [Host and installation fixes](behavior/Host%20and%20installation%20fixes.md)
- [Presentation and audio fixes](behavior/Presentation%20and%20audio%20fixes.md)
- [Save and playback fixes](behavior/Save%20and%20playback%20fixes.md), including [automatic conversion](behavior/Save%20and%20playback%20fixes.md#local-save-conversion) and [career autosave](behavior/Save%20and%20playback%20fixes.md#career-autosave-and-manual-slots)
- [Racing and Replay fixes](behavior/Racing%20and%20Replay%20fixes.md)
- [Scene and menu fixes](behavior/Scene%20and%20menu%20fixes.md)
- [Authorized corrections](behavior/Authorized%20corrections.md)
- [Cancellation and shutdown](behavior/Cancellation%20and%20shutdown.md)
- [Preparing rider shadows while earlier draws run](presentation/Frame%20pacing.md#overlap-before-rider-shadows)
- [Compressed texture sampling, draw preparation and input timing](presentation/Frame%20pacing.md#compressed-textures-and-draw-preparation)
- [Backup rotation and space estimates](behavior/Save%20and%20playback%20fixes.md#save-space-and-free-more-blocks)
- [Indexed archive lookup and batched text](host/Xbox%20dependencies%20and%20performance.md#4-batch-adjacent-text-draws)
- [Independent recording, shadow submission and input during draw preparation](presentation/Frame%20pacing.md#independent-recording-and-shadow-submission)
- [Overlapping frame preparation and controller wake-up](presentation/Frame%20pacing.md#overlap-and-controller-wake-up)
- [Shadow submission and input scheduling](presentation/Frame%20pacing.md#shadow-submission-and-input-scheduling)
- [Input and pause fixes](behavior/Input%20and%20pause%20fixes.md)

## v0.3.5 work

- [Setup updates from stable releases](host/Native%20installation.md#update-setup)
- [Widescreen Message Center](presentation/HUD%20and%20frontend.md#message-center)

- [Exit Replay crash at the final checkpoint](replay/Replay%20UI.md#exiting-at-the-finish) and [widescreen Replay Menu](replay/Replay%20UI.md#replay-menu-backdrop)
- [Replay hanging at the finish](behavior/Course%20entry%20and%20rider%20timing.md#launch-time-results) and [LT and RT skips](replay/Seek%20and%20recovery.md#skipping-between-checkpoints)
- [Next Event, records navigation, save prompts and Settings](behavior/Presentation%20and%20audio%20fixes.md#single-event-results-and-settings)
- [Transport crash, goal lists and Single Event selection](behavior/Presentation%20and%20audio%20fixes.md#transport-and-single-event-navigation)

- [Career purchases and playlist navigation](behavior/Presentation%20and%20audio%20fixes.md#career-purchases-and-playlist-navigation)
- [Full-height riding after declining the Lodge](behavior/Presentation%20and%20audio%20fixes.md#declining-the-lodge)

- [Sold-out gear, attribute previews and widescreen dialogs](behavior/Course%20entry%20and%20rider%20timing.md#sold-out-gear-and-attribute-previews)
- [Ubertrick Setup prompts and controller labels](input/Controller%20mappings.md#ubertrick-setup)
- [Lodge purchases, save dialogs and Session restarts](behavior/Course%20entry%20and%20rider%20timing.md#lodge-purchases-after-restart)
- [Career rider and radio after a Lodge visit](behavior/Course%20entry%20and%20rider%20timing.md#career-profiles-in-the-lodge)
- [Selected key on the on-screen keyboard](behavior/Input%20and%20pause%20fixes.md#on-screen-keyboard)

## v0.3.4 work

- [Update portable games without reimporting the ISO](host/Native%20installation.md#update-an-existing-game)

## v0.3.3 work

- [Snow Jam draw costs and SSAA output](presentation/Frame%20pacing.md#snow-jam-at-1080p-with-ssaa)
- [Saving and leaving Replay](replay/Replay%20UI.md#save-replay-failure)
- [Loading a saved Replay before the first focus update](behavior/Save%20and%20playback%20fixes.md#timed-replay-loading)
- [Crow's Nest standings and rider labels](behavior/Racing%20and%20Replay%20fixes.md#final-standings)
- [Sparse terrain pixels on Snow Jam](presentation/Terrain%20rendering.md#evidence-and-remaining-work)
- [Music shutdown during course entry](behavior/Presentation%20and%20audio%20fixes.md#starting-a-course-while-music-is-closing)
- [Crow's Nest chained Über tricks](behavior/Racing%20and%20Replay%20fixes.md#chained-uber-tricks)
- [Missing Snow Jam fireworks](behavior/Scene%20and%20menu%20fixes.md#audible-fireworks-without-a-visible-burst)

## Preserve or investigate

| Behavior | Decision |
| --- | --- |
| Script function-map keys ignore function index | Preserve original key equality/hash behavior |
| Missing course timing produces unsigned/wrapped timeout behavior | Preserve; use the correct authored event/course in production |
| Competition penalty lookup exceeds its five entries | Preserve backed reads; retain the guard beyond real backing |
| AI missing-jump-marker output is unwritten | Correct absence handling under the owner’s documented bug-fix authorization; see Player input below |
| Stream monitor speech names overwrite adjacent fields | Preserve meaningful original effects within established native bounds |
| Original landing normalization can receive zero velocity | Preserve arithmetic; fix missing native production causes, not physics by guess |
| Sound stream-volume gate | Its original clear/set producers and consumer are already connected; the old unconverted-producer comment is stale |
| WScript native 82 | Preserve the empty result: every initialized original mode handler uses a no-op body |
| Final visual terrain detail | Replace the discarded-patch placeholder with the original deferred effect and retained native patch/cache loans. Bound the unchecked original queue at 512 with explicit overflow failure; preserve original eligibility independently of PC geometry presets. Implementation is reviewed, production-title compiled and CPU loan-qualified; visual/runtime parity remains open. See [world detail](presentation/Desktop%20controls%20and%20world%20detail.md#world-detail) |
| Morph stream lifetime | Mesh commands previously selected mutable active morph buffers during execution. Producers now sample initialized weights and retain copied computed vertices through actual command retirement. Source review, title/lifecycle builds and CPU numeric lifetime/publication checks passed; authored animation recovery and GPU behavior remain open. See [morph ownership](gameplay/Pose%20and%20trail%20history.md#morph-publications-and-queued-geometry) |
| Skeletal pose lifetime | Primary/secondary drawing previously read mutable pose arrays. Draw now borrows immutable published matrices with per-Scene lifetime identity; allocation failure retains the prior complete pose. Source review, title/lifecycle builds and numeric lifetime checks passed; asset/GPU behavior remains unqualified. See [skeletal poses](gameplay/Pose%20and%20trail%20history.md#retained-skeletal-poses) |
| Queued BoardTrail geometry | Native commands retained mutable Player arrays and rebuilt index banks. Commands now own immutable per-draw geometry/index snapshots; original fade/pass order stays unchanged. Source review and title/lifecycle compilation passed; visual/GPU behavior remains unqualified. See [trail ownership](gameplay/Pose%20and%20trail%20history.md#immutable-trail-commands) |
| Timed Replay buffer reset | The original native reset checked for exactly 80 KiB and rejected the 256 KiB timed working allocation. Reset now admits both known capacities and restores the standard write limit. The isolated input delivery check passed in `.local/context/replay-timed-seek-20261211`. |
| Contacts across owned Player steps | Retail's single latest-contact slot cannot retain several completed native physics steps. Preserve within-step selection and route sealed contacts across riders by actual completed-step/roster receipts with real loans, explicit delivery/cancel and Replay guards. Source review, title/lifecycle compilation and CPU receipt references passed; nonempty callbacks and full world/rate scheduling remain open. See [contact retention](gameplay/Input%20and%20contact%20timing.md#input-observations-and-contact-retention) |
| Native loading source transport | Size CPU result slots from the permitted source-image limit so high-resolution frames survive loading/transition transport; preserve queue ownership and actual allocation failures. See [anti-aliasing](presentation/Anti-aliasing.md#anti-aliasing) |
| Message-center nonzero request | The identified original producer writes zero, reset/consumption writes the sentinel; no nonzero writer was found, so retain admission limits |
| Script observer replacement | Original selection excludes active handlers; do not infer required preemption from a native ownership guard |
