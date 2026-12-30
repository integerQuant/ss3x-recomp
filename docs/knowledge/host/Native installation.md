# Native installation

A new installation requires a USA retail Xbox ISO. Updates reuse the installed data. The installer creates the private game package locally. No separate XBE, EEPROM or signing key is needed.

## Windows Installer

Microsoft Defender reported a severe Trojan detection during a
download of the v0.3.8 Windows setup EXE. Leave the file blocked. The cause
is still under investigation. The new [WiX package](../../../packaging/windows/msi/Package.wxs)
is unsigned and awaits [native Windows qualification](../Port%20backlog.md#windows-release).

The Windows x64 package `ss3x-recomp-Setup-Windows-x64.msi` installs for the
current user in `%LOCALAPPDATA%\ss3x-recomp`. It creates a Start menu folder
and offers an optional desktop shortcut. Leave **Import my Xbox ISO for this PC**
checked on Finish or open **SS3X-Recomp** from Start later. Select your own
USA retail Xbox `.iso` or `.xiso` and allow about 2.2 GiB for game data.
The [setup manager](../../../packaging/windows/msi/manager_windows.go)
checks the imported package before saving it as `data\ssx3.pak`.
Cancelling the import leaves setup installed. Open the shortcut to try again.

Close the game before maintenance. Run a newer MSI to upgrade, or use
Windows Installer to repair or uninstall. Imported data, optional artwork
and the saves, replays and settings under `%LOCALAPPDATA%\SSX3` stay on disk.
In builds with **Check for updates**, open that shortcut in the SS3X-Recomp
Start menu folder. Setup displays both versions and the download size.
Confirm to download the MSI and open Windows Installer. You can cancel
before installation. The game does not check for updates at launch.

Setup keeps verified installers in `%LOCALAPPDATA%\SS3X-Recomp Updates`.
It rechecks the file before reuse. If a cached file has changed, move it
aside and retry. For v0.3.10 or older, download a newer MSI manually.
The Windows portable wizard's **Open MSI** button leaves the original
wizard in place.

For a standalone folder, use **Create portable copy** in the Start menu
and select the ISO and parent folder. To keep an existing portable install,
skip the ISO step at Finish and choose **Update portable copy**. Select the
folder containing `portable.txt`. This reuses its game data and preserves
`userdata` and mods. The copy works independently of the installed MSI.

Silent installation, upgrade from an older test MSI, repair, removal and
both ISO import paths passed under Wine. The portable update retained
the imported package and settings. [CI](../../build.md#windows-msi) checks
the installer without media, including Defender scans and silent maintenance
on Windows. The updated MSI also passed a silent upgrade from v0.3.9 under Wine
with the desktop shortcut both enabled and disabled. Repair restored a
missing file and removal preserved sample data, saves and mods.
A silent native Windows upgrade from v0.3.9 to a local v0.3.11 build
preserved the package, settings and disabled desktop shortcut. All four
Start menu shortcuts and the installed update check passed. The profile
had no existing saves. Interactive import and cancellation remain open.

## Portable setup

The [v0.3.11 installers](https://github.com/integerQuant/ss3x-recomp/releases/tag/v0.3.11)
are unsigned Classic builds. They contain no game package, Remix art or
remastered font. Keep [custom builds](../../build.md#portable-setup-previews)
with private artwork local. Check your download against `SHA256SUMS` with
`sha256sum` on Linux or `Get-FileHash` in PowerShell.

| System | Run once | Play after setup |
| --- | --- | --- |
| Windows x64 | [See Windows Installer](#windows-installer) | `ss3x-recomp.exe` |
| Arch Linux or SteamOS x64 | `ss3x-recomp-Setup-Linux-x64.run` | `ss3x-recomp` |

### Update Setup

On Linux, keep Setup in a writable folder.
Use that button on the welcome screen to see the latest stable Classic
release for your platform. Confirm **Update Setup** to download it.
The wizard replaces itself and reopens. Select **Update existing game**
to apply the new runtime to a portable folder. The two actions are separate.
The v0.3.4 and earlier installers need a manual download to get this feature.

- `--check-for-updates` checks the version without downloading an installer.
- `--self-update` saves the newer installer and prints its path. It does
  not launch the wizard or touch a game folder.
- Private Remix builds save a versioned Classic installer alongside the
  original. An existing file at that destination blocks replacement.
- Offline installation, verification and game updates still work without
  a release check. A cancelled or failed download leaves Setup in place.

The [release client](../../../packaging/setup/releases.go) trusts the
[project's releases](https://github.com/integerQuant/ss3x-recomp/releases)
over HTTPS. It accepts only a newer stable `vX.Y.Z` tag and the exact
platform asset. The download must match the length and SHA-256 digest
in GitHub's [release metadata](https://docs.github.com/en/rest/releases/assets).
Only GitHub's release asset host can receive a download redirect.
Linux checks the archive before replacement. The [Windows updater](../../../packaging/setup/msi_windows.go)
also checks the MSI product name, upgrade code and product version.
These checks rely on GitHub
and the repository's release permissions. There is no independent publisher
signature.

On Linux, Setup renames the verified file into place.

### Update an existing game

Close the game and back up `userdata`. Choose **Update existing game** on
the first page. Select the game folder containing `portable.txt` and press
**Update**. The command-line equivalent is `--update "PATH_TO_GAME_FOLDER"`.
Choose the installer for the installed platform. The update keeps your
current artwork even when the installer includes other artwork. It leaves
the game path and existing Steam shortcut unchanged.

The [updater](../../../packaging/setup/update.go) holds the same instance
lock as the game. It stages the runtime on the destination volume and
runs the bundled importer in verification mode on `data/ssx3.pak`.
It never imports another copy. It replaces only the files supplied for
the runtime and writes `ss3x-install.json` with their hashes, platform
and version. It preserves the portable marker, `userdata`, game data and mods.
Setup moves the old executable aside first and publishes the new one last.
If replacement fails, setup rolls back. After an interruption during the
swap, rerun the same installer and select the same folder to restore the
previous files before retrying. Recovery retains the interrupted staging
files in a hidden recovery directory. Use a new installation for damaged
game data or a development build without a portable marker.

Linux checks covered updating a private v0.3.1 installation with artwork.
Wine checks covered v0.3.3 on Windows. Both preserved the package and user
files and replaced a damaged executable on a repeat update. Linux also
refused a held lock and invalid game data. Automated checks simulated an
interruption at each file move in a small update.

### New installation

On SteamOS, use Desktop Mode. Enable execute permission on the Linux download
and have Zenity or KDialog available for browsing. In the
[setup wizard](../../../packaging/setup/wizard.go), choose your USA retail
Xbox disc image (`.iso` or `.xiso`), then a writable parent directory. Leave roughly
2.2 GiB free. Select Classic or opt into Remix when included. Setup creates
a new `ss3x-recomp` directory and offers to play. Linux needs SDL2, libpng16,
zlib and PulseAudio or a compatible server. Both targets need Vulkan drivers.

On Linux, **Add to Steam** is off by default on the Location page. Open the
native Steam client and sign in before enabling it. After installation,
[setup](../../../packaging/setup/steam_linux.go) sends Steam the absolute
path of the game executable. Check your library for `ss3x-recomp`. Steam
handles the shortcut and setup cannot confirm it appeared. A failed request
leaves the game installed. Use **Retry Steam** or add the executable manually
as a non-Steam game. Update the shortcut if you move the folder.

For unattended installation pass `--media GAME.iso --dest NEW_FOLDER` to name
the final folder directly and skip the Play prompt. Linux also accepts
`--add-to-steam`. A failed request prints a warning and keeps the successful
installation. Only private builds with artwork support `--remix`.
The [installer](../../../packaging/setup/install.go) checks the Xbox volume
header and imports game data to staging on the destination volume. It verifies the package, portable
configuration and style with the native checker before publishing the folder.
It removes the importer and checker from the player copy. Cancellation before
publication discards staging. New installations refuse existing destinations.

Keep the whole folder together, including `portable.txt`, `data/ssx3.pak`,
`userdata/`, runtime libraries and any `mods/remix/`. Close the game before
moving it. The installer and the original image can stay in storage.

The Classic release candidates imported the USA ISO from the command line
on Arch and under Wine. Private wizards also imported the ISO with Remix
and reached the Play screen. Both imports matched the reference package byte for byte.
Both rejected existing packages even if renamed to `.iso`. The Arch command
line also passed Classic import, cancellation and existing folder checks.
Earlier offline checks covered relocation and game library resolution with
Steam Linux Runtime 4. Native Windows, Steam Deck, KDialog, graphical
cancellation and launching the game remain open.

## Developer media paths

The standalone native tools still use generated packages for verification
and direct title launches.

- Place a supported XISO beside `ssx3_native_title` or pass its path directly. The title checks the USA executable fingerprint and the 105 expected file paths and sizes. Import and offline verification also compare the complete file contents against the USA retail digest. A single matching disc in that directory is enough. When there are several, pass a path.
- Run `ssx3_import GAME.iso data/ssx3.pak` once in a directory with a writable `data/` folder. Keep the resulting file and title together. The importer reads back its output before publishing it and refuses to replace an existing file. The original disc can stay in storage. Use `ssx3_import --verify data/ssx3.pak` to check the entire package again.

For a build-time import, add `-DSSX3_XISO=/absolute/path/to/GAME.iso` when configuring the native build, then build the `ssx3_package` target. The private output is under `private/` in the build directory. Use a fresh output for another disc. The package contains the original game files and selected data sections. Keep it private and outside source control. A normal install includes the programs and any selected replacement art.

With no explicit argument the title checks `data/ssx3.pak`, `ssx3.pak`, `game.xiso.iso` and `inputs/game.xiso.iso` beside the executable before scanning adjacent ISO files. It then checks a saved path and can use kdialog or zenity. Pass `--check` for offline media, data, configuration and artwork checks. This initializes the settings directory and exits before creating a window.

## Replacement artwork

Use the following relative paths in `assets/` beside the executable. Individual files in `mods/` take precedence. Configure `SSX3_ART_DIR` with a folder containing your own `startup/` and `fonts/` folders to include the supported filenames at install or package time. Reconfigure after adding files. Unchanged entries fall back to local media.

| Relative path | Logical pixels | Content |
| --- | --- | --- |
| `startup/load.png` | 32 × 32 | Loading icon |
| `startup/eng0.png`, `fre0.png`, `ger0.png`, `spa0.png` | 128 × 128 each | English, French, German and Spanish loading labels |
| `fonts/fefont.png` | 512 × 512 | Menus |
| `fonts/hudfont.png` | 256 × 256 | HUD |
| `fonts/error.png` | 256 × 256 | Error display |

Use transparent PNGs at the logical size or an integer multiple up to 4096 × 4096. Keep padding, glyph positions and proportions. A PNG changes pixels only. To replace glyph layout and metrics too, supply a matching uncompressed `.ffn` with the same base name. Dimensions then follow the new font. Invalid replacements stop loading with an error. The original art stays available as a private fallback.

The AI defaults are numeric. Other tables mix scores with names, events with text, texture references with course records and pointers to trick-name fragments. The [title data reader](../../../src/game/media/title_data.c) resolves these references at import or load time. Embedded loading images and the error font contain real pixels. Menu and HUD fonts come from disc files.

## Remix v0

Place the private `mods/remix/` folder beside a matching executable. Pass
`--remix` for prebuilt PNGs or `--classic` to bypass replacement artwork.
Setup saves `interface_style = "classic"` or `interface_style = "remix"`
under `[video]` in `userdata/settings.toml`. Flags override that setting for
one process. Without a setting or flag, existing startup and font overrides
work as before. Remix uses original font metrics and keeps separate startup
image overrides. The in-game switch remains open.

[Artwork loading](../../../src/platform/common/art.c) checks `mods/` before
`assets/`. Each filename ends in a hyphen and the lowercase SHA-256 of the
original input, followed by `.png`. The prefix identifies a slot.

| Directory below `remix/` | Prefix | Digest input |
| --- | --- | --- |
| `fonts/` | `fefont` or `hudfont` | Original FFN file |
| `ui/` | Zero-based page, at least two decimal digits | Entire expanded XSH collection |
| `skies/` | Decimal static texture ID | Kind 9 payload without its record header |

Each UI page can use 4×, 8× or 16× the original resolution. Both axes must
use the same factor. Fonts and skies stay at 4×. Each axis is limited to
4096 pixels. Missing or malformed Remix images keep the original pixels.
UI and sky replacements apply to single-level textures. The [texture table](../../../src/game/rendering/textures/texture_table.c)
keeps logical dimensions and CPU samples while Vulkan receives the larger
level. Upload, reader lifetime and retirement use the existing selector owner.
GPU failures still propagate. Fonts retain original advances, offsets and UVs.
Pack all UI regions offline, including padding and uncovered original art.
Keep private sheets outside source control.

The v0.2 preview adds three review SVGs on five dedicated 2048 × 2048
pages. It renders the vectors at 16× and downsamples to 8× with Lanczos
and premultiplied alpha. Other vectors retain the 8× to 4× path.

| Review artwork | Export size | Placements |
| --- | --- | --- |
| Menu mountain | 2040 × 1744 | 2 |
| Orange 3 | 1448 × 1304 | 3 |
| White wordmark | 728 × 344 | 3 |

The v0.3 preview uses a 1522 × 1033 transparent ImageGen edit of the supplied
511 × 347 icy title, fitted into the 2044 × 1388 slot. The 171 completed
entries, 43 review designs and title occupy 490 placements on 29 UI pages.
Review designs still need artist approval. Three alternate pages offer the
other Toys and Glass designs. Two glyph sheets cover 238 glyphs. The supplied
HUD examples illustrate combinations of individual sprites. The 45 sky
textures include five caps. The main set totals 308 MiB if decoded together.

Interpolate retained original sprites within their own rectangles on mixed pages.
The supplied controller PNG needs its own alpha cutoff to remove residual
background between the grips.

In v0.4 the A, B, X and Y icons each have four transparent pixels of padding
on every side of their 80 × 80 slots. All four affected pages use the same
inset. Recompute the controller guide filename when repacking its page.

Remix v0.6 adds a private pause sheet at
`mods/remix/ui/pause-<digest>.png`. Use the SHA-256 of the expanded
`data/ui/ov` XSH, the same digest used for its UI replacements. Export
`Artwork/Pause.svg` at 4096 × 2048 and downsample with premultiplied alpha
to 2048 × 1024. The top two rows contain eight 256-pixel tiles each for
normal and selected actions. The lower rows each start with a 1536 × 256
background retained for v0.6 compatibility. The v0.7 preview reads only
the top two rows and still has 77 main sheets. Classic and packs without
this page retain the original animated icons.

For adjusted callouts put `<sha256>.guides` beside the UI PNG. Hash the decoded
RGBA8 page in row order. The eight-byte header contains ASCII `SSXG` and a
little-endian 32-bit version of 1. Each 16-byte record gives the little-endian
32-bit screen ID and node ID, then four pairs of signed byte offsets in vertex
order. Offsets are in local UI units before scaling. The texture owner accepts
up to 64 distinct records. Missing or malformed files leave the original guides
in place. Classic skips the replacement pages and their guides.

The offline loader decoded all 76 main and three alternate sheets with
matching RGBA hashes. Missing, malformed and incorrectly sized replacements
fell back to original art. The v0.5 desktop frontend opened both fonts, nine
UI pages and the matching guide file. The 1920 × 1080 check covered the icy
title, [widescreen menus](../presentation/HUD%20and%20frontend.md#widescreen-menus), Default
controller settings and character selection. Alternate designs were checked
offline only.

The first 1280 × 960 pass reached event selection. A fresh 1920 × 1080
pass covered Default and Pro controller settings and character selection.
See [presentation corrections](../behavior/Presentation%20and%20audio%20fixes.md#remix-presentation).
The HUD Options inset is an existing reference image. Race HUD, skies, SU,
performance, live switching and Deck use remain unverified.

## Settings and saves

The default directory is `$XDG_DATA_HOME/SSX3` or `~/.local/share/SSX3`. Create `portable.txt` beside the executable or pass `--portable` for `userdata/` beside it. A lock protects each root. Moving the entire root while the title is closed preserves settings, saves and replays.

- `settings.toml` accepts language `"auto"`, `"en"`, `"fr"`, `"de"` or `"es"`, output `"stereo"` or `"mono"`, rumble `true` or `false` and `backup_count` from 0 through 32. Edit the generated fields while the game is closed.
- Under `[storage]`, `autosave = true` enables [career checkpoints](../behavior/Save%20and%20playback%20fixes.md#career-autosave-and-manual-slots). Set it to `false` to stop career checkpoints. Conversion on load is independent. `manual_slots = 32` controls the number of manual destinations from 1 through 32. Both defaults also apply when the keys are absent. The Load menu keeps existing higher slots available.
- `video.conf` holds video preferences. Initial geometry comes from SDL when supported. The OS supplies local time and daylight saving rules. An optional SDL2 `gamecontrollerdb.txt` supplies controller mappings.
- `saves/` holds profiles and game options. `replays/` holds Replays. New slots contain a single `Save.ss3x` with the slot name, game data and a SHA-256 checksum. Keep the slot folder when moving a save.
- Load an earlier port save normally. [Automatic conversion](../behavior/Save%20and%20playback%20fixes.md#local-save-conversion) adds `Save.ss3x` after a successful load, including startup autoload. The game then uses the new file. The old `Data.ssx`, its backups and Xbox metadata and preview stay in place at their original progress. Older builds cannot read later progress from the new file.
- The default keeps five earlier versions of the modern file, with `Save.ss3x.bak1` the newest. To recover, close the game, copy the entire slot to a safe location outside the save tree and copy the chosen backup over `Save.ss3x`. To return to the pre-conversion copy, move the modern file and its backups outside the slot and leave the old files together. The next successful load converts that copy again. Deleted slots move to `.recovery/` in their respective directory.
- The legacy explicit disc, executable, EEPROM and save-directory invocation retains signed storage. Keep original signed saves separate. The native footer differs and the title does not silently migrate them.

## Verification scope

The optimized Debug title, importer and lifecycle harness compile. Both import routes produced identical packages from the local USA image. Offline checks covered the direct disc and package paths, portable and user roots, the three fonts, five startup images, doubled PNG sizes and invalid replacements. Truncation, payload corruption and attempted overwrites were rejected. Temporary native storage passed checksum, overwrite, backup rotation, cancellation, recovery and replay separation checks. The signed Replay storage component also passed. The higher-resolution checks cover decoding and dimensions only. See [Linux save menu coverage](../behavior/Save%20and%20playback%20fixes.md#local-save-conversion). Windows and SteamOS still need conversion and restart checks.
