#!/usr/bin/env python3
"""Compile/validate native Vulkan shaders; optional SDK auditing is read-only.

Historical source-overlay sealing belongs to the archived repository, not builds.
This helper never initializes Vulkan or changes the graphics environment.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import sys
import tempfile

from runtime_audit import runtime_audit_enabled

SHADERS = (('authored_draw.vert', 'vert', 'ssx3_vk_authored_draw_vert_spv'),
           ('msaa_broadcast.frag', 'frag', 'ssx3_vk_msaa_broadcast_frag_spv'),
           ('aa_fxaa.frag', 'frag', 'ssx3_vk_aa_fxaa_frag_spv'),
           ('aa_smaa_edge.frag', 'frag', 'ssx3_vk_aa_smaa_edge_frag_spv'),
           ('aa_smaa_weights.frag', 'frag', 'ssx3_vk_aa_smaa_weights_frag_spv'),
           ('aa_smaa_blend.frag', 'frag', 'ssx3_vk_aa_smaa_blend_frag_spv'),
           ('loading_ui.vert', 'vert', 'ssx3_vk_loading_ui_vert_spv'),
           ('loading_ui.frag', 'frag', 'ssx3_vk_loading_ui_frag_spv'),
           ('runtime_color.vert', 'vert', 'ssx3_vk_runtime_color_vert_spv'),
           ('runtime_color.frag', 'frag', 'ssx3_vk_runtime_color_frag_spv'),
           ('glyph.vert', 'vert', 'ssx3_vk_native_glyph_vert_spv'),
           ('sphere.vert', 'vert', 'ssx3_vk_native_sphere_vert_spv'),
           ('grid.vert', 'vert', 'ssx3_vk_native_grid_vert_spv'),
           ('patch_basic.vert', 'vert', 'ssx3_vk_native_patch_basic_vert_spv'),
           ('wrapped_points.vert', 'vert', 'ssx3_vk_native_wrapped_points_vert_spv'),
           ('animated_points.vert', 'vert', 'ssx3_vk_native_animated_points_vert_spv'),
           ('particle_color_tracks.vert', 'vert', 'ssx3_vk_native_particle_color_tracks_vert_spv'),
           ('particle_color_tracks.frag', 'frag', 'ssx3_vk_native_particle_color_tracks_frag_spv'),
           ('weather_points.vert', 'vert', 'ssx3_vk_native_weather_points_vert_spv'),
           ('weather_points.frag', 'frag', 'ssx3_vk_native_weather_points_frag_spv'),
           ('particle_tracks.vert', 'vert', 'ssx3_vk_native_particle_tracks_vert_spv'),
           ('particle_tracks.frag', 'frag', 'ssx3_vk_native_particle_tracks_frag_spv'),
           ('patch_surface.frag', 'frag', 'ssx3_vk_native_patch_surface_frag_spv'),
           ('patch_surface_blend.frag', 'frag', 'ssx3_vk_native_patch_surface_blend_frag_spv'),
           ('patch_detail.frag', 'frag', 'ssx3_vk_native_patch_detail_frag_spv'),
           ('patch_reflection.frag', 'frag', 'ssx3_vk_native_patch_reflection_frag_spv'),
           ('patch_detail_blend.frag', 'frag', 'ssx3_vk_native_patch_detail_blend_frag_spv'),
           ('patch_reflection_blend.frag', 'frag', 'ssx3_vk_native_patch_reflection_blend_frag_spv'),
           ('patch_special.frag', 'frag', 'ssx3_vk_native_patch_special_frag_spv'),
           ('mesh_secondary.vert', 'vert', 'ssx3_vk_native_mesh_secondary_vert_spv'),
           ('mesh_secondary.frag', 'frag', 'ssx3_vk_native_mesh_secondary_frag_spv'),
           ('mesh.vert', 'vert', 'ssx3_vk_native_mesh_vert_spv'),
           ('mesh_basic.frag', 'frag', 'ssx3_vk_native_mesh_basic_frag_spv'),
           ('mesh_reflected.frag', 'frag', 'ssx3_vk_native_mesh_reflected_frag_spv'),
           ('occlusion.vert', 'vert', 'ssx3_vk_native_occlusion_vert_spv'),
           ('occlusion.frag', 'frag', 'ssx3_vk_native_occlusion_frag_spv'),
           ('screen_quad.vert', 'vert', 'ssx3_vk_native_screen_quad_vert_spv'),
           ('screen_quad.frag', 'frag', 'ssx3_vk_native_screen_quad_frag_spv'),
           ('mesh_strip.vert', 'vert', 'ssx3_vk_native_mesh_strip_vert_spv'),
           ('mesh_strip.frag', 'frag', 'ssx3_vk_native_mesh_strip_frag_spv'),
           ('indexed_strip.vert', 'vert', 'ssx3_vk_native_indexed_strip_vert_spv'),
           ('indexed_strip.frag', 'frag', 'ssx3_vk_native_indexed_strip_frag_spv'),
           ('grid_standard.frag', 'frag', 'ssx3_vk_native_grid_standard_frag_spv'),
           ('grid_reflected.frag', 'frag', 'ssx3_vk_native_grid_reflected_frag_spv'),
           ('grid_projected.frag', 'frag', 'ssx3_vk_native_grid_projected_frag_spv'),
           ('sphere_fog.frag', 'frag', 'ssx3_vk_native_sphere_fog_frag_spv'),
           ('line_fog.vert', 'vert', 'ssx3_vk_native_line_fog_vert_spv'),
           ('line_fog.frag', 'frag', 'ssx3_vk_native_line_fog_frag_spv'),
           ('blit.vert', 'vert', 'ssx3_vk_native_blit_vert_spv'),
           ('blit.frag', 'frag', 'ssx3_vk_native_blit_frag_spv'),
           ('color.frag', 'frag', 'ssx3_vk_native_color_frag_spv'),
           ('textured.frag', 'frag', 'ssx3_vk_native_textured_frag_spv'),
           ('present.vert', 'vert', 'ssx3_vk_native_present_vert_spv'),
           ('present.frag', 'frag', 'ssx3_vk_native_present_frag_spv'))
SHADER_DEFINES = {}
SHADER_ARTIFACT_NAMES = {}
for _family, _arity in (('surface',1),('surface_blend',1),('detail',2),('reflection',2),
                       ('detail_blend',2),('reflection_blend',2),('special',1)):
    for _disabled in range(1, 1 << _arity):
        _source = 'patch_' + _family + '.frag'
        _symbol = 'ssx3_vk_native_patch_' + _family + '_frag_disabled' + str(_disabled) + '_spv'
        SHADERS += ((_source, 'frag', _symbol),)
        SHADER_DEFINES[_symbol] = ['SSX3_NATIVE_PATCH_DISABLED=' + str(_disabled)]
        SHADER_ARTIFACT_NAMES[_symbol] = _source + '.disabled' + str(_disabled)
for _family in ('surface','surface_blend','detail','reflection',
                'detail_blend','reflection_blend','special'):
    _source = 'patch_' + _family + '.frag'
    _symbol = 'ssx3_vk_native_patch_' + _family + '_frag_no_alpha_spv'
    SHADERS += ((_source, 'frag', _symbol),)
    SHADER_DEFINES[_symbol] = ['SSX3_NATIVE_NO_ALPHA_TEST=1']
    SHADER_ARTIFACT_NAMES[_symbol] = _source + '.no_alpha'
for _family in ('surface','special'):
    _source = 'patch_' + _family + '.frag'
    for _suffix, _defs in (('no_depth', ['SSX3_NATIVE_NO_FRAG_DEPTH=1']),
                           ('no_alpha_no_depth', ['SSX3_NATIVE_NO_ALPHA_TEST=1', 'SSX3_NATIVE_NO_FRAG_DEPTH=1'])):
        _symbol = 'ssx3_vk_native_patch_' + _family + '_frag_' + _suffix + '_spv'
        SHADERS += ((_source, 'frag', _symbol),)
        SHADER_DEFINES[_symbol] = _defs
        SHADER_ARTIFACT_NAMES[_symbol] = _source + '.' + _suffix
SHADER_INCLUDES = ('mesh_material.glsl', 'glyph_common.glsl', 'alpha_test.glsl', 'fxaa_reference.glsl', 'smaa_reference.glsl',
                   'vertex_numeric.glsl', 'fog.glsl', 'fog_fragment.glsl')


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def write_same(path, data):
    path = Path(path)
    if isinstance(data, str):
        data = data.encode()
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == data:
        return
    temporary = path.with_name(path.name + '.new')
    temporary.write_bytes(data)
    os.replace(temporary, path)


def relative(root, value):
    if not isinstance(value, str) or '\\' in value or any(ord(c) < 32 for c in value):
        raise ValueError('source path must be a plain POSIX relative path')
    rel = PurePosixPath(value)
    if rel.is_absolute() or not rel.parts or any(x in ('', '.', '..') for x in value.split('/')):
        raise ValueError('source path has absolute/dot/empty components: ' + value)
    path = root.joinpath(*rel.parts)
    if any(p.is_symlink() for p in (path, *path.parents) if p != root.parent):
        raise ValueError('source path contains symlink: ' + value)
    if not path.resolve(strict=True).is_relative_to(root):
        raise ValueError('source path escapes root: ' + value)
    return path


def same_value(actual, expected):
    """Manifest identity includes JSON types (True must not compare as integer1)."""
    if type(actual) is not type(expected):
        return False
    if isinstance(actual, dict):
        return actual.keys() == expected.keys() and all(same_value(actual[k], expected[k]) for k in actual)
    if isinstance(actual, list):
        return len(actual) == len(expected) and all(same_value(a, b) for a, b in zip(actual, expected))
    return actual == expected


def build_host_record(root, manifest, expected, declaration_path):
    requirements = json.loads((Path(__file__).resolve().parents[1] /
                               'dependencies.lock.json').read_text())['vulkan']
    path = Path(declaration_path) if declaration_path else root / '.local/context/vulkan-host.json'
    if not path.is_file():
        raise ValueError('Vulkan SDK declaration is missing; configure SSX3_VULKAN_HOST_DECLARATION')
    declaration = json.loads(path.read_text())
    if (declaration.get('minimum_api') != requirements['minimum_api'] or
            declaration.get('shader_target_env') != requirements['shader_target_env']):
        raise ValueError('Vulkan SDK declaration differs from portable requirements')
    if runtime_audit_enabled(os.environ):
        from vulkan_host import vulkan_host_record
        if not manifest or not expected:
            raise ValueError('Vulkan host audit requires its manifest and digest')
        path = Path(manifest).resolve(strict=True)
        if digest(path) != expected:
            raise ValueError('Vulkan host manifest SHA256 differs')
        pinned_record = json.loads(path.read_text())
        record = vulkan_host_record(declaration, pinned_record['policy'])
        if not same_value(pinned_record, record):
            raise ValueError('Vulkan host manifest differs from actual SDK inputs')
        return record
    if declaration['shader_target_env'] != 'vulkan1.1':
        raise ValueError('Unsupported Vulkan shader target')
    artifacts = {}
    for name in ('vulkan_header', 'vulkan_core_header', 'vk_platform_header', 'loader', 'icd', 'glslc', 'spirv_val'):
        path = Path(declaration['artifact_pins'][name]['path'])
        if not path.is_absolute() or not path.is_file():
            raise ValueError('Vulkan build input unavailable: ' + name + ':' + str(path))
        if name in ('glslc', 'spirv_val') and not os.access(path, os.X_OK):
            raise ValueError('Vulkan shader tool is not executable: ' + str(path))
        artifacts[name] = {'path': str(path), 'resolved_path': str(path.resolve(strict=True))}
        if name in ('glslc', 'spirv_val'):
            artifacts[name]['sha256'] = digest(path)
    return {'shader_target_env': 'vulkan1.1', 'artifacts': artifacts, 'development_only': True}


def prepare(root, args):
    if args.glslc or args.spirv_val:
        if runtime_audit_enabled(os.environ):
            raise ValueError('Target hardware auditing is unavailable for standalone shader tools')
        if not args.glslc or not args.spirv_val:
            raise ValueError('Both shader tools are required')
        tools = {}
        for name in ('glslc', 'spirv_val'):
            path = Path(getattr(args, name)).resolve(strict=True)
            if not path.is_file() or not os.access(path, os.X_OK):
                raise ValueError('Shader tool is not executable: ' + str(path))
            tools[name] = {'resolved_path': str(path)}
        host = {'shader_target_env': 'vulkan1.1', 'artifacts': tools, 'development_only': True}
    else:
        host = build_host_record(root, args.host_manifest, args.host_manifest_sha256, args.host_declaration)
    if host['shader_target_env'] != 'vulkan1.1':
        raise ValueError('shader target differs from Vulkan1.1 ABI')
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    compiler = host['artifacts']['glslc']['resolved_path']
    validator = host['artifacts']['spirv_val']['resolved_path']
    shader_root = 'src/runtime/shaders/vulkan/'
    includes = [{'source_path': str(relative(root, shader_root + name)),
                 'source_sha256': digest(relative(root, shader_root + name))} for name in SHADER_INCLUDES]
    inputs = []
    for name, stage, symbol in SHADERS:
        path = relative(root, shader_root + name)
        for include in re.findall(r'^\s*#\s*include\s+[<\"]([^>\"]+)[>\"]', path.read_text(), re.M):
            if include not in SHADER_INCLUDES:
                raise ValueError('unknown shader include dependency: ' + name + ':' + include)
        inputs.append({'source_path': str(path), 'source_sha256': digest(path), 'stage': stage,
                       'entry': 'main', 'symbol': symbol, 'defines': SHADER_DEFINES.get(symbol, []),
                       'artifact_name': SHADER_ARTIFACT_NAMES.get(symbol, name)})
    key_data = {'schema_version': 1, 'helper_sha256': digest(__file__),
                'host_manifest_sha256': None if host.get('development_only') else args.host_manifest_sha256,
                'compiler_sha256': digest(compiler), 'validator_sha256': digest(validator),
                'host_audited': not host.get('development_only', False), 'target_env': 'vulkan1.1',
                'shaders': inputs, 'shader_includes': includes}
    key = hashlib.sha256(json.dumps(key_data, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
    manifest = out / 'artifacts.json'
    header = out / 'gpu_vulkan_shaders.h'
    if manifest.exists():
        old = json.loads(manifest.read_text())
        if (old.get('input_key') == key and header.is_file() and digest(header) == old['header']['sha256']
                and all(Path(x['spirv_path']).is_file() and digest(x['spirv_path']) == x['spirv_sha256']
                        for x in old['shaders'])):
            return {'header': str(header), 'manifest': str(manifest)}
    content = '#ifndef SSX3_GPU_VULKAN_SHADERS_H\n#define SSX3_GPU_VULKAN_SHADERS_H\n#include <stdint.h>\n#include <stddef.h>\n'
    records = []
    with tempfile.TemporaryDirectory(prefix='.vulkan-shaders-', dir=out) as temporary:
        temp = Path(temporary)
        for item in inputs:
            name = item['artifact_name']
            binary = temp / (name + '.spv')
            compile_command = [compiler, '--target-env=vulkan1.1', '-fshader-stage=' + item['stage'],
                               '-fentry-point=main', item['source_path'], '-o', str(binary)]
            compile_command += ['-D' + define for define in item['defines']]
            for command in (compile_command, [validator, '--target-env', 'vulkan1.1', str(binary)]):
                proc = subprocess.run(command, capture_output=True, text=True)
                if proc.returncode:
                    raise ValueError('Vulkan shader tool refused: ' + json.dumps(
                        {'argv': command, 'exit': proc.returncode, 'stdout': proc.stdout, 'stderr': proc.stderr}))
            data = binary.read_bytes()
            if len(data) < 20 or len(data) % 4 or struct.unpack_from('<I', data)[0] != 0x07230203:
                raise ValueError('validated shader has invalid SPIR-V word layout: ' + name)
            words = struct.unpack('<' + str(len(data) // 4) + 'I', data)
            symbol = item['symbol']
            content += 'static const uint32_t ' + symbol + '[] = {\n'
            content += ''.join('    ' + ','.join(f'0x{x:08x}u' for x in words[i:i+8]) + ',\n'
                               for i in range(0, len(words), 8))
            content += '};\nstatic const size_t ' + symbol + '_bytes = sizeof(' + symbol + ');\n'
            records.append({**item, 'spirv_path': str(out / (name + '.spv')),
                            'spirv_sha256': hashlib.sha256(data).hexdigest()})
        content += '#endif\n'
        # Publish only after every module compiles and validates successfully.
        for item in records:
            write_same(item['spirv_path'], (temp / Path(item['spirv_path']).name).read_bytes())
        write_same(header, content)
    write_same(manifest, json.dumps({**key_data, 'input_key': key, 'shaders': records,
               'header': {'path': str(header), 'sha256': digest(header)}}, indent=2) + '\n')
    return {'header': str(header), 'manifest': str(manifest)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    for name in ('host', 'prepare'):
        selected = sub.add_parser(name)
        selected.add_argument('--source-root')
        selected.add_argument('--host-declaration')
        selected.add_argument('--host-manifest', required=True)
        selected.add_argument('--host-manifest-sha256', required=True)
        if name == 'prepare':
            selected.add_argument('--out', required=True)
            selected.add_argument('--glslc')
            selected.add_argument('--spirv-val')
    args = parser.parse_args()
    root = Path(args.source_root).resolve(strict=True) if args.source_root else Path(__file__).resolve().parents[1]
    if args.command == 'prepare':
        result = prepare(root, args)
    else:
        record = build_host_record(root, args.host_manifest, args.host_manifest_sha256, args.host_declaration)
        artifacts = record['artifacts']
        result = {'vulkan_include': str(Path(artifacts['vulkan_header']['resolved_path']).parent.parent),
                  'vulkan_library': artifacts['loader']['resolved_path'],
                  'development_only': record.get('development_only', False),
                  'hardware_icd': artifacts['icd']['resolved_path'],
                  'glslc': artifacts['glslc']['resolved_path'], 'spirv_val': artifacts['spirv_val']['resolved_path']}
    print(json.dumps(result, sort_keys=True))


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as error:
        print('VULKAN_BUILD_REFUSAL ' + str(error), file=sys.stderr)
        raise SystemExit(2)
