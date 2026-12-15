#!/usr/bin/env bash
set -euo pipefail
archive=$(realpath "${1:?Supply the pinned FFmpeg source archive}")
output=$(realpath -m "${2:?Supply a new build directory}")
if [[ -n ${SSX3_STEAM_LIBM:-} ]]; then
  SSX3_STEAM_LIBM=$(realpath -e "$SSX3_STEAM_LIBM")
fi
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
digest=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["windows_movie"]["sha256"])' "$root/dependencies.lock.json")
printf '%s  %s\n' "$digest" "$archive" | sha256sum --check -
mkdir "$output"
cd "$output"
tar -xJf "$archive" --strip-components=1
./configure --prefix=/usr --disable-all --disable-autodetect --disable-network --disable-doc \
  --enable-avcodec --enable-avutil --enable-decoder=eamad --enable-shared --disable-static \
  --disable-debug --disable-programs --disable-iconv --disable-symver
if [[ -n ${SSX3_STEAM_LIBM:-} ]]; then
  test -f "$SSX3_STEAM_LIBM"
  mkdir ssx3-libm
  ln -s "$SSX3_STEAM_LIBM" ssx3-libm/libm.so
  printf '\nLDFLAGS += -L$(CURDIR)/ssx3-libm\n' >> ffbuild/config.mak
fi
make -j4
make DESTDIR="$output/runtime" install
sed -i 's|^prefix=/usr$|prefix=${pcfiledir}/../..|; s|^libdir=/usr/lib$|libdir=${prefix}/lib|; s|^includedir=/usr/include$|includedir=${prefix}/include|' runtime/usr/lib/pkgconfig/libav{codec,util}.pc
