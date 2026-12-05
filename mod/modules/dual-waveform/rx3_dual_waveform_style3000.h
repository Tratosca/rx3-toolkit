/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_DUAL_WAVEFORM_STYLE3000_H
#define RX3_DUAL_WAVEFORM_STYLE3000_H
/* CDJ-3000X-inspired info bands: anti-aliased Barlow Semi Condensed glyphs
 * (rx3_dual_waveform_glyphs.h), dark panels, thin separators, slim beat
 * segments and a track progress bar that turns red near the end.
 * Original artwork; no Pioneer assets are used. */
#include "rx3_dual_waveform_glyphs.h"

#define DW3_PANEL        0x0000u   /* #000000 */
#define DW3_SEPARATOR    0x2945u   /* #282828 */
#define DW3_BADGE        0x31a6u   /* #303030 */
#define DW3_LABEL        0x8c71u   /* #8c8c8c */
#define DW3_VALUE        0xffffu
#define DW3_ACCENT       0xfc40u   /* #ff8a00 Pioneer-like orange */
#define DW3_DOWNBEAT     0xea05u   /* #e8402f */
#define DW3_SEGMENT_OFF  0x2965u   /* #2c2c2c */
#define DW3_PROGRESS     0xbdf7u   /* #bbbbbb */
#define DW3_TEMPO_SHIFT  0x5fecu   /* #5cfc60 */
#define DW3_WARN_MS      30000u
#define DW3_MARGIN       12

static const struct dw_aa_glyph *dw_aa_find(const struct dw_aa_face *face, char ch)
{
    for (unsigned int i = 0; i < face->count; i++)
        if (face->glyphs[i].ch == ch)
            return &face->glyphs[i];
    return 0;
}

static int dw_aa_width(const struct dw_aa_face *face, const char *text)
{
    int width = 0;
    for (; *text; text++) {
        const struct dw_aa_glyph *glyph = dw_aa_find(face, *text);
        width += glyph ? glyph->advance : face->height / 4;
    }
    return width;
}

static uint16_t dw_blend565(uint16_t under, uint16_t over, unsigned int alpha15)
{
    unsigned int keep = 15u - alpha15;
    unsigned int r = (((under >> 11) & 31u) * keep + ((over >> 11) & 31u) * alpha15) / 15u;
    unsigned int g = (((under >> 5) & 63u) * keep + ((over >> 5) & 63u) * alpha15) / 15u;
    unsigned int b = ((under & 31u) * keep + (over & 31u) * alpha15) / 15u;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void dw_aa_glyph_draw(const struct dw_canvas *canvas, const struct dw_aa_face *face,
                             const struct dw_aa_glyph *glyph, int x, int y, uint16_t colour)
{
    unsigned int row_bytes = (glyph->width + 1u) / 2u;
    const uint8_t *bits = face->bits + glyph->offset;
    for (int row = 0; row < face->height; row++) {
        int py = y + row;
        if (py < 0 || py >= (int)canvas->height)
            continue;
        uint16_t *line = canvas->pixels + (uint32_t)py * canvas->stride;
        for (int col = 0; col < glyph->width; col++) {
            int px = x + glyph->left + col;
            if (px < 0 || px >= (int)canvas->width)
                continue;
            uint8_t pair = bits[(unsigned int)row * row_bytes + (unsigned int)col / 2u];
            unsigned int alpha = (col & 1) ? pair & 15u : pair >> 4;
            if (alpha)
                line[px] = alpha == 15u ? colour : dw_blend565(line[px], colour, alpha);
        }
    }
}

/* Draws with the face's line box top at y; returns the x after the text. */
static int dw_aa_draw(const struct dw_canvas *canvas, const struct dw_aa_face *face,
                      int x, int y, const char *text, uint16_t colour)
{
    for (; *text; text++) {
        const struct dw_aa_glyph *glyph = dw_aa_find(face, *text);
        if (!glyph) {
            x += face->height / 4;
            continue;
        }
        dw_aa_glyph_draw(canvas, face, glyph, x, y, colour);
        x += glyph->advance;
    }
    return x;
}

static void dw_aa_draw_right(const struct dw_canvas *canvas, const struct dw_aa_face *face,
                             int right, int y, const char *text, uint16_t colour)
{
    dw_aa_draw(canvas, face, right - dw_aa_width(face, text), y, text, colour);
}

static void dw3_rounded_rect(const struct dw_canvas *canvas, int x, int y, int w, int h,
                             uint16_t colour)
{
    dw_fill_rect(canvas, x + 2, y, w - 4, h, colour);
    dw_fill_rect(canvas, x, y + 2, 2, h - 4, colour);
    dw_fill_rect(canvas, x + w - 2, y + 2, 2, h - 4, colour);
    dw_fill_rect(canvas, x + 1, y + 1, 1, 1, colour);
    dw_fill_rect(canvas, x + w - 2, y + 1, 1, 1, colour);
    dw_fill_rect(canvas, x + 1, y + h - 2, 1, 1, colour);
    dw_fill_rect(canvas, x + w - 2, y + h - 2, 1, 1, colour);
}

static void dw3_top(const struct dw_canvas *canvas, int x0, unsigned int deck,
                    const struct dw_deck_info *info)
{
    char text[24];
    const int right = x0 + (int)DW_HALF_WIDTH - DW3_MARGIN;
    dw_fill_rect(canvas, x0, 0, (int)DW_HALF_WIDTH, DW_TOP_BAND_H, DW3_PANEL);
    dw_fill_rect(canvas, x0, DW_TOP_BAND_H - 1, (int)DW_HALF_WIDTH, 1, DW3_SEPARATOR);
    /* Deck badge: number on a dark rounded tile, orange rule underneath. */
    dw3_rounded_rect(canvas, x0 + DW3_MARGIN, 8, 46, 40, DW3_BADGE);
    dw_fmt_uint(text, deck + 1u, 1);
    dw_aa_draw(canvas, &dw_face_m, x0 + DW3_MARGIN + 23 - dw_aa_width(&dw_face_m, text) / 2,
               10, text, DW3_VALUE);
    dw_fill_rect(canvas, x0 + DW3_MARGIN, 50, 46, 3, DW3_ACCENT);
    /* Tempo */
    dw_aa_draw(canvas, &dw_face_s, x0 + DW3_MARGIN, 60, "TEMPO", DW3_LABEL);
    if (info->has_track) {
        char *end = dw_fmt_hundredths(text, info->tempo_x100, 1);
        end[0] = '%';
        end[1] = '\0';
    } else {
        memcpy(text, "--", 3);
    }
    dw_aa_draw(canvas, &dw_face_m, x0 + DW3_MARGIN, 74, text,
               info->tempo_x100 ? DW3_TEMPO_SHIFT : DW3_VALUE);
    /* BPM, large, right aligned */
    if (info->has_track)
        dw_fmt_tenths(text, info->bpm_x100);
    else
        memcpy(text, "--.-", 5);
    dw_aa_draw_right(canvas, &dw_face_xl, right, -6, text, DW3_VALUE);
    dw_aa_draw_right(canvas, &dw_face_s, right, 74, "BPM", DW3_LABEL);
}

static void dw3_bottom(const struct dw_canvas *canvas, int x0, const struct dw_deck_info *info)
{
    char text[24];
    const int top = DW_BOTTOM_TOP;
    const int right = x0 + (int)DW_HALF_WIDTH - DW3_MARGIN;
    dw_fill_rect(canvas, x0, top, (int)DW_HALF_WIDTH, (int)DW_WAVE_HEIGHT - top, DW3_PANEL);
    dw_fill_rect(canvas, x0, top, (int)DW_HALF_WIDTH, 1, DW3_SEPARATOR);
    /* Beat segments */
    for (int i = 0; i < 4; i++) {
        uint16_t colour = info->beat == i + 1 ? (i == 0 ? DW3_DOWNBEAT : DW3_VALUE)
                                              : DW3_SEGMENT_OFF;
        dw_fill_rect(canvas, x0 + DW3_MARGIN + i * 46, top + 12, 40, 8, colour);
    }
    /* Bars */
    dw_aa_draw(canvas, &dw_face_s, x0 + DW3_MARGIN, top + 30, "BARS", DW3_LABEL);
    if (info->beat && info->bar) {
        char *end = dw_fmt_uint(text, (unsigned int)info->bar, 1);
        *end++ = '.';
        dw_fmt_uint(end, (unsigned int)info->beat, 1);
    } else {
        memcpy(text, "--.-", 5);
    }
    dw_aa_draw(canvas, &dw_face_m, x0 + DW3_MARGIN, top + 46, text, DW3_VALUE);
    /* Time: REMAIN (default) or TIME, minutes:seconds large, tenths smaller. */
    int remain = !dw_time_elapsed;
    unsigned int shown = info->has_track
        ? (remain ? info->total_ms - info->time_ms : info->time_ms) : 0u;
    dw_aa_draw_right(canvas, &dw_face_s, right, top + 8, remain ? "REMAIN" : "TIME", DW3_LABEL);
    char tenths[4] = {'.', '-', '\0', '\0'};
    if (info->has_track) {
        char *end = text;
        if (remain)
            *end++ = '-';
        end = dw_fmt_uint(end, shown / 60000u, 2);
        *end++ = ':';
        dw_fmt_uint(end, (shown / 1000u) % 60u, 2);
        tenths[1] = (char)('0' + (shown / 100u) % 10u);
    } else {
        memcpy(text, "--:--", 6);
    }
    int tenths_width = dw_aa_width(&dw_face_m, tenths);
    dw_aa_draw_right(canvas, &dw_face_xl, right - tenths_width, top + 14, text, DW3_VALUE);
    dw_aa_draw(canvas, &dw_face_m, right - tenths_width, top + 36, tenths, DW3_VALUE);
    /* Progress through the track; red in the last DW3_WARN_MS. */
    const int bar_x = x0 + DW3_MARGIN, bar_w = (int)DW_HALF_WIDTH - 2 * DW3_MARGIN;
    const int bar_y = (int)DW_WAVE_HEIGHT - 10;
    dw_fill_rect(canvas, bar_x, bar_y, bar_w, 4, DW3_SEGMENT_OFF);
    if (info->has_track && info->total_ms) {
        int played = (int)((unsigned long long)bar_w * info->time_ms / info->total_ms);
        int warn = info->total_ms - info->time_ms < DW3_WARN_MS;
        dw_fill_rect(canvas, bar_x, bar_y, played, 4, warn ? DW3_DOWNBEAT : DW3_PROGRESS);
    }
}

static void dw_draw_deck_3000x(const struct dw_canvas *canvas, int x0, unsigned int deck,
                               const struct dw_deck_info *info)
{
    dw3_top(canvas, x0, deck, info);
    dw3_bottom(canvas, x0, info);
}

#endif /* RX3_DUAL_WAVEFORM_STYLE3000_H */
