# SPDX-License-Identifier: MPL-2.0
"""STEM PADS: the app offers what the deck's Utility row offers, and writes it."""
import json
import pathlib
import re
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from app.localization import LocalizedError
from app.runtime import build
from app.services import stem_pads
from app.ui.bridge import Bridge


class StemPadsTests(unittest.TestCase):
    def test_setting_is_data_and_reaches_the_drive(self):
        self.assertEqual(stem_pads.settings(), {'stems.pads': 'bottom'})
        for value in (None, True, 0, 'top', 'echo ', '$(id)'):
            with self.assertRaises(LocalizedError): stem_pads.settings(value)
        result = SimpleNamespace(output='autoexec.bin', size=1, sha256='x', patches=('stems',))
        bridge = Bridge()
        with tempfile.TemporaryDirectory() as drive:
            with patch('app.ui.bridge.build_module.build_runtime', return_value=result), \
                    patch.object(bridge, '_settle'):
                bridge._build('1.19', ['stems'], pathlib.Path('key'), pathlib.Path(drive), None,
                              build.Cancellation(), stem_pads='echo')
            self.assertIn('stems.pads = echo\n',
                          (pathlib.Path(drive) / 'RX3_RUNTIME' / 'settings.cfg').read_text())

    def test_manifest_and_app_offer_the_same_layouts(self):
        manifest = json.loads(pathlib.Path('mod/modules/stems/manifest.json').read_text())
        setting = next(s for s in manifest['settings'] if s['key'] == 'pads')
        self.assertEqual(tuple(word for word, _ in setting['choices']), stem_pads.LAYOUTS)
        self.assertEqual(setting['choices'][0][0], stem_pads.DEFAULT_LAYOUT)
        for locale in ('en', 'fr'):
            for layout in stem_pads.LAYOUTS:
                self.assertIn('stemPads.' + layout, manifest['messages'][locale])
            # The pads tutorial has an echo version of every step.
            steps = [key for key in manifest['messages'][locale] if key.startswith('stemAccess.padStep')]
            for key in steps + ['stemAccess.label']:
                echo = key.replace('padStep', 'echoStep').replace('.label', '.echoLabel')
                self.assertIn(echo, manifest['messages'][locale])
        source = pathlib.Path('app/ui/web/app.js').read_text()
        offered = re.findall(r'\[("bottom","echo")\]', source)
        self.assertEqual(len(offered), 2, 'saved value check and the select list')


if __name__ == '__main__':
    unittest.main()
