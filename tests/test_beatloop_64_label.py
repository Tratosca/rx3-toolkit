# SPDX-License-Identifier: MPL-2.0
"""The 64 pad label is composed on the deck from the player's own 16, 4 and 32.

The composer is plain C over arrays, compiled here for the computer and run on
synthetic labels: grey blocks for digits on a ground, with and without the lit
variant's frame. No Pioneer artwork is needed or used.
"""

import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

PROGRAM = r'''
#include <assert.h>
#include <stdio.h>
#include "beatloop-64/rx3_beatloop_64_label.h"

#define G 0x2104u
#define INK 0xffffu
#define FRAME 0x03fcu

static void blank(unsigned short *px, int framed)
{
    for (unsigned int i = 0; i < BL64_PIXELS; i++) px[i] = G;
    if (!framed) return;
    for (unsigned int x = 0; x < BL64_W; x++) px[x] = px[(BL64_H - 1) * BL64_W + x] = FRAME;
    for (unsigned int y = 0; y < BL64_H; y++) px[y * BL64_W] = px[y * BL64_W + BL64_W - 1] = FRAME;
}

/* A digit: columns [from, to), rows 4..15, each column a different shade so a
   copied column can be recognised. */
static void digit(unsigned short *px, unsigned int from, unsigned int to, unsigned short base)
{
    for (unsigned int y = 4; y < 16; y++)
        for (unsigned int x = from; x < to; x++) px[y * BL64_W + x] = (unsigned short)(base + (x - from));
}

static unsigned short a32[BL64_PIXELS], a16[BL64_PIXELS], a4[BL64_PIXELS], out[BL64_PIXELS];

static void check(int framed)
{
    blank(a32, framed); digit(a32, 67, 75, 0xa000); digit(a32, 76, 83, 0xb000);   /* 3 and 2 */
    blank(a16, framed); digit(a16, 68, 72, 0x3000); digit(a16, 76, 83, 0x6000);   /* 1 and 6 */
    blank(a4, framed);  digit(a4, 71, 79, 0x4000);                                /* 4 */
    assert(bl64_compose(a32, a16, a4, out) == 1);

    struct bl64_run r[3];
    assert(bl64_runs(out, r, 3) == 2);
    /* 6 then 4, one column apart like 3 and 2, centred where 32 is. */
    assert(r[0].to - r[0].from == 7 && r[1].to - r[1].from == 8);
    assert(r[1].from - r[0].to == 76 - 75);
    assert(r[0].from + r[1].to == 67 + 83);
    for (unsigned int y = 4; y < 16; y++) {
        for (unsigned int k = 0; k < 7; k++) assert(out[y * BL64_W + r[0].from + k] == 0x6000 + k);
        for (unsigned int k = 0; k < 8; k++) assert(out[y * BL64_W + r[1].from + k] == 0x4000 + k);
    }
    /* Nothing of 3 or 2 is left, and the frame and ground are 32's. */
    for (unsigned int i = 0; i < BL64_PIXELS; i++) {
        assert((out[i] & 0xf000u) != 0xa000u && (out[i] & 0xf000u) != 0xb000u);
        unsigned int x = i % BL64_W, y = i / BL64_W;
        if (y < BL64_TOP || y >= BL64_BOTTOM || x < BL64_LEFT || x >= BL64_RIGHT)
            assert(out[i] == a32[i]);
    }
}

int main(void)
{
    check(0);
    check(1);

    /* A source of another shape is refused and out is left alone. */
    for (unsigned int i = 0; i < BL64_PIXELS; i++) out[i] = 0x5555u;
    blank(a4, 0); digit(a4, 60, 64, 0x4000); digit(a4, 70, 74, 0x4000);         /* two runs */
    assert(bl64_compose(a32, a16, a4, out) == 0);
    blank(a4, 0);                                                               /* no ink */
    assert(bl64_compose(a32, a16, a4, out) == 0);
    blank(a4, 0); digit(a4, 71, 79, 0x4000);
    for (unsigned int i = 0; i < BL64_PIXELS; i++) a16[i] = 0x0841u;             /* other ground */
    assert(bl64_compose(a32, a16, a4, out) == 0);
    for (unsigned int i = 0; i < BL64_PIXELS; i++) assert(out[i] == 0x5555u);
    puts("ok");
    return 0;
}
'''


class BeatLoop64LabelTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("clang"), "C compiler required")
    def test_composes_64_from_16_and_4_where_32_sits(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory)
            (path / "label.c").write_text(PROGRAM, encoding="utf-8")
            subprocess.run(
                ["clang", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                 "-I", str(ROOT / "mod/modules"), str(path / "label.c"), "-o", str(path / "label")],
                check=True, capture_output=True,
            )
            result = subprocess.run([str(path / "label")], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
