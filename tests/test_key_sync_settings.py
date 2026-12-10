# SPDX-License-Identifier: MPL-2.0
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch
from app.services import keyshift
from app.ui.bridge import Bridge
from app.runtime import build
from app.localization import LocalizedError
from tests import test_framework

class KeySyncSettingsTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'), 'Node runs the UI event tests')
    def test_ui_setting_events_and_persistence(self):
        result = subprocess.run(['node', 'tests/key_sync_settings.cjs'],
                                capture_output=True, text=True, timeout=15,
                                env={**os.environ, 'RX3_TEST_PYTHON': sys.executable})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_default_range_and_validation(self):
        self.assertEqual(keyshift.settings(), {"key-sync.range": "1", "key-sync.mode": "harmonic"})
        for value in (1, 2, 12):
            self.assertEqual(keyshift.settings(value)["key-sync.range"], str(value))
        for value in (None, True, 0, 13, 1.5, "2", "$(id)"):
            with self.assertRaises(LocalizedError): keyshift.settings(value)

    def test_app_services_take_choices_and_defaults_from_the_manifests(self):
        from app.services import key_match, browse_columns, stem_pads
        for module, key, check, default, parse in (
                ('key-sync', 'range', keyshift.sync_range, keyshift.DEFAULT_RANGE, int),
                ('key-sync', 'mode', keyshift.sync_mode, keyshift.DEFAULT_MODE, str),
                ('key-match', 'rules', key_match.rules, key_match.DEFAULT_RULES, int),
                ('browse-columns', 'column', browse_columns.field, browse_columns.DEFAULT_FIELD, int),
                ('stems', 'pads', stem_pads.layout, stem_pads.DEFAULT_LAYOUT, str)):
            setting = build.module_setting(module, key)
            self.assertEqual(default, parse(setting.default))
            for word, _ in setting.choices:
                self.assertEqual(check(parse(word)), parse(word))
        with self.assertRaises(KeyError): build.module_setting('no-such-module', 'range')

    def test_mode_validation(self):
        self.assertEqual(keyshift.settings(1, 'harmonic')['key-sync.mode'], 'harmonic')
        for value in (None, True, 1, 'bogus', '$(id)'):
            with self.assertRaises(LocalizedError): keyshift.settings(1, value)

    def test_toolkit_setting_reaches_the_drive(self):
        bridge=Bridge()
        result=SimpleNamespace(output="autoexec.bin", size=1, sha256="x", patches=("keyshift",))
        with tempfile.TemporaryDirectory() as drive:
            with patch('app.ui.bridge.build_module.build_runtime', return_value=result) as writer, patch.object(bridge, '_settle'):
                bridge._build('1.19',['key-sync'],pathlib.Path('key'),pathlib.Path(drive),None,build.Cancellation(),3,'harmonic')
            self.assertEqual(writer.call_args.kwargs['supplied_files'], {})
            self.assertEqual((pathlib.Path(drive)/'RX3_RUNTIME'/'settings.cfg').read_text(),
                             'version = 1\nkey-sync.range = 3\nkey-sync.mode = harmonic\nkey-match.rules = 0\n')

    def test_manual_shift_enables_sync_only_for_selected_dependencies(self):
        test_framework.FrameworkTests.run_units(self, r'''
#include "keyshift/rx3_keyshift_module.c"
static const char *off;
static int on(const char *id){return strcmp(id,"keyshift") && (!off || strcmp(id,off));}
int main(void) {
    struct rx3_services services={.module_active=on};
    assert(keyshift_sync_on(&services));
    off="key-sync";assert(!keyshift_sync_on(&services));
    off="key-match";assert(!keyshift_sync_on(&services));
    return 0;
}
''', [], flags=('-Wno-unused-function',))
