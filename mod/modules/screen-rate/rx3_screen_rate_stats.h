/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_SCREEN_RATE_STATS_H
#define RX3_SCREEN_RATE_STATS_H

/* What one report covers, and the line it becomes. No firmware address here:
   tests/test_screen_rate.py compiles and runs it on the host. */

/* A gap this long is a screen with nothing to redraw, not a slow frame. */
#define SCREEN_RATE_IDLE_US 100000u
/* rbp's own limiter waits until 16 ms after the previous update. */
#define SCREEN_RATE_BUDGET_US 16000u
/* Upper edges, in microseconds, chosen around multiples of a 16.7 ms vsync:
   one vsync lands in the second bucket, two in the fourth. */
#define SCREEN_RATE_BUCKETS 6u
static const unsigned int screen_rate_edges[SCREEN_RATE_BUCKETS - 1u] = {
    14000u, 20000u, 28000u, 37000u, 54000u
};
static const char *const screen_rate_labels[SCREEN_RATE_BUCKETS] = {
    "<14", "14-20", "20-28", "28-37", "37-54", "54+"
};

struct screen_rate_window {
    unsigned int frames;
    unsigned int busy_us;       /* sum of the intervals counted */
    unsigned int buckets[SCREEN_RATE_BUCKETS];
    unsigned int draw_us;       /* sum of the draw times */
    unsigned int draw_max_us;
    unsigned int draw_over;     /* draws past the 16 ms budget */
};

/* interval: from one screen update to the next. draw: from the first of them
   to the moment rbp asked for the second, before its limiter and vsync wait. */
static void screen_rate_record(struct screen_rate_window *w,
                               unsigned int interval_us, unsigned int draw_us)
{
    if (!interval_us || interval_us >= SCREEN_RATE_IDLE_US)
        return;
    if (draw_us > interval_us)
        draw_us = interval_us;
    unsigned int bucket = 0;
    while (bucket < SCREEN_RATE_BUCKETS - 1u && interval_us >= screen_rate_edges[bucket])
        bucket++;
    w->buckets[bucket]++;
    w->frames++;
    w->busy_us += interval_us;
    w->draw_us += draw_us;
    if (draw_us > w->draw_max_us)
        w->draw_max_us = draw_us;
    if (draw_us > SCREEN_RATE_BUDGET_US)
        w->draw_over++;
}

static char *screen_rate_text(char *out, const char *text)
{
    while (*text)
        *out++ = *text++;
    return out;
}

static char *screen_rate_dec(char *out, unsigned int value)
{
    char digits[10];
    unsigned int n = 0;
    do {
        digits[n++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value && n < sizeof(digits));
    while (n)
        *out++ = digits[--n];
    return out;
}

/* A value in tenths, written as "12.3". */
static char *screen_rate_tenths(char *out, unsigned int tenths)
{
    out = screen_rate_dec(out, tenths / 10u);
    *out++ = '.';
    *out++ = (char)('0' + tenths % 10u);
    return out;
}

/* Needs 256 bytes, enough for every count at ten digits. Returns the length, 0 when the window holds no frame. */
static unsigned int screen_rate_format(char *line, const struct screen_rate_window *w)
{
    if (!w->frames || !w->busy_us)
        return 0;
    char *out = screen_rate_text(line, "screen rate: ");
    /* frames per second in tenths; rbp shows at most ~625 frames in 10 s, so the product fits 32 bits */
    unsigned int busy = w->busy_us / 100u;
    out = screen_rate_tenths(out, busy ? w->frames * 100000u / busy : 0u);
    out = screen_rate_text(out, " fps over ");
    out = screen_rate_dec(out, w->frames);
    out = screen_rate_text(out, " frames; interval ms");
    for (unsigned int i = 0; i < SCREEN_RATE_BUCKETS; i++) {
        *out++ = ' ';
        out = screen_rate_text(out, screen_rate_labels[i]);
        *out++ = ':';
        out = screen_rate_dec(out, w->buckets[i]);
    }
    out = screen_rate_text(out, "; draw ms avg ");
    out = screen_rate_tenths(out, w->draw_us / w->frames / 100u);
    out = screen_rate_text(out, " max ");
    out = screen_rate_tenths(out, w->draw_max_us / 100u);
    out = screen_rate_text(out, ", over 16: ");
    out = screen_rate_dec(out, w->draw_over);
    *out = 0;
    return (unsigned int)(out - line);
}

#endif
