# SPDX-License-Identifier: MPL-2.0
import unittest
from tests import test_framework


class ScreenRateTests(unittest.TestCase):
    run_units = test_framework.FrameworkTests.run_units

    def test_window_buckets_and_line(self):
        self.run_units(r'''
#include "screen-rate/rx3_screen_rate_stats.h"
int main(void) {
    struct screen_rate_window w; memset(&w, 0, sizeof(w));
    char line[256];
    assert(!screen_rate_format(line, &w));            /* idle screen: no line */
    screen_rate_record(&w, 0, 0);                      /* not an interval */
    screen_rate_record(&w, SCREEN_RATE_IDLE_US, 5000); /* a pause, not a frame */
    assert(!w.frames);
    for (int i = 0; i < 58; i++) screen_rate_record(&w, 16667, 9000);
    screen_rate_record(&w, 33333, 17000);              /* one missed vsync */
    screen_rate_record(&w, 13999, 20000);              /* draw clamped to interval */
    assert(w.frames == 60 && w.buckets[1] == 58 && w.buckets[3] == 1 && w.buckets[0] == 1);
    assert(w.draw_over == 1 && w.draw_max_us == 17000);
    unsigned int n = screen_rate_format(line, &w);
    assert(n == strlen(line) && n < sizeof(line));
    assert(!strcmp(line, "screen rate: 59.1 fps over 60 frames; interval ms <14:1 14-20:58 "
                         "20-28:0 28-37:1 37-54:0 54+:0; draw ms avg 9.2 max 17.0, over 16: 1"));
    /* every count at its widest still fits the buffer */
    memset(&w, 0xff, sizeof(w));
    assert(screen_rate_format(line, &w) < sizeof(line));
    return 0;
}
''', [])
