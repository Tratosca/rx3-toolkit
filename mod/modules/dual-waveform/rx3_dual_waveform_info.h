/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_DUAL_WAVEFORM_INFO_H
#define RX3_DUAL_WAVEFORM_INFO_H
/* CDJ-style info bands above and below each deck's waveform.
 *
 * Data comes only from native getters, called (never hooked) after their
 * guard bytes matched at install time (FW 1.20, rbp SHA-1 3513d34b…):
 *   UiGetPlayBpm(deck)        BPM x 100, 0xffff = none (as in now-playing)
 *   UiGetPlayTempoRate(deck)  int16, 0.01 % (native ComputeDispTempo)
 *   UiGetPlayTime(deck)       position in ms (native ComputeDispTime)
 *   UiGetPlayTotalTime(deck)  track length in ms
 *   PlayEngine::_singletonInstance -> getBeatPosInfo(deck) -> BeatPosition:
 *     +0x34/+0x38 begin/end of std::vector<myBeat>, myBeat = 8 bytes
 *     {u16 beat-in-bar 1..4, u16 BPM x 100, u32 time ms} (rekordbox PQTZ).
 * Anything missing or implausible is drawn as "--" instead of guessed. */
#include "rx3_dual_waveform_font.h"

#define DW_UI_GET_PLAY_TIME        ((unsigned long)0x000fcf7c)
#define DW_UI_GET_PLAY_TOTAL_TIME  ((unsigned long)0x000fcfa4)
#define DW_UI_GET_PLAY_BPM         ((unsigned long)0x000fd1fc)
#define DW_UI_GET_PLAY_TEMPO_RATE  ((unsigned long)0x000fd2dc)
#define DW_PLAYENGINE_BEATPOS      ((unsigned long)0x0005f5bc)
#define DW_PLAYENGINE_INSTANCE     ((unsigned long)0x011497d0)
#define DW_BEATPOS_BEGIN           0x34u
#define DW_BEATPOS_END             0x38u
#define DW_BEAT_LIMIT              65536u
#define DW_BPM_NONE                0xffff

static const uint8_t dw_ui_get_play_time_guard[8]   = {0x1c, 0x30, 0x9f, 0xe5, 0x00, 0x10, 0xa0, 0xe1};
static const uint8_t dw_ui_get_play_total_time_guard[8]  = {0x08, 0x40, 0x2d, 0xe9, 0x00, 0x10, 0xa0, 0xe1};
static const uint8_t dw_ui_get_play_bpm_guard[8]    = {0x08, 0x40, 0x2d, 0xe9, 0x00, 0x10, 0xa0, 0xe1};
static const uint8_t dw_ui_get_play_tempo_rate_guard[8]  = {0x24, 0x30, 0x9f, 0xe5, 0x00, 0x10, 0xa0, 0xe1};
static const uint8_t dw_playengine_beatpos_guard[8]     = {0x0c, 0x30, 0x90, 0xe5, 0x10, 0x20, 0x90, 0xe5};

typedef int (*dw_deck_int_fn)(unsigned int deck);
typedef const void *(*dw_beatpos_fn)(const void *engine, unsigned int deck);

struct dw_beat { uint16_t number; uint16_t bpm_x100; uint32_t time_ms; };
_Static_assert(sizeof(struct dw_beat) == 8u, "myBeat stride");

struct dw_deck_info {
    int has_track;
    int bpm_x100;
    int tempo_x100;
    unsigned int time_ms;
    unsigned int total_ms;
    int beat;          /* 1..4, 0 = unknown */
    int bar;           /* 1-based bar since the first downbeat, 0 = before/unknown */
};

static int dw_info_enabled;

/* User settings from the toolkit (module.sh exports them; read once in start). */
enum dw_style { DW_STYLE_3000X = 0, DW_STYLE_CLASSIC = 1 };
static int dw_style = DW_STYLE_3000X;
static int dw_time_elapsed; /* 0 = remaining time large (default), 1 = elapsed */

static int dw_equals(const char *a, const char *b)
{
    if (!a)
        return 0;
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void dw_settings_load(void)
{
    const char *style = getenv("RX3_DUAL_WAVEFORM_STYLE");
    const char *time = getenv("RX3_DUAL_WAVEFORM_TIME");
    dw_style = dw_equals(style, "classic") ? DW_STYLE_CLASSIC : DW_STYLE_3000X;
    dw_time_elapsed = dw_equals(time, "elapsed");
}

/* Layout inside the 892x444 window. */
#define DW_TOP_BAND_H     110
#define DW_WAVE_TOP       DW_TOP_BAND_H
#define DW_BOTTOM_TOP     (DW_WAVE_TOP + (int)DW_STRIP_HEIGHT)    /* 332 */
#define DW_MARGIN         12

#define DW_RGB_BLACK      0x0000u
#define DW_RGB_WHITE      0xffffu
#define DW_RGB_GREY       0x8410u
#define DW_RGB_DARK       0x2104u
#define DW_RGB_RED        0xf800u
#define DW_RGB_ORANGE     0xfd20u
#define DW_RGB_GREEN      0x07e0u

static int dw_info_install(const struct rx3_services *services)
{
    dw_info_enabled =
        !memcmp((const void *)DW_UI_GET_PLAY_TIME, dw_ui_get_play_time_guard, 8u) &&
        !memcmp((const void *)DW_UI_GET_PLAY_TOTAL_TIME, dw_ui_get_play_total_time_guard, 8u) &&
        !memcmp((const void *)DW_UI_GET_PLAY_BPM, dw_ui_get_play_bpm_guard, 8u) &&
        !memcmp((const void *)DW_UI_GET_PLAY_TEMPO_RATE, dw_ui_get_play_tempo_rate_guard, 8u) &&
        !memcmp((const void *)DW_PLAYENGINE_BEATPOS, dw_playengine_beatpos_guard, 8u);
    services->log_line(dw_info_enabled ? "dual-waveform: CDJ info bands enabled"
                                       : "dual-waveform: info getter guard mismatch, bands blank");
    return dw_info_enabled;
}

/* Returns the beat grid or 0. The vector is read in place on the UI thread,
   exactly like the native UI reads it; nothing is retained across frames. */
static const struct dw_beat *dw_beat_grid(unsigned int deck, unsigned int *count)
{
    const void *engine = *(const void *const *)DW_PLAYENGINE_INSTANCE;
    if (!engine)
        return 0;
    const uint8_t *position = ((dw_beatpos_fn)DW_PLAYENGINE_BEATPOS)(engine, deck);
    if (!position)
        return 0;
    const struct dw_beat *begin = *(const struct dw_beat *const *)(position + DW_BEATPOS_BEGIN);
    const struct dw_beat *end = *(const struct dw_beat *const *)(position + DW_BEATPOS_END);
    if (!begin || end <= begin || ((unsigned long)begin & 3u))
        return 0;
    unsigned long n = (unsigned long)(end - begin);
    if (n >= DW_BEAT_LIMIT)
        return 0;
    *count = (unsigned int)n;
    return begin;
}

/* Pure: beat-in-bar and bar number at time_ms. Exposed for host tests. */
static void dw_locate_beat(const struct dw_beat *grid, unsigned int count,
                           unsigned int time_ms, int *beat, int *bar)
{
    *beat = 0;
    *bar = 0;
    if (!grid || !count || time_ms < grid[0].time_ms)
        return;
    unsigned int low = 0, high = count - 1u;
    while (low < high) {                       /* last beat with time <= now */
        unsigned int mid = low + (high - low + 1u) / 2u;
        if (grid[mid].time_ms <= time_ms)
            low = mid;
        else
            high = mid - 1u;
    }
    unsigned int number = grid[low].number;
    if (number < 1u || number > 4u)
        return;
    *beat = (int)number;
    unsigned int first = 0;
    while (first < count && first < 4u && grid[first].number != 1u)
        first++;
    if (first < count && low >= first)
        *bar = (int)((low - first) / 4u) + 1;
}

static void dw_read_deck(unsigned int deck, struct dw_deck_info *info)
{
    memset(info, 0, sizeof(*info));
    if (!dw_info_enabled)
        return;
    int bpm = ((dw_deck_int_fn)DW_UI_GET_PLAY_BPM)(deck);
    int total = ((dw_deck_int_fn)DW_UI_GET_PLAY_TOTAL_TIME)(deck);
    info->has_track = bpm != DW_BPM_NONE && bpm > 0 && total > 0;
    if (!info->has_track)
        return;
    info->bpm_x100 = bpm;
    info->tempo_x100 = (int16_t)((dw_deck_int_fn)DW_UI_GET_PLAY_TEMPO_RATE)(deck);
    info->total_ms = (unsigned int)total;
    int now = ((dw_deck_int_fn)DW_UI_GET_PLAY_TIME)(deck);
    info->time_ms = now > 0 ? (unsigned int)now : 0u;
    if (info->time_ms > info->total_ms)
        info->time_ms = info->total_ms;
    unsigned int count = 0;
    const struct dw_beat *grid = dw_beat_grid(deck, &count);
    dw_locate_beat(grid, count, info->time_ms, &info->beat, &info->bar);
}

/* ---- classic (CDJ-2000-like) drawing ---- */
static void dw_draw_top_band(const struct dw_canvas *canvas, int x0, unsigned int deck,
                             const struct dw_deck_info *info)
{
    char text[24];
    dw_fill_rect(canvas, x0, 0, (int)DW_HALF_WIDTH, DW_TOP_BAND_H, DW_RGB_BLACK);
    /* Deck badge */
    dw_frame_rect(canvas, x0 + DW_MARGIN, 10, 44, 52, 3, DW_RGB_ORANGE);
    dw_fmt_uint(text, deck + 1u, 1);
    dw_draw_text(canvas, x0 + DW_MARGIN + 12, 19, text, 5, DW_RGB_ORANGE);
    /* BPM, right aligned, large */
    if (info->has_track)
        dw_fmt_tenths(text, info->bpm_x100);
    else
        memcpy(text, "--.-", 5);
    int width = dw_text_width(text, 6);
    dw_draw_text(canvas, x0 + (int)DW_HALF_WIDTH - DW_MARGIN - width, 8, text, 6, DW_RGB_WHITE);
    dw_draw_text(canvas, x0 + (int)DW_HALF_WIDTH - DW_MARGIN - dw_text_width("BPM", 2),
                 58, "BPM", 2, DW_RGB_GREY);
    /* Tempo, under the badge */
    if (info->has_track) {
        char *end = dw_fmt_hundredths(text, info->tempo_x100, 1);
        end[0] = '%';
        end[1] = '\0';
    } else {
        memcpy(text, "--%", 4);
    }
    dw_draw_text(canvas, x0 + DW_MARGIN, 76, text, 3,
                 info->tempo_x100 ? DW_RGB_GREEN : DW_RGB_WHITE);
}

static void dw_draw_bottom_band(const struct dw_canvas *canvas, int x0,
                                const struct dw_deck_info *info)
{
    char text[24];
    const int top = DW_BOTTOM_TOP;
    dw_fill_rect(canvas, x0, top, (int)DW_HALF_WIDTH, (int)DW_WAVE_HEIGHT - top, DW_RGB_BLACK);
    /* Four beat boxes, CDJ style: downbeat red, others white. */
    for (int i = 0; i < 4; i++) {
        int bx = x0 + DW_MARGIN + i * 50;
        uint16_t lit = i == 0 ? DW_RGB_RED : DW_RGB_WHITE;
        if (info->beat == i + 1)
            dw_fill_rect(canvas, bx, top + 12, 42, 26, lit);
        else
            dw_frame_rect(canvas, bx, top + 12, 42, 26, 2, DW_RGB_DARK);
    }
    /* BAR bar.beat */
    dw_draw_text(canvas, x0 + 226, top + 18, "BAR", 2, DW_RGB_GREY);
    if (info->beat && info->bar) {
        char *end = dw_fmt_uint(text, (unsigned int)info->bar, 1);
        *end++ = '.';
        dw_fmt_uint(end, (unsigned int)info->beat, 1);
    } else {
        memcpy(text, "--.-", 5);
    }
    dw_draw_text(canvas, x0 + (int)DW_HALF_WIDTH - DW_MARGIN - dw_text_width(text, 4),
                 top + 12, text, 4, DW_RGB_WHITE);
    /* Elapsed (left, small) and remaining (right, large) */
    if (info->has_track) {
        unsigned int remaining = info->total_ms - info->time_ms;
        dw_fmt_time(text, dw_time_elapsed ? remaining : info->time_ms, dw_time_elapsed);
        dw_draw_text(canvas, x0 + DW_MARGIN, top + 66, text, 3, DW_RGB_GREY);
        dw_fmt_time(text, dw_time_elapsed ? info->time_ms : remaining, !dw_time_elapsed);
    } else {
        memcpy(text, "--:--.-", 8);
    }
    dw_draw_text(canvas, x0 + (int)DW_HALF_WIDTH - DW_MARGIN - dw_text_width(text, 4),
                 top + 60, text, 4, DW_RGB_WHITE);
}

#include "rx3_dual_waveform_style3000.h"

static void dw_draw_deck(const struct dw_canvas *canvas, unsigned int deck,
                         const struct dw_deck_info *info)
{
    int x0 = (int)(deck * DW_HALF_WIDTH);
    if (dw_style == DW_STYLE_CLASSIC) {
        dw_draw_top_band(canvas, x0, deck, info);
        dw_draw_bottom_band(canvas, x0, info);
    } else {
        dw_draw_deck_3000x(canvas, x0, deck, info);
    }
}

static void dw_draw_info(const struct dw_canvas *canvas)
{
    for (unsigned int deck = 0; deck < 2u; deck++) {
        struct dw_deck_info info;
        dw_read_deck(deck, &info);
        dw_draw_deck(canvas, deck, &info);
    }
}

#endif /* RX3_DUAL_WAVEFORM_INFO_H */
