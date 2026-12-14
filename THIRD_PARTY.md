# Licenses and attribution

The existing integration is licensed **GPL-2.0-or-later**; the unchanged GPLv2
text is in [LICENSE](LICENSE). This does not license EA's game, executable,
music, movies or assets. Supply the supported USA game privately. Existing
source notices are retained. No game data or generated original game C is tracked.

## Native dependencies

- **miniaudio 0.11.26**, official commit
  `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6`,
  <https://github.com/mackron/miniaudio/tree/0.11.26>.
  Public domain or MIT No Attribution. Source and original LICENSE stay external;
  the build patches a private copy for actual Pulse submission. Only low-level
  device playback is used; the game mixer/effects are authored separately.
- **FFmpeg/libavcodec/libavutil** supplies the MAD decoder. Implementation is not
  copied into this repo. The preserved local FFmpeg n9.0.2 build (libavcodec63.1.102,
  libavutil61.1.102) enables GPL and version3; it is **not LGPL-only**.
  The [Windows recipe](scripts/windows_movie.py) uses the pinned FFmpeg 9.1
  release, shared avcodec and avutil, with only the EA MAD decoder enabled.
  The build checks that GPL, version3 and nonfree options are off and keeps
  the upstream license, configuration and notices with the external prefix.
  Review the actual linked libraries, matching source and build instructions
  before distribution. See
  <https://ffmpeg.org/legal.html>. No redistribution approval is implied here.
- **SDL2, Vulkan loader/headers/tools, OpenSSL, CMake, Python, Ninja and the host
  compiler** retain their own licenses. Dependency sources/binaries and private
  SDK packages remain outside Git with their original notices.

The [Windows startup dependencies](dependencies.lock.json) include the SDL2
2.32.10 runtime DLL and statically linked libpng 1.6.59 and zlib 1.4. Keep the
SDL2, libpng and zlib notices with the external inputs and include them in the
distribution review along with OpenSSL and the compiler and threading runtimes.

## Reconstruction/reference provenance

The historical toolkit pin remains xboxrecomp
`6f55eaa29d369860c950f442649e23ca86a3c275` (MIT), with the public Tricky patches
from reindance/ssx-tricky-recomp
`18545275f08180bd6c7bad68f9748c2754a61bec` (GPL-2.0-or-later).
These are reference tools, not the fresh native title's execution architecture.
No foreign PAL addresses/hooks/generated code or renderer replacement are adopted.

Previous attribution, dependency pins, patch provenance and upstream-review
records remain in the preserved local archives. Their locations belong in the
ignored `.local/context/` recovery index. The retained DSP notice is
[licenses/dsp56300.txt](licenses/dsp56300.txt); no DSP interpreter is selected by
this native build. Archived availability does not establish linked implementation.
