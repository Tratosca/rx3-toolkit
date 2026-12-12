# SPDX-License-Identifier: MPL-2.0
"""Render the Dual Waveform settings previews with the module's own C renderer.

Compiles the module headers for the host, feeds them a synthetic 3-band
waveform and example deck values, and writes one PNG per style and time mode
to app/ui/web/. The preview therefore shows exactly what the module draws.

Usage: python3 scripts/render_dual_waveform_previews.py
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
MODULES = ROOT / "mod" / "modules"
OUTPUT = ROOT / "app" / "ui" / "web"
STYLES = ("modern", "classic")
TIMES = ("remain", "elapsed")
PREVIEW_WIDTH = 446  # half size keeps the assets small; the UI shows them scaled

HARNESS = r'''
#define RX3_PLATFORM_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#pragma GCC diagnostic ignored "-Wunused-function"
struct installed_hook { void *record; };
struct rx3_services {
    void (*log_number)(const char *, unsigned long); void (*log_line)(const char *);
    void *(*install_hook)(struct installed_hook *, unsigned long, const uint8_t[8], void *, void **);
    int (*uninstall_hook)(struct installed_hook *);
};
static const struct rx3_services *framework;
#include "dual-waveform/rx3_dual_waveform_compose.h"

static uint16_t rgb(unsigned r, unsigned g, unsigned b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* Synthetic 3-band strip: blue lows, orange mids, white highs, beat ticks. */
static void strip(uint16_t *window, unsigned stride, unsigned deck)
{
    for (unsigned c = 0; c < DW_WAVE_WIDTH; c++) {
        double beat = fmod((double)c + deck * 9.0, 36.0) / 36.0;
        double kick = exp(-beat * 6.0);
        double low = 70.0 * kick * (0.8 + 0.2 * sin(c * 0.05)) + 6.0;
        double mid = 34.0 + 18.0 * sin(c * 0.11 + deck) * sin(c * 0.023);
        double high = 14.0 + 10.0 * fabs(sin(c * 0.37));
        for (unsigned r = 0; r < DW_STRIP_HEIGHT; r++) {
            double y = fabs((double)r - 111.0);
            uint16_t colour = 0;
            if (y < high) colour = rgb(235, 235, 235);
            else if (y < mid) colour = rgb(255, 150, 40);
            else if (y < low) colour = rgb(40, 90, 230);
            if (c == DW_WAVE_WIDTH / 2) colour = rgb(255, 255, 255);
            if ((c + deck * 9) % 36 == 0 && r < 8) colour = rgb(200, 200, 200);
            window[(deck * DW_STRIP_HEIGHT + r) * stride + c] = colour;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    dw_style = !strcmp(argv[1], "classic") ? DW_STYLE_CLASSIC : DW_STYLE_MODERN;
    dw_time_elapsed = !strcmp(argv[2], "elapsed");
    static uint16_t window[DW_WAVE_HEIGHT * DW_WAVE_WIDTH];
    strip(window, DW_WAVE_WIDTH, 0);
    strip(window, DW_WAVE_WIDTH, 1);
    dw_snapshot_strips(window, DW_WAVE_WIDTH);
    dw_compose(window, DW_WAVE_WIDTH);
    const struct dw_canvas canvas = {window, DW_WAVE_WIDTH, DW_WAVE_WIDTH, DW_WAVE_HEIGHT};
    const struct dw_deck_info a = {1, 13005, 235, 83400, 287300, 3, 32};
    const struct dw_deck_info b = {1, 12650, -110, 279500, 301000, 1, 5};
    dw_draw_deck(&canvas, 0, &a);
    dw_draw_deck(&canvas, 1, &b);
    dw_fill_rect(&canvas, (int)DW_HALF_WIDTH - 1, 0, 2, (int)DW_WAVE_HEIGHT, DW_DIVIDER_RGB565);
    fwrite(window, sizeof(uint16_t), DW_WAVE_HEIGHT * DW_WAVE_WIDTH, stdout);
    return 0;
}
'''


def to_image(raw, width=892, height=444):
    pixels = bytearray()
    for i in range(0, len(raw), 2):
        value = raw[i] | (raw[i + 1] << 8)
        pixels += bytes(((value >> 11) << 3, ((value >> 5) & 63) << 2, (value & 31) << 3))
    return Image.frombytes("RGB", (width, height), bytes(pixels))


def main():
    compiler = shutil.which("clang") or shutil.which("cc")
    if not compiler:
        raise SystemExit("a host C compiler is required")
    with tempfile.TemporaryDirectory() as temporary:
        source = pathlib.Path(temporary) / "preview.c"
        binary = pathlib.Path(temporary) / "preview"
        source.write_text(HARNESS)
        subprocess.run([compiler, "-std=c11", "-O2", "-Wall", "-I", str(MODULES),
                        str(source), "-lm", "-o", str(binary)], check=True)
        for style in STYLES:
            for time in TIMES:
                raw = subprocess.run([str(binary), style, time], check=True,
                                     capture_output=True).stdout
                image = to_image(raw)
                image = image.resize((PREVIEW_WIDTH, image.height * PREVIEW_WIDTH // image.width),
                                     Image.Resampling.LANCZOS)
                target = OUTPUT / f"dual-waveform-{style}-{time}.png"
                image.save(target, optimize=True)
                print(target.relative_to(ROOT), file=sys.stderr)


if __name__ == "__main__":
    main()
