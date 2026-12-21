# SPDX-License-Identifier: MPL-2.0
"""Exercise RX3 load ordering and synthetic beat and phrase data on the host."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest


class NowPlayingStartTests(unittest.TestCase):
    def run_program(self, body):
        compiler = shutil.which('gcc') or shutil.which('clang')
        if not compiler:
            self.skipTest('native C compiler required')
        folder = pathlib.Path(__file__).resolve().parents[1] / 'mod/modules/now-playing'
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / 'order.exe'
            subprocess.run([compiler, '-I', str(folder), '-x', 'c', '-', '-o', str(exe)],
                           input=body, text=True, check=True)
            subprocess.run([str(exe)], check=True)

    def test_reader_and_player_load_in_either_order(self):
        from tests.test_runtime_transitions import function
        folder = pathlib.Path(__file__).resolve().parents[1] / 'mod/modules/now-playing'
        feature = folder / 'rx3_now_playing_feature.h'
        code = feature.read_text(encoding='utf-8')
        body = r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include "rx3_now_playing_decl.h"
struct rx3_stereo;
static unsigned now_playing_callbacks;
static int original_now_playing_load(void *p, const void *m) { return p && m; }
static void now_playing_signal(unsigned mask) { assert(mask == 1); }
static void now_playing_signal_analysis(unsigned mask) { assert(mask == 1); }
static void now_playing_clear_phrase_map(unsigned deck) { assert(deck == 0); }
'''
        body += code[code.index('struct now_playing_deck {'):code.index('static now_playing_status_fn')]
        body += code[code.index('static struct now_playing_deck now_playing_decks'):code.index('static volatile unsigned int now_playing_pending')]
        body += '\n'.join(function(feature, name) for name in (
            'now_playing_index', 'hooked_now_playing_load',
            'now_playing_feature_track_will_load', 'now_playing_observe_stream'))
        body += r'''
int main(void) {
    uint8_t player[64] = {0}, music[512] = {0}, reader;
    player[NOW_PLAYING_PLAYER_CHANNEL] = 1;
    music[NOW_PLAYING_MUSIC_ID] = 101;
    music[NOW_PLAYING_MUSIC_TITLE] = 'N';
    struct now_playing_deck *deck = now_playing_decks;
    assert(hooked_now_playing_load(player, music));
    now_playing_feature_track_will_load(0, &reader, 0);
    assert(deck->loaded && deck->track_id == 101 && deck->title[0] == 'N');
    deck->reader = &reader;
    now_playing_observe_stream(0, &reader, 44100);
    assert(now_playing_positions[0].frame == 44100);
    uint32_t first = deck->load_id;
    now_playing_feature_track_will_load(0, &reader, 0);
    now_playing_observe_stream(0, &reader, 88200);
    assert(now_playing_positions[0].frame == -1 && deck->load_id != first);
    music[NOW_PLAYING_MUSIC_ID] = 102;
    assert(hooked_now_playing_load(player, music));
    assert(deck->loaded && deck->track_id == 102 && !(deck->revision & 1));
}
'''
        self.run_program(body)

    def test_phrase_and_beat_boundaries(self):
        from tests.test_runtime_transitions import function
        folder = pathlib.Path(__file__).resolve().parents[1] / 'mod/modules/now-playing'
        analysis = folder / 'rx3_now_playing_analysis.h'
        header = analysis.read_text(encoding="utf-8")
        body = r"""
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
""" + header[header.index('#define NOW_PLAYING_ANALYSIS_PATH_MAX'):header.index('enum now_playing_analysis_result')]
        body += '\n'.join(function(analysis, name) for name in (
            'now_playing_be16', 'now_playing_be32', 'now_playing_parse_pssi'))
        body += function(folder / 'rx3_now_playing_feature.h', 'now_playing_beat_at_frame')
        body += r"""
int main(void) {
    uint8_t tag[56] = {
        'P','S','S','I', 0,0,0,32, 0,0,0,56, 0,0,0,24,
        0,1, 0,2, 0,0,0,0, 0,0, 0,9, 0,0,0,0,
        0,1, 0,1, 0,1
    };
    struct now_playing_phrase_map map = {0};
    assert(now_playing_parse_pssi(tag, sizeof(tag), &map));
    assert(map.count == 1 && map.phrases[0].beat == 1 && map.end_beat == 9);
    tag[35] = 9;
    assert(!now_playing_parse_pssi(tag, sizeof(tag), &map));
    assert(!now_playing_parse_pssi(tag, 20, &map));
    uint32_t beat = 0, times[] = {100, 600, 1100};
    map.beat_times_ms = times;
    map.beat_count = 3;
    assert(!now_playing_beat_at_frame(&map, 4409, &beat));
    assert(now_playing_beat_at_frame(&map, 4410, &beat) && beat == 1);
    assert(now_playing_beat_at_frame(&map, 26460, &beat) && beat == 2);
    assert(!now_playing_beat_at_frame(&map, 52920, &beat));
}
"""
        self.run_program(body)
