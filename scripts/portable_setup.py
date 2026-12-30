import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

import windows_package

ROOT = Path(__file__).resolve().parents[1]
SETUP = ROOT / 'packaging/setup'
PRODUCT = 'ss3x-recomp'
FRONTEND_FONT = 'Artwork/type/fefont/fefont-v3.ttf'
REMIX = re.compile(r'mods/remix/(?:fonts/(?:fefont|hudfont)|skies/[0-9]+|ui/(?:[0-9]{2,}|pause))-[0-9a-f]{64}\.png|mods/remix/ui/[0-9a-f]{64}\.guides')


def artwork(root):
    files = {}
    for line in (root / 'SHA256SUMS').read_text().splitlines():
        digest, _, name = line.partition('  ')
        if name == FRONTEND_FONT:
            key = 'setup/fefont-v3.ttf'
        elif name.startswith('mods/remix/'):
            if not REMIX.fullmatch(name):
                raise ValueError(f'Invalid Remix entry {name}')
            key = name
        else:
            continue
        if key in files:
            raise ValueError(f'Invalid Remix entry {name}')
        path = root / name
        if path.resolve() != path or not path.is_file() or windows_package.digest(path) != digest:
            raise ValueError(f'Remix verification failed for {name}')
        files[key] = path
    if 'setup/fefont-v3.ttf' not in files:
        raise ValueError('Missing remastered frontend font')
    if not all(any(name.startswith('mods/remix/' + group) for name in files)
               for group in ('ui/', 'fonts/fefont-', 'fonts/hudfont-', 'skies/')):
        raise ValueError('Incomplete Remix pack')
    return files


def linux_files(build, cache, ffmpeg, crypto, archive, stage):
    if not ffmpeg or not crypto:
        raise ValueError('Supply --linux-ffmpeg and --linux-crypto')
    if cache['SSX3_XISO'] or cache['SSX3_ART_DIR'] or cache['CMAKE_BUILD_TYPE'] != 'Debug':
        raise ValueError('Use an optimized Debug build without private install inputs')
    if not crypto.samefile(cache['pkgcfg_lib_SSX3_NATIVE_CRYPTO_crypto']):
        raise ValueError('Supply the libcrypto.so.3 used to link the Linux build')
    notice = Path('/usr/share/licenses/openssl-3/LICENSE.txt')
    if not notice.exists():
        notice = Path('/usr/share/doc/libssl-dev/copyright')
    files = {'lib/libcrypto.so.3': crypto,
             'licenses/OpenSSL.txt': notice,
             'licenses/miniaudio.txt': Path(cache['SSX3_MINIAUDIO_DIR']) / 'LICENSE',
             'sources/ffmpeg-9.1.tar.xz': archive,
             'scripts/linux_movie.sh': ROOT / 'scripts/linux_movie.sh'}
    for name in ('LICENSE', 'THIRD_PARTY.md', 'licenses/dsp56300.txt', 'dependencies.lock.json'):
        files[name] = ROOT / name
    for name in ('COPYING.LGPLv2.1', 'LICENSE.md', 'config.h', 'config_components.h'):
        files['licenses/ffmpeg/' + name] = ffmpeg / name
    for name in ('libavcodec.so.63', 'libavutil.so.61'):
        files['lib/' + name] = ffmpeg / 'runtime/usr/lib' / name
    for source, name in [('ssx3_native_title', 'SSX3'), ('ssx3_import', 'ssx3_import'),
                         ('ssx3_check', 'ssx3_check')]:
        files[name] = stage / name
        subprocess.run([cache['CMAKE_STRIP'], '-o', files[name], build / source], check=True)
    system = {'libm.so.6', 'libc.so.6', 'libSDL2-2.0.so.0', 'libvulkan.so.1',
              'libpng16.so.16', 'libz.so.1', 'ld-linux-x86-64.so.2'}
    bundled = {Path(name).name for name in files if name.startswith('lib/')}
    needed = set()
    for name, path in files.items():
        if name not in ('SSX3', 'ssx3_import', 'ssx3_check') and not name.startswith('lib/'):
            continue
        info = subprocess.check_output(['readelf', '-h', '-d', '-V', path],
                                       env={**os.environ, 'LC_ALL': 'C'}, text=True)
        if 'Advanced Micro Devices X86-64' not in info:
            raise ValueError(f'Expected an x64 ELF file for {name}')
        if name.startswith('lib/') and f'[{Path(name).name}]' not in info:
            raise ValueError(f'Unexpected shared library identity for {name}')
        if '/' not in name and not re.search(r'\((?:RUNPATH|RPATH)\).*\[\$ORIGIN/lib\]', info):
            raise ValueError(f'{name} requires a relative library path')
        if any(tuple(map(int, v.split('.'))) > (2, 38) for v in re.findall(r'GLIBC_([0-9.]+)', info)):
            raise ValueError(f'{name} requires a newer glibc than the Steam runtime baseline')
        needed.update(re.findall(r'\(NEEDED\).*?\[(.*?)\]', info))
    if needed - system != bundled:
        raise ValueError(f'Check library closure: {(needed - system) ^ bundled}')
    return files


def windows_resources(builder):
    shutil.copyfile(SETUP / 'app.manifest', builder / 'app.manifest')
    shutil.copyfile(ROOT / 'packaging/windows/ss3x.ico', builder / 'ss3x.ico')
    (builder / 'manifest.rc').write_text('1 24 "app.manifest"\n1 ICON "ss3x.ico"\n')
    subprocess.run(['llvm-windres', '-i', 'manifest.rc', '-o', 'app_windows_amd64.syso',
                    '-O', 'coff', '--target=pe-x86-64'], cwd=builder, check=True)


def windows_files(build, archive, stage):
    preview = stage / 'preview.zip'
    windows_package.package(build, preview, archive)
    with zipfile.ZipFile(preview) as source:
        source.extractall(stage)
    return {name: path for path in (stage / 'SSX3').rglob('*') if path.is_file()
            and (name := path.relative_to(stage / 'SSX3').as_posix()) not in ('README.txt', 'SHA256SUMS')}


def package(args):
    if args.release_tag and not re.fullmatch(r'v(?:0|[1-9][0-9]{0,8})(?:\.(?:0|[1-9][0-9]{0,8})){2}', args.release_tag):
        raise ValueError('Expected a stable vX.Y.Z release tag')
    build = args.build.resolve()
    cache = dict(re.findall(r'^([A-Za-z0-9_]+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(), re.M))
    if cache['SSX3_DEBUG_PROBE_OPTIMIZE'] != 'ON':
        raise ValueError('Expected optimized Debug binaries')
    archive = args.ffmpeg_archive.resolve()
    if windows_package.digest(archive) != json.loads((ROOT / 'dependencies.lock.json').read_text())['windows_movie']['sha256']:
        raise ValueError('Unexpected FFmpeg source archive')
    windows = args.platform == 'windows'
    name = PRODUCT + ('-Setup-Windows-x64.exe' if windows else '-Setup-Linux-x64.run')
    output = args.output_dir.resolve() / name
    if output.exists():
        raise FileExistsError(output)
    go_env = {**os.environ, 'GOOS': args.platform, 'GOARCH': 'amd64', 'GOAMD64': 'v1', 'CGO_ENABLED': '0',
              'GOFLAGS': '', 'GOENV': 'off', 'GOWORK': 'off', 'GOPROXY': 'off', 'GOTOOLCHAIN': 'local'}
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)
        files = windows_files(build, archive, stage) if windows else linux_files(
            build, cache, args.linux_ffmpeg, args.linux_crypto, archive, stage)
        suffix = '.exe' if windows else ''
        files[PRODUCT + suffix] = files.pop('SSX3' + suffix)
        if args.remix_root:
            files.update(artwork(args.remix_root.resolve()))
        files['README.txt'] = SETUP / 'README.txt'
        go = Path(subprocess.check_output(['go', 'env', 'GOROOT'], text=True, env=go_env).strip())
        files['licenses/Go.txt'] = go / 'LICENSE' if (go / 'LICENSE').exists() else Path('/usr/share/licenses/go/LICENSE')
        for module in ('github.com/ebitengine/purego', 'golang.org/x/image', 'golang.org/x/text'):
            directory = subprocess.check_output(['go', 'list', '-m', '-f', '{{.Dir}}', module],
                                                text=True, env=go_env, cwd=SETUP).strip()
            if not directory:
                raise ValueError('Run go mod download in packaging/setup before packaging')
            files['licenses/' + module.split('/')[-1] + '.txt'] = Path(directory) / 'LICENSE'
            if module == 'golang.org/x/image':
                files['licenses/GoFonts.txt'] = Path(directory) / 'font/gofont/ttfs/README'
        payload = stage / 'payload.zip'
        with zipfile.ZipFile(payload, 'x', zipfile.ZIP_DEFLATED) as bundle:
            for key, path in sorted(files.items()):
                data = path.read_bytes()
                if not data or b'/home/' in data or os.fsencode(build) in data:
                    raise ValueError(f'Empty file or private path in {key}')
                method = zipfile.ZIP_STORED if key.endswith(('.xz', '.png')) else zipfile.ZIP_DEFLATED
                bundle.writestr(zipfile.ZipInfo(key), data, compress_type=method)
        digest = windows_package.digest(payload)
        flags = f'-s -w -X main.payloadHash={digest} -X main.payloadSize={payload.stat().st_size}'
        if args.release_tag:
            flags += f' -X main.release={args.release_tag[1:]}'
        builder = stage / 'builder'
        builder.mkdir()
        for path in [SETUP / 'go.mod', SETUP / 'go.sum', *SETUP.glob('*.go')]:
            if not path.name.endswith('_test.go'):
                shutil.copyfile(path, builder / path.name)
        if windows:
            flags += ' -H=windowsgui'
            windows_resources(builder)
        binary = stage / name
        subprocess.run(['go', 'build', '-mod=readonly', '-trimpath', '-buildvcs=false', '-ldflags', flags,
                        '-o', binary, '.'], cwd=builder, check=True, env=go_env)
        with binary.open('ab') as target, payload.open('rb') as source:
            shutil.copyfileobj(source, target)
        binary.chmod(0o755)
        os.link(binary, output)
    print(f'{windows_package.digest(output)}  {output.name}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--release-tag', help='Stable release tag to embed in the installer and game receipt')
    parser.add_argument('--platform', required=True, choices=('windows', 'linux'))
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--ffmpeg-archive', type=Path, required=True)
    parser.add_argument('--linux-ffmpeg', type=Path)
    parser.add_argument('--linux-crypto', type=Path)
    parser.add_argument('--remix-root', type=Path, help='Private preview with SHA256SUMS, Artwork/type/fefont and mods/remix')
    package(parser.parse_args())
