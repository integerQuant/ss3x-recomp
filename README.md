# SSX3 native port

Native x64 reconstruction of the USA Xbox game, using Vulkan exclusively.
The port is incomplete. A full game session remains unverified.

## Play the Classic preview

### Windows x64

Download the [v0.3.11 Windows MSI](https://github.com/integerQuant/ss3x-recomp/releases/download/v0.3.11/ss3x-recomp-Setup-Windows-x64.msi).
Use your own USA retail Xbox ISO at Finish or on first launch. Allow about
2.2 GiB free. For an existing portable game, skip import and choose
**Update portable copy** from Start. See [Windows setup](docs/knowledge/host/Native%20installation.md#windows-installer)
for the full steps.

To upgrade from v0.3.10 or earlier, download the MSI manually. After upgrading, choose
**SS3X-Recomp → Check for updates** from Start to get a verified MSI.

Microsoft Defender flagged the v0.3.8 Windows setup EXE during download.
Leave that EXE blocked. The cause remains unresolved.

### Arch Linux and SteamOS x64

**Already installed?** Close the game, back up `userdata`, open the [v0.3.11 Linux installer](https://github.com/integerQuant/ss3x-recomp/releases/tag/v0.3.11)
and choose **Update existing game**. Pick the folder containing `portable.txt`
and confirm **Update**. Your game data, saves, settings, artwork and shortcuts
stay in place. No ISO is needed for [updates](docs/release-notes.md#v0311).

Setup v0.3.5 and later can get new releases through **Check for updates**
and **Update Setup**. If you have v0.3.4 or earlier, download v0.3.11 manually
to get [installer updates](docs/knowledge/host/Native%20installation.md#update-setup).

Download the [ss3x-recomp Linux installer](https://github.com/integerQuant/ss3x-recomp/releases/latest).
For a new installation, supply your own USA retail
Xbox disc image (`.iso` or `.xiso`) and choose a writable location with
about 2.2 GiB free. The unsigned installers include no game data or Remix art.

On Linux, use Desktop Mode and run the following from the download folder.
The setup wizard needs SDL2 and either Zenity or KDialog. To add a shortcut,
open Steam, sign in and check **Add to Steam** when choosing the install
folder. Look for `ss3x-recomp` in your non-Steam games after installation.

```sh
chmod +x ss3x-recomp-Setup-Linux-x64.run
./ss3x-recomp-Setup-Linux-x64.run
```

After setup, run `ss3x-recomp`.
Keep the folder together and back up `userdata` before moving it.
See [portable setup](docs/knowledge/host/Native%20installation.md#portable-setup)
for runtime requirements and offline installation.

## Getting started

- [Native installation](docs/knowledge/host/Native%20installation.md) covers private USA
  disc images, packages, replacement art, settings and saves.
- [Windows x64](docs/knowledge/host/Windows%20deployment.md) is a development preview.
  The title and lifecycle harness cross-build. Offline checks passed under Wine.
  Native Windows hardware qualification remains open.
- [Build instructions](docs/build.md) cover Linux, Windows cross
  builds, packaging and offline diagnostics.
- [Source map](docs/knowledge/Architecture.md#code-map) links the main systems to
  their entry points. The [knowledge vault](docs/knowledge/Home.md) contains
  subsystem notes and the [port status](docs/knowledge/Port%20status.md).

Supply your own USA game media. The repository contains source and documentation.

## Development

Read [AGENTS](AGENTS.md) and the [current handoff](docs/next-agent-handoff.md)
before changing the port. Review complete production dependencies before
verification. See the [workflow](docs/active-workflow.md) and
[production checkpoints](docs/knowledge/Development%20plan.md). Track completed/current
work in the [checklist](docs/knowledge/Work%20checklist.md), and foreseeable work in the
[backlog](docs/knowledge/Port%20backlog.md).

## Build reference

Requires C11, CMake, Ninja, Python, SDL2, Vulkan, shader tools, FFmpeg, libpng, OpenSSL
and platform audio support. Linux uses patched miniaudio with PulseAudio.
Windows uses WASAPI. Portable requirements and source pins are in
[dependencies.lock.json](dependencies.lock.json).
No guest-code generation is required.

Machine setup belongs in the ignored `.local/context/` directory. It holds the
local environment, Vulkan SDK declaration, input locations and recovery/evidence
index. Supply your own local configuration when cloning.
See the [native reference](docs/build.md) for the configuration interface.
Documentation changes do not require a build or game launch.

## Repository

`src/game` contains game code. The [platform layer](src/platform) holds shared
host adapters and Linux and Windows implementations. The [runtime](src/runtime)
contains rendering, audio and movie backends. [NativeTitle.cmake](cmake/NativeTitle.cmake) assembles the
executables and services. [NativeTitleSources.cmake](cmake/NativeTitleSources.cmake)
orders the [game sources by subsystem](cmake/title). Native harnesses live in
`tests/native`. The frame analysis tests require Matplotlib. Run the Python checks with
`python3 -B -m unittest discover -s tests`. [Source checks](docs/build.md#continuous-integration)
also validate the game source list, build standalone Linux targets and check the documentation.

Open [docs/knowledge](docs/knowledge) as an Obsidian vault. It uses ordinary
Markdown links and needs no plugins. To preview the full documentation,
install [the documentation dependencies](requirements-docs.txt) in a virtual
environment and run `mkdocs serve` from the root. The preview links to source
files on GitHub at the checked-out revision.

Original media, credentials, tooling, builds, saves and raw evidence stay outside Git.
[Repository boundaries](docs/repository-layout.md) and
[attribution](THIRD_PARTY.md) describe what belongs in the source tree.
