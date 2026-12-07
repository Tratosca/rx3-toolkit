# SPDX-License-Identifier: MPL-2.0
import json
import pathlib
import subprocess
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from app.localization import LocalizedError
from app.runtime import build
from app.services import dual_waveform
from app.ui.bridge import Bridge
from tests import test_framework
from tests.test_module_api import settings_reader

MODULE = pathlib.Path('mod/modules/dual-waveform')
WEB = pathlib.Path('app/ui/web')

PRELUDE = r'''
/* Each test uses only part of the module headers. */
#pragma GCC diagnostic ignored "-Wunused-function"
#include "core/api/rx3_module_api.h"
static void test_log_number(const char *label, unsigned long value) { (void)label; (void)value; }
static void test_log_line(const char *line) { (void)line; }
static struct rx3_services test_services;
static const struct rx3_services *framework = &test_services;
#include "dual-waveform/rx3_dual_waveform_compose.h"
#define STRIDE 900u
static uint16_t window[DW_WAVE_HEIGHT * STRIDE];
static uint16_t encode(unsigned deck, unsigned row, unsigned column)
{
    return (uint16_t)((deck << 15) | ((row & 0xffu) << 7) | (column & 0x7fu));
}
static void fill_native(void)
{
    test_services.log_number = test_log_number;
    test_services.log_line = test_log_line;
    for (unsigned deck = 0; deck < 2; deck++)
        for (unsigned row = 0; row < DW_STRIP_HEIGHT; row++)
            for (unsigned column = 0; column < DW_WAVE_WIDTH; column++)
                window[(deck * DW_STRIP_HEIGHT + row) * STRIDE + column] = encode(deck, row, column);
}
'''


class DualWaveformTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def test_manifest_lists_every_build_file_and_requires_core(self):
        manifest = json.loads((MODULE / 'manifest.json').read_text())
        for name in manifest['build_files']:
            self.assertTrue((MODULE / name).is_file(), name)
        self.assertEqual(manifest['requires'], ['core'])
        for firmware in manifest['firmwares']:
            definitions = build.discover_patches(None, firmware)
            ids = [p.patch_id for p in build.resolve_patches(definitions, ['dual-waveform'])]
            self.assertEqual(ids, ['core', 'dual-waveform'])

    def test_core_bundle_lists_the_module(self):
        bundle = pathlib.Path('mod/modules/core/runtime/rx3_composition.c').read_text()
        self.assertIn('&rx3_dual_waveform_module', bundle)

    def test_decks_are_composed_side_by_side_at_native_height(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    fill_native();
    dw_snapshot_strips(window, STRIDE);
    dw_compose(window, STRIDE);
    for (unsigned row = 0; row < DW_STRIP_HEIGHT; row++) {
        const uint16_t *line = window + (DW_WAVE_TOP + row) * STRIDE;
        for (unsigned x = 0; x < DW_WAVE_WIDTH; x++) {
            if (x == DW_HALF_WIDTH - 1u || x == DW_HALF_WIDTH) {
                assert(line[x] == DW_DIVIDER_RGB565);
            } else if (x < DW_HALF_WIDTH) {
                assert(line[x] == encode(0, row, x + DW_CROP_OFFSET));
            } else {
                assert(line[x] == encode(1, row, x - DW_HALF_WIDTH + DW_CROP_OFFSET));
            }
        }
    }
    /* The native playhead (centre column) is centred in each half. */
    assert(window[(DW_WAVE_TOP + 5) * STRIDE + 223] == encode(0, 5, 446));
    assert(window[(DW_WAVE_TOP + 5) * STRIDE + 669] == encode(1, 5, 446));
    return 0;
}
''', [])

    def test_beat_and_bar_follow_the_grid(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    struct dw_beat grid[16];
    for (int i = 0; i < 16; i++) {
        grid[i].number = (uint16_t)((i + 2) % 4 + 1);   /* 3,4,1,2,3,4,1,... */
        grid[i].bpm_x100 = 12800;
        grid[i].time_ms = (uint32_t)(100 + i * 469);
    }
    int beat, bar;
    dw_locate_beat(grid, 16, 50, &beat, &bar);            assert(beat == 0 && bar == 0);
    dw_locate_beat(grid, 16, 100, &beat, &bar);           assert(beat == 3 && bar == 0);
    dw_locate_beat(grid, 16, 100 + 2 * 469, &beat, &bar); assert(beat == 1 && bar == 1);
    dw_locate_beat(grid, 16, 100 + 7 * 469 + 5, &beat, &bar); assert(beat == 2 && bar == 2);
    dw_locate_beat(grid, 16, 999999, &beat, &bar);        assert(beat == 2 && bar == 4);
    dw_locate_beat(0, 0, 1000, &beat, &bar);              assert(beat == 0 && bar == 0);
    grid[5].number = 9;                                   /* implausible entry */
    dw_locate_beat(grid, 16, grid[5].time_ms, &beat, &bar); assert(beat == 0 && bar == 0);
    return 0;
}
''', [])

    def test_formatters(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    char text[24];
    dw_fmt_hundredths(text, 12800, 0); assert(!strcmp(text, "128.00"));
    dw_fmt_hundredths(text, 235, 1);   assert(!strcmp(text, "+2.35"));
    dw_fmt_hundredths(text, -110, 1);  assert(!strcmp(text, "-1.10"));
    dw_fmt_hundredths(text, 5, 1);     assert(!strcmp(text, "+0.05"));
    dw_fmt_time(text, 83400, 0);       assert(!strcmp(text, "01:23.4"));
    dw_fmt_time(text, 203900, 1);      assert(!strcmp(text, "-03:23.9"));
    dw_fmt_time(text, 0, 0);           assert(!strcmp(text, "00:00.0"));
    assert(dw_text_width("BPM", 2) == (3 * DW_GLYPH_ADVANCE - 1) * 2);
    for (const char *c = "0123456789.:-+%ABMPR"; *c; c++) assert(dw_glyph_rows(*c));
    return 0;
}
''', [])

    def test_drawing_is_clipped_to_the_window(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    static uint16_t canvas_pixels[DW_WAVE_HEIGHT * STRIDE];
    const struct dw_canvas canvas = {canvas_pixels, STRIDE, DW_WAVE_WIDTH, DW_WAVE_HEIGHT};
    dw_fill_rect(&canvas, -50, -50, 2000, 2000, 0xffffu);
    dw_draw_text(&canvas, 880, 440, "88888", 6, 0x1234u);
    for (unsigned row = 0; row < DW_WAVE_HEIGHT; row++)
        for (unsigned x = DW_WAVE_WIDTH; x < STRIDE; x++)
            assert(canvas_pixels[row * STRIDE + x] == 0);
    assert(canvas_pixels[0] == 0xffffu);
    return 0;
}
''', [])


class DualWaveformSettingsTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def test_service_accepts_only_known_words(self):
        self.assertEqual(dual_waveform.settings(),
                         {'dual-waveform.style': 'modern', 'dual-waveform.time': 'remain'})
        self.assertEqual(dual_waveform.settings('classic', 'elapsed'),
                         {'dual-waveform.style': 'classic', 'dual-waveform.time': 'elapsed'})
        for bad in (None, 1, '', 'Modern', 'classic ', '$(id)', ['modern']):
            with self.assertRaises(LocalizedError):
                dual_waveform.style(bad)
            with self.assertRaises(LocalizedError):
                dual_waveform.time_mode(bad)

    def test_manifest_settings_match_the_service(self):
        settings = {item['key']: item for item in json.loads((MODULE / 'manifest.json').read_text())['settings']}
        self.assertEqual([word for word, _ in settings['style']['choices']], list(dual_waveform.STYLES))
        self.assertEqual([word for word, _ in settings['time']['choices']], list(dual_waveform.TIMES))
        self.assertEqual(settings['style']['environment'], 'RX3_DUAL_WAVEFORM_STYLE')
        self.assertEqual(settings['time']['environment'], 'RX3_DUAL_WAVEFORM_TIME')
        self.assertFalse(settings['style']['live'] or settings['time']['live'])

    def test_bridge_writes_settings_only_for_the_module(self):
        result = SimpleNamespace(output='autoexec.bin', size=1, sha256='x', patches=('dual-waveform',))
        bridge = Bridge()
        for chosen, expected in ((['dual-waveform'], True), (['beatjump-32bars'], False)):
            with tempfile.TemporaryDirectory() as drive:
                with patch('app.ui.bridge.build_module.build_runtime', return_value=result) as writer, \
                        patch.object(bridge, '_settle'):
                    bridge._build('1.20', chosen, pathlib.Path('key'), pathlib.Path(drive), None,
                                  build.Cancellation(), 1, 'harmonic', 0, 13, 'bottom', 'classic', 'elapsed')
                self.assertEqual(writer.call_args.kwargs['supplied_files'], {})
                config = pathlib.Path(drive) / 'RX3_RUNTIME' / 'settings.cfg'
                text = config.read_text() if config.exists() else ''
                self.assertEqual('dual-waveform.style = classic\n' in text, expected)
                self.assertEqual('dual-waveform.time = elapsed\n' in text, expected)

    def test_shell_exports_validated_settings_without_executing_them(self):
        script = (MODULE / 'module.sh').read_text()
        with tempfile.TemporaryDirectory() as temp:
            root = pathlib.Path(temp)
            core = root / 'core'
            core.write_bytes(b'x')
            prefix = f'CORE_OBJECT="{core}"\nUSB="{temp}"\n' + settings_reader() + '''module_begin(){ :; }
register_prepare_hook(){ :; }
module_disabled_by_switch(){ return 1; }
module_export(){ printf '%s=%s\\n' "$1" "$2"; }
'''
            cases = [(None, None, 'modern', 'remain'), ('classic', 'elapsed', 'classic', 'elapsed'),
                     ('modern', 'elapsed', 'modern', 'elapsed'), ('classic', None, 'classic', 'remain'),
                     ('neon', 'later', 'modern', 'remain'),
                     ('$(touch injected)', '`touch injected`', 'modern', 'remain')]
            runtime = root / 'RX3_RUNTIME'
            for raw_style, raw_time, style, time in cases:
                runtime.mkdir(exist_ok=True)
                lines = ['version = 1']
                if raw_style is not None:
                    lines.append(f'dual-waveform.style = {raw_style}')
                if raw_time is not None:
                    lines.append(f'dual-waveform.time = {raw_time}')
                (runtime / 'settings.cfg').write_text('\n'.join(lines) + '\n')
                result = subprocess.run(['sh'], input=prefix + script + '\ndual_waveform_prepare\n',
                                        text=True, capture_output=True, check=True, cwd=temp)
                self.assertIn('RX3_DUAL_WAVEFORM=1\n', result.stdout)
                self.assertIn(f'RX3_DUAL_WAVEFORM_STYLE={style}\n', result.stdout)
                self.assertIn(f'RX3_DUAL_WAVEFORM_TIME={time}\n', result.stdout)
                self.assertFalse((root / 'injected').exists())

    def test_shell_respects_the_utility_switch(self):
        script = (MODULE / 'module.sh').read_text()
        with tempfile.TemporaryDirectory() as temp:
            core = pathlib.Path(temp) / 'core'
            core.write_bytes(b'x')
            prefix = f'CORE_OBJECT="{core}"\n' + '''module_begin(){ :; }
register_prepare_hook(){ :; }
module_disabled_by_switch(){ [ "$1" = dual-waveform ]; }
module_setting(){ printf '%s' "$2"; }
module_export(){ printf '%s=%s\\n' "$1" "$2"; }
'''
            result = subprocess.run(['sh'], input=prefix + script + '\ndual_waveform_prepare\n',
                                    text=True, capture_output=True, check=True, cwd=temp)
            self.assertEqual(result.stdout, '')

    def test_previews_exist_for_every_combination(self):
        for style in dual_waveform.STYLES:
            for time in dual_waveform.TIMES:
                preview = WEB / f'dual-waveform-{style}-{time}.png'
                self.assertTrue(preview.is_file(), preview)
                self.assertEqual(preview.read_bytes()[:8], b'\x89PNG\r\n\x1a\n')

    def test_manifest_messages_cover_every_ui_choice(self):
        messages = json.loads((MODULE / 'manifest.json').read_text())['messages']
        for language in ('en', 'fr'):
            for word in (*dual_waveform.STYLES, *dual_waveform.TIMES,
                         'design', 'time', 'help', 'previewAlt'):
                self.assertIn(f'dualWaveform.{word}', messages[language])

    def test_bpm_shows_one_truncated_decimal_like_the_player(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    char text[16];
    dw_fmt_tenths(text, 13005); assert(!strcmp(text, "130.0"));
    dw_fmt_tenths(text, 12899); assert(!strcmp(text, "128.9"));
    dw_fmt_tenths(text, 9000);  assert(!strcmp(text, "90.0"));
    dw_fmt_tenths(text, 0);     assert(!strcmp(text, "0.0"));
    return 0;
}
''', [])

    def test_both_styles_draw_inside_the_bands(self):
        self.run_units(PRELUDE + r'''
int main(void) {
    const struct dw_deck_info decks[3] = {
        {1, 13005, 235, 83400, 287300, 3, 32},
        {1, 12650, -110, 300999, 301000, 1, 5},
        {0, 0, 0, 0, 0, 0, 0},
    };
    for (int style = 0; style < 2; style++) {
        for (int elapsed = 0; elapsed < 2; elapsed++) {
            dw_style = style;
            dw_time_elapsed = elapsed;
            for (int d = 0; d < 3; d++) {
                static uint16_t pixels[DW_WAVE_HEIGHT * STRIDE];
                memset(pixels, 0x11, sizeof pixels);
                const struct dw_canvas canvas = {pixels, STRIDE, DW_WAVE_WIDTH, DW_WAVE_HEIGHT};
                dw_draw_deck(&canvas, (unsigned)(d & 1), &decks[d]);
                unsigned x0 = (unsigned)(d & 1) * DW_HALF_WIDTH;
                for (unsigned row = 0; row < DW_WAVE_HEIGHT; row++)
                    for (unsigned x = 0; x < STRIDE; x++) {
                        int inside_half = x >= x0 && x < x0 + DW_HALF_WIDTH;
                        int in_band = row < (unsigned)DW_TOP_BAND_H || row >= (unsigned)DW_BOTTOM_TOP;
                        if (!(inside_half && in_band))
                            assert(pixels[row * STRIDE + x] == 0x1111u);
                    }
            }
        }
    }
    return 0;
}
''', [])


if __name__ == '__main__':
    unittest.main()
