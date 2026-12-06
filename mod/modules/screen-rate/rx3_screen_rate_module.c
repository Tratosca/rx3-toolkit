/* SPDX-License-Identifier: MPL-2.0 */
/* SCREEN RATE: how often the screen really updates, measured inside rbp.
 *
 * DS_HW_UpdateScreen composes the dirty windows, waits until 16 ms after the
 * previous update (usleep), then flips with DSFLIP_WAIT|DSFLIP_ONSYNC and
 * stamps the time with gettimeofday. That stamp is the one fact used here:
 * when a call changes it, the screen was updated. Observation only; nothing
 * rbp does is changed. Addresses are rbp 1.19 (cf309238), unchanged in 1.20. */
#include "../core/api/rx3_module_api.h"
#include "rx3_screen_rate_stats.h"

#define UPDATE_SCREEN ((unsigned long)0x001a6528u)
/* struct timeval rbp writes after each update (DS_HW_UpdateScreen+0x33c). */
#define LAST_UPDATE 0x0247fc3cu
#define REPORT_TICKS 100u        /* of 100 ms: one line every 10 s */

struct moment { long sec, usec; };
typedef int (*update_fn)(int, int, int, int);

static const struct rx3_services *framework;
static struct installed_hook update_hook;
static update_fn original_update;
static unsigned int callbacks, running;
static pthread_t reporter;
static int reporter_started;
/* The render thread fills windows[active]; the reporter swaps and reads the other. */
static struct screen_rate_window windows[2];
static unsigned int active;

static unsigned int elapsed_us(struct moment from, struct moment to)
{
    long seconds = to.sec - from.sec;
    long micro = to.usec - from.usec;
    if (seconds < 0 || seconds > 2 || (seconds == 0 && micro < 0))
        return 0;
    return (unsigned int)(seconds * 1000000L + micro);
}

static int hooked_update(int a, int b, int c, int d)
{
    __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    struct moment entry, before, after;
    gettimeofday(&entry, 0);
    memcpy(&before, (const void *)LAST_UPDATE, sizeof(before));
    int result = original_update(a, b, c, d);
    memcpy(&after, (const void *)LAST_UPDATE, sizeof(after));
    if ((after.sec != before.sec || after.usec != before.usec) && (before.sec || before.usec))
        screen_rate_record(&windows[__atomic_load_n(&active, __ATOMIC_SEQ_CST)],
                           elapsed_us(before, after), elapsed_us(before, entry));
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

static void *report_loop(void *unused)
{
    (void)unused;
    while (__atomic_load_n(&running, __ATOMIC_SEQ_CST)) {
        for (unsigned int i = 0; i < REPORT_TICKS && __atomic_load_n(&running, __ATOMIC_SEQ_CST); i++)
            usleep(100000u);
        unsigned int done = __atomic_load_n(&active, __ATOMIC_SEQ_CST);
        __atomic_store_n(&active, done ^ 1u, __ATOMIC_SEQ_CST);
        /* shortcut: a call that read the old index just before the swap may still
           be writing; one update takes microseconds, so 20 ms is ample. */
        usleep(20000u);
        char line[256];
        if (screen_rate_format(line, &windows[done]))
            framework->log_line(line);
        memset(&windows[done], 0, sizeof(windows[done]));
    }
    return 0;
}

static int configured(void)
{
    const char *value = getenv("RX3_SCREEN_RATE");
    return value && value[0] == '1';
}

static void stop(void)
{
    __atomic_store_n(&running, 0u, __ATOMIC_SEQ_CST);
    if (reporter_started) {
        pthread_join(reporter, 0);
        reporter_started = 0;
    }
    if (!framework || !framework->detach_hook(&update_hook))
        return;
    rx3_wait_idle(&callbacks);
    framework->release_hook(&update_hook);
}

static int start(const struct rx3_services *services)
{
    framework = services;
    memset(windows, 0, sizeof(windows));
    static const uint8_t update_guard[8] = {0xf0, 0x4f, 0x2d, 0xe9, 0xa4, 0x80, 0xa0, 0xe3};
    original_update = (update_fn)framework->install_hook(
        &update_hook, UPDATE_SCREEN, update_guard, (void *)hooked_update, (void **)&original_update);
    if (!original_update) {
        framework->log_line("screen rate: unexpected DS_HW_UpdateScreen prologue");
        return 0;
    }
    __atomic_store_n(&running, 1u, __ATOMIC_SEQ_CST);
    if (pthread_create(&reporter, 0, report_loop, 0)) {
        __atomic_store_n(&running, 0u, __ATOMIC_SEQ_CST);
        return 0;
    }
    reporter_started = 1;
    framework->log_line("screen rate: measuring, one line every 10 s while the screen moves");
    return 1;
}

const struct rx3_module rx3_screen_rate_module = {
    .version = RX3_MODULE_API_VERSION, .size = sizeof(struct rx3_module),
    .name = "screen-rate", .configured = configured, .start = start, .stop = stop
};
