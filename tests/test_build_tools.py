"""Build-tool boundaries only: no game, GPU, audio device or generated code."""
from pathlib import Path
import json
import os
import sys
import tempfile
import unittest
from unittest.mock import patch

SCRIPTS = Path(__file__).resolve().parents[1] / 'ports/xbox/scripts'
sys.path.insert(0, str(SCRIPTS))
from runtime_audit import runtime_audit_enabled
import vulkan_shaders


class BuildToolsTest(unittest.TestCase):
    def test_manifest_comparison_preserves_json_types(self):
        self.assertTrue(vulkan_shaders.same_value({'a': [1, False]}, {'a': [1, False]}))
        self.assertFalse(vulkan_shaders.same_value({'a': [True]}, {'a': [1]}))
        self.assertFalse(vulkan_shaders.same_value({'a': 1}, {'a': 1.0}))
        self.assertFalse(vulkan_shaders.same_value({'a': 1}, {'a': 1, 'b': 2}))

    def test_audit_precedence(self):
        cases = [({}, False), ({'SSX3_RUNTIME_AUDIT': '1'}, True),
                 ({'SSX3_RUNTIME_AUDIT': '0', 'SSX3_STARTUP_DEEP_VALIDATION': '1'}, False),
                 ({'SSX3_RUNTIME_AUDIT': '1', 'SSX3_STARTUP_DEEP_VALIDATION': '0'}, True),
                 ({'SSX3_STARTUP_DEEP_VALIDATION': '0'}, False),
                 ({'SSX3_STARTUP_DEEP_VALIDATION': '1'}, True)]
        for environment, expected in cases:
            with self.subTest(environment=environment):
                self.assertEqual(runtime_audit_enabled(environment), expected)
        for value in ('', 'true', '2'):
            with self.assertRaises(ValueError):
                runtime_audit_enabled({'SSX3_RUNTIME_AUDIT': value})

    def test_audit_cannot_silently_fall_back(self):
        requirements = json.loads((SCRIPTS.parent / 'dependencies.lock.json').read_text())
        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, {'SSX3_RUNTIME_AUDIT': '1'}):
            declaration = Path(directory) / 'vulkan-host.json'
            declaration.write_text(json.dumps(requirements['vulkan']))
            with self.assertRaisesRegex(ValueError, 'requires its manifest'):
                vulkan_shaders.build_host_record(Path(directory), '', '', declaration)

    def test_shader_inventory_has_unique_symbols_and_existing_sources(self):
        root = SCRIPTS.parents[2]
        symbols = [row[2] for row in vulkan_shaders.SHADERS]
        self.assertEqual(len(symbols), len(set(symbols)))
        for name, stage, symbol in vulkan_shaders.SHADERS:
            self.assertIn(stage, ('vert', 'frag'))
            self.assertTrue(vulkan_shaders.relative(root, 'ports/xbox/runtime/shaders/vulkan/' + name).is_file())

    def test_source_paths_refuse_traversal_and_symlinks(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            target = root / 'source'
            target.write_text('original')
            (root / 'alias').symlink_to(target)
            for value in ('../source', '/source', 'a//source', 'alias'):
                with self.subTest(value=value), self.assertRaises(ValueError):
                    vulkan_shaders.relative(root, value)


if __name__ == '__main__':
    unittest.main()
