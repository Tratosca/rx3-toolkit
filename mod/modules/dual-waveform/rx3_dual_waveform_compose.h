/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_DUAL_WAVEFORM_COMPOSE_H
#define RX3_DUAL_WAVEFORM_COMPOSE_H
/* Side-by-side composition of the zoomed waveforms.
 *
 * Device-verified layout (FW 1.20 probe): ui_PLAYMODE_Set owns window id 79,
 * 892x444 at (190,47), RGB565. Deck d occupies rows 222*d..222*d+221, the
 * playhead sits at the horizontal centre (CopyCueBufferToWinBuffer).
 *
 * After the native call has redrawn that window, the deck strips are
 * snapshotted (centre 446 columns only) and recomposed in place:
 *   left half  = deck 1 centre crop, native height, info above/below
 *   right half = deck 2 centre crop, native height, info above/below
 * Each deck keeps its playhead centred in its own half. Colours, cues and the
 * beat grid are native pixels, so nothing is re-rendered. Info bands:
 * rx3_dual_waveform_info.h.
 *
 * The recomposition only runs when the native code unlocked that window
 * during the same call; an early-returning call leaves the last composite in
 * place instead of reading it back as a source. */
#define DW_PLAYMODE_SET   ((unsigned long)0x0024fb80)
#define DW_LOCK_WINDOW    ((unsigned long)0x001a1c48)
#define DW_UNLOCK_WINDOW  ((unsigned long)0x001a1cb0)

#define DW_WAVE_WIDTH     892u
#define DW_WAVE_HEIGHT    444u
#define DW_STRIP_HEIGHT   222u
#define DW_HALF_WIDTH     (DW_WAVE_WIDTH / 2u)          /* 446 */
#define DW_CROP_OFFSET    (DW_HALF_WIDTH / 2u)          /* 223: keeps playhead centred */
#define DW_DIVIDER_RGB565 0x4208u
#define DW_STAT_EVERY     600u

/* push {r4-r11,lr} ; vpush {d8,d9} */
static const uint8_t dw_playmode_guard[8] = {0xf0, 0x4f, 0x2d, 0xe9, 0x04, 0x8b, 0x2d, 0xed};
/* ldr r3,[pc,#0x5c] ; push {r4,lr} — literal load relocated by install_raw_hook */
static const uint8_t dw_unlock_guard[8] = {0x5c, 0x30, 0x9f, 0xe5, 0x10, 0x40, 0x2d, 0xe9};
/* push {r3,r4,r5,lr} ; mov r4,r0 — only read, never hooked */
static const uint8_t dw_lock_window_guard[8] = {0x38, 0x40, 0x2d, 0xe9, 0x00, 0x40, 0xa0, 0xe1};

typedef void (*dw_playmode_fn)(void);
typedef int (*dw_unlock_fn)(uint32_t);
typedef int (*dw_lock_fn)(uint32_t, uint16_t **, uint32_t *);

static dw_playmode_fn original_playmode_set;
static dw_unlock_fn original_unlock_window;
static struct installed_hook dw_playmode_hook;
static struct installed_hook dw_unlock_hook;

/* Native wave window handle, captured from DS_GR_CreateWindow (size match). */
static volatile uint32_t dw_wave_handle;
/* Set by the unlock hook when the native code finished drawing that window. */
static volatile unsigned int dw_wave_unlocked;
static volatile unsigned int dw_compose_count;
static volatile unsigned int dw_skip_count;

/* Centre crop of both strips: [deck][row][column], 2 x 222 x 446 RGB565. */
static uint16_t dw_snapshot[2][DW_STRIP_HEIGHT][DW_HALF_WIDTH];

static int dw_is_wave_window(const uint32_t *info)
{
    uint32_t size = info[2];
    return (size & 0xffffu) == DW_WAVE_WIDTH && (size >> 16) == DW_WAVE_HEIGHT;
}

static int hooked_unlock_window(uint32_t handle)
{
    if (handle && handle == dw_wave_handle)
        __atomic_store_n(&dw_wave_unlocked, 1u, __ATOMIC_SEQ_CST);
    return original_unlock_window(handle);
}

static void dw_snapshot_strips(const uint16_t *pixels, uint32_t stride)
{
    for (unsigned int deck = 0; deck < 2u; deck++) {
        for (unsigned int row = 0; row < DW_STRIP_HEIGHT; row++) {
            const uint16_t *source =
                pixels + (deck * DW_STRIP_HEIGHT + row) * stride + DW_CROP_OFFSET;
            memcpy(dw_snapshot[deck][row], source, DW_HALF_WIDTH * sizeof(uint16_t));
        }
    }
}

#include "rx3_dual_waveform_info.h"

/* Waveforms at native height (1:1, rows DW_WAVE_TOP..+221), info bands
   above and below, a divider between the decks over the full height. */
static void dw_compose(uint16_t *pixels, uint32_t stride)
{
    for (unsigned int row = 0; row < DW_STRIP_HEIGHT; row++) {
        uint16_t *line = pixels + (DW_WAVE_TOP + row) * stride;
        memcpy(line, dw_snapshot[0][row], DW_HALF_WIDTH * sizeof(uint16_t));
        memcpy(line + DW_HALF_WIDTH, dw_snapshot[1][row], DW_HALF_WIDTH * sizeof(uint16_t));
    }
    const struct dw_canvas canvas = {pixels, stride, DW_WAVE_WIDTH, DW_WAVE_HEIGHT};
    dw_draw_info(&canvas);
    dw_fill_rect(&canvas, (int)DW_HALF_WIDTH - 1, 0, 2, (int)DW_WAVE_HEIGHT, DW_DIVIDER_RGB565);
}

static void dw_note(volatile unsigned int *counter, const char *label)
{
    unsigned int value = __sync_add_and_fetch(counter, 1u);
    if (value == 1u || value % DW_STAT_EVERY == 0u)
        framework->log_number(label, value);
}

static void dw_recompose_window(void)
{
    uint32_t handle = dw_wave_handle;
    uint16_t *pixels = 0;
    uint32_t pitch_bytes = 0;
    if (!handle || ((dw_lock_fn)DW_LOCK_WINDOW)(handle, &pixels, &pitch_bytes) != 0)
        return;
    uint32_t stride = pitch_bytes / sizeof(uint16_t);
    if (pixels && stride >= DW_WAVE_WIDTH) {
        dw_snapshot_strips(pixels, stride);
        dw_compose(pixels, stride);
        dw_note(&dw_compose_count, "dual-waveform: composed frames");
    }
    original_unlock_window(handle);
}

static void hooked_playmode_set(void)
{
    __atomic_store_n(&dw_wave_unlocked, 0u, __ATOMIC_SEQ_CST);
    original_playmode_set();
    if (__sync_val_compare_and_swap(&dw_wave_unlocked, 1u, 0u) == 1u)
        dw_recompose_window();
    else
        dw_note(&dw_skip_count, "dual-waveform: calls without redraw");
}

/* All-or-nothing: without both hooks the native layout stays untouched. */
static int dw_compose_install(const struct rx3_services *services)
{
    if (memcmp((const void *)DW_LOCK_WINDOW, dw_lock_window_guard, 8u)) {
        services->log_line("dual-waveform: LockWindow guard mismatch, layout unchanged");
        return 0;
    }
    original_unlock_window = (dw_unlock_fn)services->install_hook(
        &dw_unlock_hook, DW_UNLOCK_WINDOW, dw_unlock_guard, (void *)hooked_unlock_window,
        (void **)&original_unlock_window);
    if (!original_unlock_window) {
        services->log_line("dual-waveform: UnlockWindow hook refused, layout unchanged");
        return 0;
    }
    original_playmode_set = (dw_playmode_fn)services->install_hook(
        &dw_playmode_hook, DW_PLAYMODE_SET, dw_playmode_guard, (void *)hooked_playmode_set,
        (void **)&original_playmode_set);
    if (!original_playmode_set) {
        services->log_line("dual-waveform: PLAYMODE_Set hook refused, layout unchanged");
        if (services->uninstall_hook(&dw_unlock_hook))
            original_unlock_window = 0;
        return 0;
    }
    services->log_line("dual-waveform: side-by-side compositor installed");
    (void)dw_info_install(services); /* optional: bands draw "--" without it */
    return 1;
}

/* PLAYMODE first, so no compose can start against a removed unlock hook. */
static void dw_compose_remove(void)
{
    if (original_playmode_set && framework->uninstall_hook(&dw_playmode_hook))
        original_playmode_set = 0;
    if (original_unlock_window && framework->uninstall_hook(&dw_unlock_hook))
        original_unlock_window = 0;
}

#endif /* RX3_DUAL_WAVEFORM_COMPOSE_H */
