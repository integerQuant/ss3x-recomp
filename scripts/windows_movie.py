import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile


def prepare(archive, destination):
    lock = json.loads((Path(__file__).resolve().parents[1] / 'dependencies.lock.json').read_text())
    root = Path(os.environ['SSX3_UCRT64_ROOT']).resolve(strict=True)
    runtime = root / 'lib/gcc/x86_64-w64-mingw32' / lock['windows_import']['gcc_runtime']
    if not (runtime / 'libgcc.a').is_file():
        raise ValueError('Missing pinned UCRT64 runtime')
    if destination.exists():
        raise FileExistsError(destination)
    with tempfile.TemporaryDirectory(prefix='ssx3-movie-') as scratch:
        with archive.open('rb') as src:
            if hashlib.file_digest(src, 'sha256').hexdigest() != lock['windows_movie']['sha256']:
                raise ValueError('Wrong FFmpeg source archive')
            src.seek(0)
            with tarfile.open(fileobj=src, mode='r:xz') as tar:
                tar.extractall(scratch, filter='data')
        source = Path(scratch) / 'ffmpeg-9.1'
        sysroot = Path('../ucrt64')
        (source / sysroot).symlink_to(root, target_is_directory=True)
        flags = ['--prefix=/ffmpeg', '--enable-cross-compile', '--target-os=mingw32', '--arch=x86_64',
                 '--cc=clang', '--ar=llvm-ar', '--nm=llvm-nm', '--strip=llvm-strip',
                 '--windres=llvm-windres', '--sysroot=' + str(sysroot),
                 '--extra-cflags=--target=x86_64-w64-windows-gnu',
                 '--extra-ldflags=--target=x86_64-w64-windows-gnu -fuse-ld=lld -static-libgcc -L' + str(sysroot / runtime.relative_to(root)),
                 '--disable-all', '--disable-autodetect', '--disable-network', '--disable-iconv',
                 '--disable-doc', '--disable-debug', '--disable-programs', '--disable-static',
                 '--enable-shared', '--enable-avcodec', '--enable-avutil', '--enable-decoder=eamad']
        subprocess.run(['./configure', *flags], cwd=source, check=True)
        config = (source / 'config.h').read_text().splitlines()
        components = (source / 'config_components.h').read_text().splitlines()
        if any(f'#define CONFIG_{name} 0' not in config for name in ('GPL', 'VERSION3', 'NONFREE')):
            raise ValueError('Unexpected FFmpeg license configuration')
        if '#define CONFIG_EAMAD_DECODER 1' not in components:
            raise ValueError('Missing EA MAD decoder')
        subprocess.run(['make', '-j4', 'install', 'DESTDIR=' + scratch, 'DLLTOOL=llvm-dlltool',
                        'WINDRES=llvm-windres -I' + str(sysroot / 'include')], cwd=source, check=True)
        prefix = Path(scratch) / 'ffmpeg'
        for path in ('bin/avcodec-63.dll', 'bin/avutil-61.dll', 'lib/libavcodec.dll.a', 'lib/libavutil.dll.a',
                     'include/libavcodec/avcodec.h', 'include/libavutil/pixfmt.h'):
            if not (prefix / path).is_file():
                raise FileNotFoundError(path)
        for path in ('COPYING.LGPLv2.1', 'LICENSE.md', 'config.h', 'config_components.h'):
            shutil.copyfile(source / path, prefix / path)
        shutil.copytree(prefix, destination)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('archive', type=Path)
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    prepare(args.archive, args.destination)
