# Patch notes

## v0.3.11

### Windows installer and updates

- Choose **SS3X-Recomp → Check for updates** in Start to see the latest stable release and download size. Setup asks before downloading, checks the file size, SHA-256, MSI product and version, then opens Windows Installer.
- Upgrades preserve the desktop shortcut choice and skip the first-install ISO prompt. The setup screens explain how to play, update portable copies and repair an installation.
- Windows executables and the Installed apps entry now use a new multi-resolution icon.

### Upgrading

Close the game and back up your saves first. On Windows, download the MSI manually if you have v0.3.10 or earlier. Run it to upgrade your installation. For a portable game, choose **Update portable copy** in Start and select the folder containing `portable.txt`. Existing game data, settings, saves and artwork stay in place.

On Linux or SteamOS, use **Update Setup** and **Update existing game** as before. This release focuses on Windows installation and leaves gameplay unchanged.

## v0.3.10

### HUD and Windows profiling

- Fixed a Vulkan command buffer reset that could make the race timer and other HUD elements flicker or disappear. The fix preserves draws recorded earlier in the same frame.
- Fixed a Windows profiling slowdown. Large graphics records now use the background writer without forcing a synchronous write on every frame. This affects runs with frame tracing enabled.
- Frame limits, graphics defaults and save formats are unchanged.

### Updating

Close the game and back up your saves first. On Windows, run the new MSI. For a portable copy, skip ISO import and choose **Update portable copy** from the Start menu. On Linux or SteamOS, run the new installer and choose **Update existing game**. Existing game data can be reused.

## v0.3.9

### Windows setup

- Windows x64 now uses a per-user MSI. It adds a Start menu folder, an optional desktop shortcut, repair and uninstall. The game and its save formats are unchanged.
- **New installation** — Run `ss3x-recomp-Setup-Windows-x64.msi`. Import your USA retail Xbox ISO at Finish or open **SS3X-Recomp** later from Start. Allow about 2.2 GiB of free space.
- **Existing portable installation** — Close the game and back up `userdata`. Download the MSI manually. The earlier Windows updater expects an EXE. Clear **Import my Xbox ISO for this PC** at Finish, then choose **Update portable copy** from Start and select the folder containing `portable.txt`. Your data, saves, settings and artwork stay in place.
- **Portable installation on a new drive** — Choose **Create portable copy** from Start and select your ISO and a destination. The copy works independently after MSI removal.

### Security and testing

Microsoft Defender flagged the v0.3.8 Windows setup EXE during download. Leave it blocked. The cause remains unresolved. The Windows build now requires Defender scans of the unpacked runtime and the finished MSI, plus silent installation, repair and removal checks. Both Classic installers are unsigned. Interactive Windows setup and gameplay remain unverified for this release.

### Linux and SteamOS

The Linux installer and update process are unchanged. Existing v0.3.8 Linux players can skip this release.

## v0.3.8

### Conquer the Mountain

- Fixed the crash when accepting a green challenge after a course intro. At 90 Hz physics, Replay recording now restarts cleanly when you retry a challenge or return to free ride.
- With autosave enabled, winning a free ride challenge or collecting a pickup now saves your progress without waiting for a results screen.
- Fixed rapidly flickering wind and mist on Peak 2 after the opening movie.

### Riding and controls

- Smoothed rider and chase camera movement at 90 Hz physics, especially in midair and when landing a spin. An opponent recovering from a crash no longer resets your chase camera.
- Improved frame pacing at high and uncapped frame rates. The game uses more recent rider poses when drawing between physics updates.
- While the game has focus, it checks connected gamepads about once per millisecond and keeps short taps between updates. The actual report rate depends on your controller and connection.

### Updating

Close the game and back up `userdata`. In Setup v0.3.5 or later, choose **Check for updates** and **Update Setup**, or download the new installer directly. Choose **Update existing game** and select the folder containing `portable.txt`. Updating does not require an ISO.

### Testing and known limitations

On Linux at 90 Hz physics, winning **Shoot the Hoops** on Ruthless unlocked **Seek and Slide** after a restart and autosave reload. All 88 challenges passed profile save and restore checks. Full playthroughs of every challenge, native Windows gameplay and Steam Deck Gaming Mode remain unverified for this release.

## v0.3.7

### Conquer the Mountain

- Fixed crashes when using **Transport** after Metro-City, entering the Happiness rival race, advancing heats and restarting from results. Fixed a sound effect that could stop the game partway down Happiness and a camera trigger that could break automatic Replay at the finish.
- Restored course checkboxes and earned checkmarks on the results map. Rival challenges now load the intended opponents. Loading an eligible save can unlock a peak event that stayed locked after a rival win.
- Fixed return stations, Lodge location and first visits to later peaks. Rider awards now use the correct rider’s progress.
- Fixed stalled rival invitations. Opening or deleting a duplicate subject now targets the selected message, and read markers stay with the right messages.
- Fixed a Replay recording conflict that could block a course change at 90 Hz.

### Diagnostics and rendering

- The game now keeps a local crash report in `userdata/crash.log` for supported failures. If you hit a crash, copy the report before trying again and include the game version, course and last action. A normal exit leaves the previous report intact.
- Added Vulkan lighting measurements and experimental spotlight rendering options. The default lighting remains unchanged.

### Updating

Close the game and back up `userdata`. In Setup v0.3.5 or later, choose **Check for updates** and **Update Setup**, or download the new installer directly. Choose **Update existing game** and select the folder containing `portable.txt`. Updating does not require an ISO.

### Testing and known limitations

On Linux at 90 Hz physics, Zoe beat Mac on Happiness and completed the timed Peak 1 Race in **12:31** against **13:20**. All four race checkmarks survived an autosave reload. The successful race crossed into Metro-City between Replay checkpoints. The checkpoint overlap passed a separate input test. Peak 2, Peak 3 and All Mountain still need full runs. Native Windows and Steam Deck Gaming Mode gameplay remain unverified for this version.

## v0.3.6

### Career saves

- Added a shared **Autosave** for career results, purchases, equipment changes, Lodge exit prompts and confirmed career Quit. It saves progress between runs. Keep a manual save for each career you want to retain because playing another career can replace the checkpoint.
- Added up to **32 manual slots**. Use Left and Right to switch pages. To change the defaults, set `autosave` or `manual_slots` under `[storage]` in `userdata/settings.toml`. Turning autosave off leaves your existing checkpoint available to load.
- Career profiles, settings and Replays now use self-contained local files. The game converts verified older port saves after a successful load and retains the originals. Browsing the list leaves saves unchanged.
- Free space and low-storage prompts now use familiar storage units. Save checks account for backup space and filesystem allocation.

### Rendering and input

- Reduced time spent preparing terrain, scenery, rider shadows and menu text. The renderer can prepare more of the next frame while the GPU works and skip scenery strips outside the view.
- Added direct sampling of supported compressed textures with a fallback for unsupported formats. Improved controller servicing during rendering waits.
- Added optional uncapped gameplay for performance testing. Select 240 FPS, turn VSync off and launch with `SSX3_UNCAPPED=1`. The menu still displays 240. Physics stays at your selected 60 or 90 Hz.

### Updating

Close the game and back up `userdata` before updating. In v0.3.5 Setup, choose **Check for updates** and **Update Setup**, or download the new installer directly. Choose **Update existing game** and select the folder containing `portable.txt`. No ISO is needed for an update.

### Known limitations

Brief camera hitches can still occur during rider resets. Performance varies by scene and device. Native Windows and Steam Deck Gaming Mode testing of this version remains open.

## v0.3.5

### Portable installer

- Download this installer once if you have v0.3.4 or earlier. For future versions, choose **Check for updates** and then **Update Setup**. Setup checks the latest stable Classic release from this repository, verifies its size and SHA-256 digest, and reopens.
- To update the game, close it, back up `userdata`, choose **Update existing game** and select the folder containing `portable.txt`. Your game data, saves, settings, artwork and shortcuts stay in place. No ISO is needed for updates.
- The new terminal options are `--check-for-updates` and `--self-update`. Offline installation and `--update` still work without a network connection.

### Career and menus

- Fixed crashes in Transport and when restarting from **Session → Top of run**. Preserved the selected Career rider and Radio BIG after Lodge visits.
- Fixed purchase and save prompts, equipped outfit previews after loading, sold-out gear, attribute previews and cash overflow at the maximum balance.
- Improved widescreen Messages, Lodge and save dialogs. Restored the keyboard selection highlight and corrected Ubertrick Setup prompts.
- Fixed Single Event course selection, **Next Event**, records navigation and Settings overlays. Improved playlist navigation.

### Replay

- Kept playback controls available at the finish and fixed repeated LT and RT checkpoint skips.
- Fixed a crash when exiting after jumping to the final checkpoint. The Replay Menu now shades the full widescreen view.

### Known limitations

Trees can briefly obscure the rider in Launch Time replay cameras. Native Windows and Steam Deck testing remains open.

## v0.3.4

### Update an existing game

Close the game, run the installer for your platform and select **Update existing game**. Choose the folder containing `ss3x-recomp` or `ss3x-recomp.exe` and `portable.txt`, then select **Update**. You can use your existing shortcut afterwards.

- Updates verify the installed game data without asking for the ISO or making another copy of it.
- Setup keeps saves, Replays, settings, artwork and Steam shortcuts in place. Back up `userdata` before updating.
- Setup refuses to update a running game. If an update is interrupted while replacing files, run the same installer again and select the same folder.
- For an unattended update, pass `--update "PATH_TO_GAME_FOLDER"`. New installations still require your own USA retail Xbox ISO.

### Compatibility

The updater supports portable installations made by earlier setup releases. Loose development builds and damaged game packages need a fresh installation. This release changes setup only. Gameplay is unchanged from v0.3.3.

## v0.3.3

### Career and Replay

- The Peak 3 arrival camera now opens on the summit flag after travelling from Peak 1. Snow Jam and Metro-City once again show the course flyover and rider lineup before Career qualifiers.
- Race standings now show all six riders. Shorter names keep scores readable in event previews and results.
- Fixed saving a Replay from Career results and loading it from the main menu. Exiting Replay clears the timeline so you can continue to the next heat.
- Fixed a course entry stall that could occur while the menu music was stopping.

### Graphics and performance

- Restored the size and spread of Snow Jam fireworks and other particle effects that use the same settings.
- Reduced dotted lines across the snow by joining matching terrain edges. A few gray pixels can still appear on Snow Jam.
- Reduced repeated Vulkan draw setup and geometry uploads on Linux. Simplified SSAA downsampling while preserving the original rounding.

### Testing and known limits

On desktop Linux, Snow Jam averaged 231.5 FPS with SSAA in a 60-second sample at 1080p output, 90 Hz physics and a 240 FPS limit. The earlier build averaged 229.1 FPS in the same test. Rider paths and opponents varied, so the small difference may vary between runs.

Linux testing covered fireworks at both physics rates and Career introductions, standings and Replay at 90 Hz. This development preview still needs testing on Steam Deck and native Windows. Back up your saves before upgrading.

## v0.3.2

### Controls

- **LB punches left and RB punches right** on both Default and Pro. Hold the bumper to keep a punch charged when you ride off a jump and land on snow. Handplants take priority at eligible lips.
- You can skip the EA BIG and THX movies with the same controls as the game intro.
- Backing out of Video Settings with B now consumes the button press so it cannot also act on the screen underneath.

### Courses and Replay

- Fixed crashes and stalls when travelling to the Lodge, returning without saving, switching courses and quitting during a course crossing.
- Riding into the yellow question mark at Green Station now opens the FAQ.
- Restored the music in the Conquer the Mountain introduction and the opening seconds of the later peak movies.
- Fixed the Launch Time results loop. The standings stay interactive when automatic Replay starts over. Closing the window during playback also exits cleanly.

### Motion and widescreen menus

- Smoothed rider motion on Happiness and the camera transition from countdown to riding. Reduced repeated shadow rendering during the Snow Jam intro.
- Smoothed the return from grabs and spins and fixed a sideways slide when landing in switch stance.
- Moving scenery such as the plane on Crow's Nest now follows the same timing as the rider and camera.
- Moved widescreen course lists closer to the map and spaced out pause menu icons to keep labels readable.

### Testing and known limits

Linux testing covered entry into all 20 Single Events. Rider and landing checks used both 60 and 90 Hz physics. Both controller presets passed automated checks. In-game testing of the new punches used Default. Pro and handplants at eligible lips still need in-game checks.

This is a development preview. Steam Deck performance, Steam Input after leaving Settings and native Windows gameplay still need hardware testing.
