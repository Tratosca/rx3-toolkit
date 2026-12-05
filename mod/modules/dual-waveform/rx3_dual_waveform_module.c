/* SPDX-License-Identifier: MPL-2.0 */
/* Dual Waveform — side-by-side zoomed waveforms.
 *
 * Registers a STATUS panel ("DUAL WAVE"; any panel also makes the core install
 * the track-load hook) and, when every guard matches, recomposes the native
 * zoomed-waveform window so deck 1 sits left and deck 2 right
 * (rx3_dual_waveform_compose.h). Any refused hook leaves the stock layout.
 * Reversible per the orchestrator contract: stop() removes every hook.
 */
#include "../core/api/rx3_module_api.h"

static const struct rx3_services *framework;

/* ---- Window handle capture (FW 1.20, rbp SHA-1 3513d34b…) ----
 * DS_GR_CreateWindow(uint32_t *handle_out, const GRWININFO *info): info is
 * 52 bytes; word 2 = width | height << 16, +0x1c = x, +0x20 = y (verified on
 * the device by logging every window creation on FW 1.20). The hook
 * only reads: it remembers the zoomed-waveform window, which the native code
 * destroys and recreates, and logs that one creation. */
#define DW_CREATE_WINDOW ((unsigned long)0x001a2634)
#define DW_WININFO_WORDS 13u

/* ldr r3,[pc,#0x34c] ; push {r4-r10,lr} — the literal load is relocated by
   install_raw_hook. */
static const uint8_t dw_create_guard[8] = {0x4c, 0x33, 0x9f, 0xe5, 0xf0, 0x47, 0x2d, 0xe9};

typedef int (*dw_create_fn)(uint32_t *, const uint32_t *);
static dw_create_fn original_create_window;
static struct installed_hook dw_create_hook;

#include "rx3_dual_waveform_compose.h"

static char *dw_put_hex(char *cursor, uint32_t value)
{
    static const char digits[] = "0123456789abcdef";
    for (int shift = 28; shift >= 0; shift -= 4)
        *cursor++ = digits[(value >> shift) & 15u];
    return cursor;
}

static char *dw_put_text(char *cursor, const char *text)
{
    while (*text)
        *cursor++ = *text++;
    return cursor;
}

static void dw_log_window(const char *prefix, uint32_t handle, const uint32_t *info)
{
    /* prefix + " h=XXXXXXXX i=" + 13 x " XXXXXXXX" */
    char line[48 + DW_WININFO_WORDS * 9u + 1u];
    char *cursor = dw_put_text(line, prefix);
    cursor = dw_put_text(cursor, " h=");
    cursor = dw_put_hex(cursor, handle);
    cursor = dw_put_text(cursor, " i=");
    for (unsigned int i = 0; i < DW_WININFO_WORDS; i++) {
        *cursor++ = ' ';
        cursor = dw_put_hex(cursor, info[i]);
    }
    *cursor = '\0';
    framework->log_line(line);
}

static int hooked_create_window(uint32_t *handle_out, const uint32_t *info)
{
    int result = original_create_window(handle_out, info);
    if (result != 0 || !info || !handle_out || !dw_is_wave_window(info))
        return result;
    __atomic_store_n(&dw_wave_handle, *handle_out, __ATOMIC_SEQ_CST);
    dw_log_window("dual-waveform: wave window", *handle_out, info);
    return result;
}

static int dw_capture_install(const struct rx3_services *services)
{
    original_create_window = (dw_create_fn)services->install_hook(
        &dw_create_hook, DW_CREATE_WINDOW, dw_create_guard, (void *)hooked_create_window);
    if (!original_create_window) {
        services->log_line("dual-waveform: CreateWindow hook refused, layout unchanged");
        return 0;
    }
    return 1;
}

static void dw_capture_remove(void)
{
    if (original_create_window && framework->uninstall_hook(&dw_create_hook))
        original_create_window = 0;
}

/* "DUAL WAVE" as explicit UTF-16 units (no host encoding assumption). */
static const uint16_t dual_waveform_label[] = {
    'D', 'U', 'A', 'L', ' ', 'W', 'A', 'V', 'E', 0
};

/* One informational widget, one row across the screen, on the STATUS tab
   (panel 3). A STATUS widget shows a caption and consumes touch without
   firing, so no fire/is_on callbacks are needed. */
static const struct rx3_pad_widget dual_waveform_widgets[] = {
    { .kind = RX3_PAD_STATUS, .weight = 1u },
};

static const uint16_t *dual_waveform_caption(unsigned int deck,
                                             unsigned int widget,
                                             unsigned int part)
{
    (void)deck; (void)widget; (void)part;
    return dual_waveform_label;
}

static const struct rx3_pad_row dual_waveform_row = {
    .panel_id = 3u,
    .tab_image = 0u,
    .scope = RX3_PAD_SCOPE_SCREEN,
    .count = 1u,
    .widgets = dual_waveform_widgets,
    .caption = dual_waveform_caption,
};

static int configured(void)
{
    const char *value = getenv("RX3_DUAL_WAVEFORM");
    return value && value[0] == '1';
}

static int start(const struct rx3_services *services)
{
    framework = services;
    if (!services->panels)
        return 0;
    /* Registering the panel both shows a visible element and makes the core
       install the track-load hook. Refuse cleanly so the orchestrator rolls
       back if the panel slot is taken. */
    if (!services->panels->register_row(&dual_waveform_row)) {
        services->log_line("dual-waveform: STATUS panel slot refused");
        return 0;
    }
    services->log_line("dual-waveform: started, STATUS panel registered");
    dw_settings_load();
    services->log_line(dw_style == DW_STYLE_CLASSIC ? "dual-waveform: style classic"
                                                    : "dual-waveform: style cdj-3000x");
    /* The layout change is optional: without every hook the native stacked
       layout stays and the STATUS panel keeps working. */
    if (services->install_hook && services->uninstall_hook &&
        dw_capture_install(services) && !dw_compose_install(services))
        dw_capture_remove();
    return 1;
}

static void stop(void)
{
    if (!framework)
        return;
    dw_compose_remove();
    dw_capture_remove();
    if (framework->panels)
        framework->panels->unregister_row(&dual_waveform_row);
}

/* On the native load thread, after the original load and the providers. */
static void track_did_load(unsigned int deck, void *reader, const void *track_info)
{
    (void)reader;
    (void)track_info;
    if (!framework || !dw_info_enabled || deck >= 2u)
        return;
    /* Layout work happens in the PLAYMODE hook, not on load. One set of raw
       values per load lets the info-band units be checked against the deck. */
    struct dw_deck_info info;
    unsigned int beats = 0;
    const struct dw_beat *grid = dw_beat_grid(deck, &beats);
    dw_read_deck(deck, &info);
    framework->log_number("dual-waveform: loaded deck", deck);
    framework->log_number("dual-waveform: total ms", info.total_ms);
    framework->log_number("dual-waveform: bpm x100", (unsigned long)info.bpm_x100);
    framework->log_number("dual-waveform: tempo raw", (unsigned long)info.tempo_x100);
    framework->log_number("dual-waveform: grid beats", beats);
    if (grid) {
        framework->log_number("dual-waveform: beat0 number", grid[0].number);
        framework->log_number("dual-waveform: beat0 bpm x100", grid[0].bpm_x100);
        framework->log_number("dual-waveform: beat0 ms", grid[0].time_ms);
    }
}

const struct rx3_module rx3_dual_waveform_module = {
    .version = RX3_MODULE_API_VERSION, .size = sizeof(struct rx3_module),
    .name = "dual-waveform", .configured = configured,
    .start = start, .stop = stop,
    .track_did_load = track_did_load
};
