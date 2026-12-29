set -euo pipefail
platform=$1
root="$RUNNER_TEMP/setup"
export SSX3_NATIVE_BUILD_DIR="$root/build"
export SSX3_NATIVE_REPORTS_DIR="$root/reports"
export SSX3_NATIVE_VALIDATION_LOCK="$root/validation.lock"
export PATH="/usr/lib/llvm-18/bin:$PATH"
python3 -B .github/installer-deps.py "$platform" "$root"
mkdir "$root/out"
archive="$root/ffmpeg.tar.xz"
media="$root/media"
package=()
if [[ $platform == windows ]]; then
  export SSX3_UCRT64_ROOT="$root/ucrt64"
  python3 -B scripts/windows_movie.py "$archive" "$media"
  options=(-DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/WindowsUCRT64.cmake"
           -DCMAKE_STRIP="$(command -v llvm-strip)"
           -DOpenSSL_DIR="$SSX3_UCRT64_ROOT/lib/cmake/OpenSSL" -DSSX3_FFMPEG_ROOT="$media")
else
  bash scripts/linux_movie.sh "$archive" "$media"
  export PKG_CONFIG_PATH="$media/runtime/usr/lib/pkgconfig"
  options=(-DSSX3_MINIAUDIO_DIR="$root/miniaudio" -DSSX3_VULKAN_HOST_DECLARATION="$root/vulkan.json"
           -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON '-DCMAKE_INSTALL_RPATH=$ORIGIN/lib')
  package=(--linux-ffmpeg "$media" --linux-crypto "$(pkg-config --variable=libdir libcrypto)/libcrypto.so.3")
fi
flock "$SSX3_NATIVE_VALIDATION_LOCK" cmake -S . -G Ninja -B "$SSX3_NATIVE_BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Debug -DSSX3_DEBUG_PROBE_OPTIMIZE=ON -DBUILD_TESTING=OFF "${options[@]}"
for target in ssx3_native_title ssx3_check; do
  name="${target//_/-}"
  if ! python3 -B scripts/validate_native.py --name "$name" --target "$target" --build-only --timeout 1800; then
    tail -100 "$SSX3_NATIVE_REPORTS_DIR/$name.build.log"
    exit 1
  fi
done
if [[ ${GITHUB_REF_TYPE:-} == tag ]]; then
  package+=(--release-tag "$GITHUB_REF_NAME")
fi
if [[ $platform == windows ]]; then
  flock "$SSX3_NATIVE_VALIDATION_LOCK" python3 -B scripts/windows_msi.py \
    --build "$SSX3_NATIVE_BUILD_DIR" --ffmpeg-archive "$archive" --output "$root/msi" "${package[@]}"
  exit 0
fi
flock "$SSX3_NATIVE_VALIDATION_LOCK" python3 -B scripts/portable_setup.py \
  --platform "$platform" --build "$SSX3_NATIVE_BUILD_DIR" --output-dir "$root/out" \
  --ffmpeg-archive "$archive" "${package[@]}"
cd "$root/out"
python3 - ss3x-recomp-Setup-* <<'PYTHON'
import sys
import zipfile

with zipfile.ZipFile(sys.argv[1]) as setup:
    for entry in setup.namelist():
        name = entry.lower()
        if name.startswith(('mods/', 'setup/', 'data/', 'userdata/')) or name.endswith(
                ('.iso', '.xiso', '.xbe', '.pak', '.ttf', '.png', '.guides')):
            raise SystemExit(f'Unexpected file in Classic setup: {entry}')
    if damaged := setup.testzip():
        raise SystemExit(f'Damaged installer entry: {damaged}')
PYTHON
if [[ $platform == linux ]]; then
  ./ss3x-recomp-Setup-Linux-x64.run --verify
fi
sha256sum ss3x-recomp-Setup-* > SHA256SUMS
