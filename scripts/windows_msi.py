import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import uuid
import xml.etree.ElementTree as ET

from portable_setup import PRODUCT, ROOT, SETUP, windows_files
from windows_package import digest, inspect_binary

MSI = ROOT / 'packaging/windows/msi'
MANAGER = 'ss3x-setup.exe'
WIX = 'http://wixtoolset.org/schemas/v4/wxs'


def product_version(tag):
    if not tag:
        tag = 'v' + re.search(r'^var release = "([^"]+)"', (SETUP / 'update.go').read_text(), re.M)[1]
    if not re.fullmatch(r'v(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}', tag):
        raise ValueError('Expected a stable vX.Y.Z release tag')
    if any(int(n) > limit for n, limit in zip(tag[1:].split('.'), (255, 255, 65535))):
        raise ValueError('Version exceeds Windows Installer limits')
    return tag[1:]


def identifier(path):
    return 'I' + hashlib.sha256(path.lower().encode()).hexdigest()[:30]


def component_guid(key):
    namespace = uuid.UUID('ec367bd7-ed34-4a17-8d4f-066860b70093')
    return str(uuid.uuid5(namespace, key.casefold())).upper()


def write_components(names, output):
    source = ET.Element('Wix', xmlns=WIX)
    fragment = ET.SubElement(source, 'Fragment')
    group = ET.SubElement(fragment, 'ComponentGroup', Id='Runtime')
    directories = {'.': ET.SubElement(fragment, 'DirectoryRef', Id='INSTALLFOLDER')}
    for name in sorted(names):
        path = Path(name)
        if not name.isascii() or not re.fullmatch(r'[A-Za-z0-9._/-]+', name) or path.is_absolute() or '..' in path.parts:
            raise ValueError(name)
        for parent in reversed(path.parents):
            key = parent.as_posix()
            if key not in directories:
                directories[key] = ET.SubElement(directories[parent.parent.as_posix()], 'Directory',
                                                 Id=identifier(key), Name=parent.name)
        directory = directories[path.parent.as_posix()]
        file_id = 'Manager' if name == MANAGER else identifier(name)
        comp = ET.SubElement(directory, 'Component', Guid=component_guid(name), Id='C' + file_id)
        ET.SubElement(comp, 'File', Id=file_id, Source='runtime\\' + name.replace('/', '\\'), Name=path.name)
        ET.SubElement(comp, 'RegistryValue', Root='HKCU', Key=r'Software\SS3X-Recomp\Setup\Files',
                      Type='integer', Name=file_id, Value='1', KeyPath='yes')
        ET.SubElement(group, 'ComponentRef', Id='C' + file_id)
    for directory in directories.values():
        first = directory.find('Component')
        if first is None:
            first = ET.SubElement(directory, 'Component', Guid=component_guid(directory.get('Id') + '/'), Id='D' + directory.get('Id'))
            ET.SubElement(first, 'RegistryValue', Root='HKCU', Key=r'Software\SS3X-Recomp\Setup\Folders',
                          Type='integer', Name=directory.get('Id'), Value='1', KeyPath='yes')
            ET.SubElement(group, 'ComponentRef', Id=first.get('Id'))
        ET.SubElement(first, 'RemoveFolder', Id='R' + directory.get('Id'), On='uninstall')
    ET.indent(source)
    ET.ElementTree(source).write(output, encoding='utf-8', xml_declaration=True)


def build_tools(work, runtime, output, version, files, env):
    for name in ('go.mod', 'go.sum', 'app.manifest', 'archive.go', 'artwork.go', 'install.go',
                 'update.go', 'desktop_linux.go', 'lock_linux.go', 'desktop_windows.go', 'lock_windows.go'):
        shutil.copyfile(SETUP / name, work / name)
    for name in ('branding.go', 'manager_windows.go'):
        shutil.copyfile(MSI / name, work / name)
    subprocess.run(['go', 'run', '-mod=readonly', 'branding.go', 'archive.go', 'artwork.go',
                    'install.go', 'update.go', 'desktop_linux.go', 'lock_linux.go'],
                   cwd=work, env=env, check=True)
    for name in ('dialog.bmp', 'banner.bmp'):
        shutil.copyfile(work / name, output / name)
    (work / 'manifest.rc').write_text('1 24 "app.manifest"\n')
    subprocess.run(['llvm-windres', '-i', 'manifest.rc', '-o', 'app_windows_amd64.syso',
                    '-O', 'coff', '--target=pe-x86-64'], cwd=work, check=True)
    rows = ['package main', 'func runtimeFiles() []installedFile { return []installedFile{']
    for name, path in sorted(files.items()):
        rows.append(f'{{Name:{json.dumps(name)},UncompressedSize64:{path.stat().st_size},digest:"{digest(path)}"}},')
    (work / 'runtime.go').write_text('\n'.join(rows + ['}}']))
    command = ['go', 'build', '-mod=readonly', '-trimpath', '-buildvcs=false', '-ldflags',
               f'-s -w -H=windowsgui -X main.release={version}', '-o', runtime / MANAGER, '.']
    for name in ('branding.go', 'archive.go', 'artwork.go'):
        (work / name).rename(work / (name + '.source'))
    win = dict(env, GOOS='windows', GOARCH='amd64', GOAMD64='v1', CGO_ENABLED='0')
    subprocess.run(['go', 'vet', '-mod=readonly', '.'], cwd=work, check=True, env=win)
    subprocess.run(command, cwd=work, check=True, env=win)
    inspect_binary(runtime / MANAGER)


def prepare(build, archive, output, tag):
    version = product_version(tag)
    build = build.resolve()
    if not re.search(r'^SSX3_DEBUG_PROBE_OPTIMIZE:\w+=ON$', (build / 'CMakeCache.txt').read_text(), re.M):
        raise ValueError('Expected optimized Debug binaries')
    output = output.resolve()
    env = dict(os.environ, GOFLAGS='', GOENV='off', GOWORK='off', GOPROXY='off', GOTOOLCHAIN='local')
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        files = windows_files(build, archive.resolve(), work)
        files[PRODUCT + '.exe'] = files.pop('SSX3.exe')
        files['README.txt'] = MSI / 'README.txt'
        goroot = Path(subprocess.check_output(['go', 'env', 'GOROOT'], env=env, text=True).strip())
        files['licenses/Go.txt'] = goroot / 'LICENSE' if (goroot / 'LICENSE').exists() else Path('/usr/share/licenses/go/LICENSE')
        for module in ('github.com/ebitengine/purego', 'golang.org/x/image', 'golang.org/x/text'):
            folder = subprocess.check_output(['go', 'list', '-m', '-f', '{{.Dir}}', module], cwd=SETUP, env=env, text=True).strip()
            if not folder:
                raise ValueError('Run go mod download in packaging/setup')
            files['licenses/' + module.split('/')[-1] + '.txt'] = Path(folder) / 'LICENSE'
            if module == 'golang.org/x/image':
                files['licenses/GoFonts.txt'] = Path(folder) / 'font/gofont/ttfs/README'
        stage = work / 'msi'
        runtime = stage / 'runtime'
        runtime.mkdir(parents=True)
        for name, path in files.items():
            target = runtime / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)
        build_tools(work, runtime, stage, version, files, env)
        names = sorted([*files, MANAGER])
        write_components(names, stage / 'Runtime.wxs')
        license_text = (ROOT / 'LICENSE').read_text(encoding='ascii')
        escaped = re.sub(r'([\\{}])', r'\\\1', license_text).replace('\n', '\\par\n')
        (stage / 'license.rtf').write_text(r'{\rtf1\ansi\fs18 ' + escaped + '}', encoding='ascii')
        (stage / 'version.txt').write_text(version + '\n', encoding='ascii')
        hashes = {name: digest(runtime / name) for name in names}
        (stage / 'runtime.json').write_text(json.dumps(hashes, indent=2) + '\n')
        if output.exists():
            raise FileExistsError(output)
        stage.rename(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', required=True, type=Path)
    parser.add_argument('--ffmpeg-archive', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--release-tag')
    args = parser.parse_args()
    prepare(args.build, args.ffmpeg_archive, args.output, args.release_tag)
