SSX3 for Windows x64
Private development preview

This build targets Windows 10 or later on x64. Native hardware qualification
is pending. Keep this preview private. No game media, saves or keys are
included. Use your own USA retail Xbox disc image in XISO format or a
verified ssx3.pak from this port.

Extract the whole SSX3 folder to a new location before use. Leave the DLLs
beside the executables. For play, use a working default audio output and
a current graphics driver with the Vulkan loader, VK_EXT_surface_maintenance1
and VK_EXT_swapchain_maintenance1 with the swapchain maintenance feature.

Offline checks

Open Command Prompt in the extracted folder. Substitute your real media path.
This checks the disc and configuration without starting the game.

    ssx3_check.exe --portable "D:\Games\game.xiso.iso"

To create a private package, choose a new file with enough free space.
If you already have a package, skip the import.

    ssx3_import.exe "D:\Games\game.xiso.iso" ssx3.pak
    ssx3_import.exe --verify ssx3.pak
    ssx3_check.exe --portable ssx3.pak

Game and save locations

SSX3.exe accepts one disc or package path. It also looks for data\ssx3.pak,
ssx3.pak or game.xiso.iso relative to the program. Legacy multi-file startup
is unavailable. The default settings and saves live in %LOCALAPPDATA%\SSX3.
For an isolated preview use a fresh writable directory and run

    SSX3.exe --portable ssx3.pak

Portable mode uses userdata beside the program. An empty portable.txt file
in the same folder selects it for future launches. Preserve userdata, custom
art and media separately before changing versions or removing the folder.
Use a fresh directory for each preview and keep your previous build intact.

Build information

SHA256SUMS lists the files in this folder. See LICENSE, THIRD_PARTY.md and
licenses for notices. This build uses shared FFmpeg 9.1 libraries with the
EA MAD decoder. The exact source archive is in sources. See dependencies.lock.json
for toolchain inputs. On Linux with the pinned UCRT64 prefix exported as
SSX3_UCRT64_ROOT, Python 3.12+, LLVM tools, LLD, GNU Make and NASM, run

    python3 scripts/windows_movie.py sources/ffmpeg-9.1.tar.xz ffmpeg-build

The rebuilt DLLs are in ffmpeg-build/bin. Keep the pair together.
