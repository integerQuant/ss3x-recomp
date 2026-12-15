import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess


def fetch(url, path, expected):
    subprocess.run(['curl', '--fail', '--location', '--silent', '--show-error', '--retry', '3',
                    '--proto', '=https', '--output', path, url], check=True)
    with path.open('rb') as stream:
        if hashlib.file_digest(stream, 'sha256').hexdigest() != expected:
            raise ValueError(f'Checksum mismatch for {path.name}')


def linux(root, lock):
    audio = lock['miniaudio']
    directory = root / 'miniaudio'
    directory.mkdir()
    for name, digest in audio['files_sha256'].items():
        fetch(f"https://raw.githubusercontent.com/mackron/miniaudio/{audio['commit']}/{name}",
              directory / name, digest)
    display = lock['windows_display']
    name, digest = next((name, sha) for name, sha in display['packages_sha256'].items()
                        if '-vulkan-headers-' in name)
    fetch(display['repository'] + name, root / name, digest)
    subprocess.run(['bsdtar', '-xf', root / name, '-C', root, 'ucrt64/include/vulkan',
                    'ucrt64/include/vk_video'], check=True)
    headers = root / 'ucrt64/include/vulkan'
    artifacts = {
        'vulkan_header': str(headers / 'vulkan.h'),
        'vulkan_core_header': str(headers / 'vulkan_core.h'),
        'vk_platform_header': str(headers / 'vk_platform.h'),
        'loader': '/usr/lib/x86_64-linux-gnu/libvulkan.so.1',
        'icd': str(next(Path('/usr/share/vulkan/icd.d').glob('lvp_icd*.json'))),
        'glslc': shutil.which('glslc'),
        'spirv_val': shutil.which('spirv-val'),
    }
    declaration = dict(lock['vulkan'], artifact_pins={k: {'path': v} for k, v in artifacts.items()})
    (root / 'vulkan.json').write_text(json.dumps(declaration))


def windows(root, lock):
    for group in ('windows_import', 'windows_startup', 'windows_display'):
        deps = lock[group]
        for name, digest in deps['packages_sha256'].items():
            sdl = name.startswith('SDL2-')
            archive = root / name
            fetch(deps['sdl_repository' if sdl else 'repository'] + name, archive, digest)
            if sdl:
                subprocess.run(['bsdtar', '-xf', archive, '-C', root], check=True)
                source = next(root.glob('SDL2-*/x86_64-w64-mingw32'))
                shutil.copytree(source, root / 'ucrt64', dirs_exist_ok=True)
                licenses = root / 'ucrt64/share/licenses/SDL2'
                licenses.mkdir()
                shutil.copy(source.parent / 'LICENSE.txt', licenses)
            else:
                subprocess.run(['bsdtar', '-xf', archive, '-C', root, 'ucrt64'], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('platform', choices=['linux', 'windows'])
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    args.root.mkdir()
    lock = json.loads(Path('dependencies.lock.json').read_text())
    movie = lock['windows_movie']
    fetch(movie['source'], args.root / 'ffmpeg.tar.xz', movie['sha256'])
    (linux if args.platform == 'linux' else windows)(args.root, lock)
