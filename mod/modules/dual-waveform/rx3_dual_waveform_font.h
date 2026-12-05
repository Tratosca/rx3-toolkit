/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_DUAL_WAVEFORM_FONT_H
#define RX3_DUAL_WAVEFORM_FONT_H
/* Minimal 5x7 bitmap font and RGB565 primitives for the CDJ-style info bands.
 * Self-contained: no native text service, no allocation, clipped to the
 * 892x444 waveform window. Each row byte holds 5 pixels, bit 4 = leftmost. */

#define DW_GLYPH_W       5
#define DW_GLYPH_H       7
#define DW_GLYPH_ADVANCE 6   /* glyph width + one column of spacing */

struct dw_glyph { char ch; uint8_t rows[DW_GLYPH_H]; };

static const struct dw_glyph dw_font[] = {
    {'0', {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}},
    {'1', {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'2', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}},
    {'3', {0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e}},
    {'4', {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}},
    {'5', {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e}},
    {'6', {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}},
    {'9', {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}},
    {':', {0x00, 0x0c, 0x0c, 0x00, 0x0c, 0x0c, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00}},
    {'%', {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},
    {'A', {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'B', {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}},
    {'M', {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'P', {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}},
    {'R', {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}},
};

struct dw_canvas { uint16_t *pixels; uint32_t stride, width, height; };

static const uint8_t *dw_glyph_rows(char ch)
{
    for (unsigned int i = 0; i < sizeof(dw_font) / sizeof(dw_font[0]); i++)
        if (dw_font[i].ch == ch)
            return dw_font[i].rows;
    return 0; /* space and unknown characters draw nothing */
}

static void dw_fill_rect(const struct dw_canvas *canvas, int x, int y, int w, int h,
                         uint16_t colour)
{
    int x_end = x + w, y_end = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x_end > (int)canvas->width) x_end = (int)canvas->width;
    if (y_end > (int)canvas->height) y_end = (int)canvas->height;
    for (int row = y; row < y_end; row++) {
        uint16_t *line = canvas->pixels + (uint32_t)row * canvas->stride;
        for (int col = x; col < x_end; col++)
            line[col] = colour;
    }
}

static void dw_frame_rect(const struct dw_canvas *canvas, int x, int y, int w, int h,
                          int thickness, uint16_t colour)
{
    dw_fill_rect(canvas, x, y, w, thickness, colour);
    dw_fill_rect(canvas, x, y + h - thickness, w, thickness, colour);
    dw_fill_rect(canvas, x, y, thickness, h, colour);
    dw_fill_rect(canvas, x + w - thickness, y, thickness, h, colour);
}

static int dw_text_width(const char *text, int scale)
{
    int count = 0;
    while (text[count])
        count++;
    return count ? (count * DW_GLYPH_ADVANCE - 1) * scale : 0;
}

/* Draws at (x,y) top-left; returns the x after the text. */
static int dw_draw_text(const struct dw_canvas *canvas, int x, int y, const char *text,
                        int scale, uint16_t colour)
{
    for (; *text; text++, x += DW_GLYPH_ADVANCE * scale) {
        const uint8_t *rows = dw_glyph_rows(*text);
        if (!rows)
            continue;
        for (int row = 0; row < DW_GLYPH_H; row++)
            for (int col = 0; col < DW_GLYPH_W; col++)
                if (rows[row] & (0x10u >> col))
                    dw_fill_rect(canvas, x + col * scale, y + row * scale, scale, scale, colour);
    }
    return x;
}

/* ---- tiny formatters (no libc) ---- */
static char *dw_fmt_uint(char *out, unsigned int value, int min_digits)
{
    char digits[10];
    int count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value && count < 10);
    while (count < min_digits && count < 10)
        digits[count++] = '0';
    while (count)
        *out++ = digits[--count];
    *out = '\0';
    return out;
}

/* value/100 with two decimals, e.g. 12800 -> "128.00", -235 -> "-2.35". */
static char *dw_fmt_hundredths(char *out, int value, int show_plus)
{
    if (value < 0) {
        *out++ = '-';
        value = -value;
    } else if (show_plus) {
        *out++ = '+';
    }
    out = dw_fmt_uint(out, (unsigned int)value / 100u, 1);
    *out++ = '.';
    return dw_fmt_uint(out, (unsigned int)value % 100u, 2);
}

/* BPM x100 to one truncated decimal, as the player shows it: 13005 -> "130.0". */
static char *dw_fmt_tenths(char *out, int value_x100)
{
    unsigned int tenths = value_x100 > 0 ? (unsigned int)value_x100 / 10u : 0u;
    out = dw_fmt_uint(out, tenths / 10u, 1);
    *out++ = '.';
    return dw_fmt_uint(out, tenths % 10u, 1);
}

/* "MM:SS.t" from milliseconds; minutes are not wrapped. */
static char *dw_fmt_time(char *out, unsigned int ms, int negative)
{
    if (negative)
        *out++ = '-';
    out = dw_fmt_uint(out, ms / 60000u, 2);
    *out++ = ':';
    out = dw_fmt_uint(out, (ms / 1000u) % 60u, 2);
    *out++ = '.';
    return dw_fmt_uint(out, (ms / 100u) % 10u, 1);
}

#endif /* RX3_DUAL_WAVEFORM_FONT_H */
