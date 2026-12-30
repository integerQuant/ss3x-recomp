import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
PROGRAMS = {'ssx3_native_title.exe', 'ssx3_check.exe', 'ssx3_import.exe'}
LIBRARIES = {'SDL2.dll', 'avcodec-63.dll', 'avutil-61.dll'}
SYSTEM = {name + '.dll' for name in (
    'advapi32', 'avrt', 'bcrypt', 'cfgmgr32', 'crypt32', 'gdi32', 'imm32', 'kernel32', 'msvcrt',
    'ole32', 'oleaut32', 'setupapi', 'shell32', 'user32', 'version', 'vulkan-1', 'winmm', 'ws2_32')}
NOTICES = (
    'crt/COPYING', 'crt/COPYING.MinGW-w64-runtime.txt', 'crt/COPYING.MinGW-w64.txt',
    'libgcc/COPYING3', 'libgcc/COPYING.RUNTIME', 'libwinpthread/COPYING', 'winpthreads/COPYING',
    'openssl/LICENSE', 'compiler-rt/LICENSE', 'zlib/LICENSE', 'SDL2/LICENSE.txt', 'libpng/LICENSE',
    'vulkan-headers/LICENSE', 'vulkan-loader/LICENSE')


def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src, 'sha256').hexdigest()


def inspect_binary(path):
    tool, expected = ('llvm-objdump', 'coff-x86-64') if os.name == 'nt' else ('objdump', 'pei-x86-64')
    pe = subprocess.check_output([tool, '-p', '-h', path], text=True, env={**os.environ, 'LC_ALL': 'C'})
    if f'file format {expected}' not in pe or re.search(r'\s\.z?debug', pe):
        raise ValueError(f'Expected stripped Windows x64 binary: {path.name}')
    imports = set(re.findall(r'dll name:\s+(\S+)', pe.lower()))
    if not imports:
        raise ValueError(f'No import table: {path.name}')
    for dll in imports - SYSTEM - {name.lower() for name in LIBRARIES}:
        if not re.fullmatch(r'api-ms-win-crt-[a-z0-9-]+\.dll', dll):
            raise ValueError(f'Unresolved import in {path.name}: {dll}')
    return imports


def package(build, output, archive, diagnostics=False):
    if output.exists() or output.suffix.lower() != '.zip':
        raise ValueError('Choose a new .zip file')
    cache = dict(re.findall(r'^([A-Za-z0-9_]+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(), re.M))
    if cache['SSX3_XISO'] or cache['SSX3_ART_DIR'] or cache['CMAKE_BUILD_TYPE'] != 'Debug':
        raise ValueError('Use a Debug build without private install inputs')
    runtime = Path(cache['SSX3_UCRT64_ROOT'])
    ffmpeg = Path(cache['SSX3_FFMPEG_ROOT'])
    movie = json.loads((ROOT / 'dependencies.lock.json').read_text())['windows_movie']
    if digest(archive) != movie['sha256']:
        raise ValueError('Wrong FFmpeg source archive')
    with tempfile.TemporaryDirectory(prefix='ssx3-stage-') as scratch:
        stage = Path(scratch)
        subprocess.run(['cmake', '--install', build, '--prefix', stage, '--config', 'Debug', '--strip'],
                       check=True, env={k: v for k, v in os.environ.items() if k != 'DESTDIR'})
        binaries = {stage / 'bin' / name for name in PROGRAMS | LIBRARIES}
        if set(stage.rglob('*')) != binaries | {stage / 'bin'} or any(p.is_symlink() for p in binaries):
            raise ValueError('Unexpected install tree')
        files = {}
        used = set()
        for path in sorted(binaries):
            used.update(inspect_binary(path))
            files['SSX3.exe' if path.name == 'ssx3_native_title.exe' else path.name] = path
        if not {name.lower() for name in LIBRARIES} <= used:
            raise ValueError('Unused runtime DLL')
        if diagnostics:
            name = 'ssx3_native_lifecycle_test.exe'
            harness = stage / name
            subprocess.run([cache['CMAKE_STRIP'], '-o', harness, build / name], check=True)
            inspect_binary(harness)
            files[name] = harness
            files['DIAGNOSTICS.txt'] = ROOT / 'packaging/windows/DIAGNOSTICS.txt'
            for source in ('validate_native.py', 'windows_validation.py', 'resource_monitor.py', 'windows_resources.py'):
                files['scripts/' + source] = ROOT / 'scripts' / source
        files['README.txt'] = ROOT / 'packaging/windows/README.txt'
        for name in ('LICENSE', 'THIRD_PARTY.md', 'licenses/dsp56300.txt', 'dependencies.lock.json',
                     'scripts/windows_movie.py'):
            files[name] = ROOT / name
        for name in NOTICES:
            files['licenses/' + name] = runtime / 'share/licenses' / name
        for name in ('COPYING.LGPLv2.1', 'LICENSE.md', 'config.h', 'config_components.h'):
            files['licenses/ffmpeg/' + name] = ffmpeg / name
        files['sources/ffmpeg-9.1.tar.xz'] = archive
        checksums = {}
        for name, path in sorted(files.items()):
            data = path.read_bytes()
            if not data or any(value in data for value in (b'/home/', os.fsencode(build), os.fsencode(runtime))):
                raise ValueError(f'Empty file or private path in {name}')
            checksums[name] = hashlib.sha256(data).hexdigest()
        manifest = ''.join(f'{value}  {name}\n' for name, value in checksums.items())
        candidate = stage / 'candidate.zip'
        with zipfile.ZipFile(candidate, 'x', zipfile.ZIP_DEFLATED) as package:
            for name in checksums:
                method = zipfile.ZIP_STORED if name.endswith('.xz') else zipfile.ZIP_DEFLATED
                package.write(files[name], 'SSX3/' + name, compress_type=method)
            package.writestr('SSX3/SHA256SUMS', manifest)
        with zipfile.ZipFile(candidate) as package:
            for name, value in checksums.items():
                if hashlib.sha256(package.read('SSX3/' + name)).hexdigest() != value:
                    raise ValueError(f'Archive mismatch in {name}')
        with tempfile.NamedTemporaryFile(dir=output.parent) as temp:
            with candidate.open('rb') as src:
                shutil.copyfileobj(src, temp)
            temp.flush()
            os.link(temp.name, output)
        print(f'{digest(output)}  {output.name}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--ffmpeg-archive', type=Path, required=True)
    parser.add_argument('--diagnostics', action='store_true')
    args = parser.parse_args()
    package(args.build.resolve(), args.output, args.ffmpeg_archive, args.diagnostics)
