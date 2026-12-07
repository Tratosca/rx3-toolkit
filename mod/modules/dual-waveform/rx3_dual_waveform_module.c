/* SPDX-License-Identifier: MPL-2.0 */
/* Dual Waveform — side-by-side zoomed waveforms.
 *
 * When every guard matches, recomposes the native zoomed-waveform window so deck 1 sits left and deck 2 right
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
        &dw_create_hook, DW_CREATE_WINDOW, dw_create_guard, (void *)hooked_create_window,
        (void **)&original_create_window);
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

static int configured(void)
{
    const char *value = getenv("RX3_DUAL_WAVEFORM");
    return value && value[0] == '1';
}

static int start(const struct rx3_services *services)
{
    framework = services;
    if (!services->install_hook || !services->uninstall_hook)
        return 0;
    dw_settings_load();
    services->log_line(dw_style == DW_STYLE_CLASSIC ? "dual-waveform: style classic"
                                                    : "dual-waveform: style modern");
    /* All-or-nothing: without every hook the native stacked layout stays. */
    if (!dw_capture_install(services))
        return 0;
    if (!dw_compose_install(services)) {
        dw_capture_remove();
        return 0;
    }
    services->log_line("dual-waveform: started");
    return 1;
}

static void stop(void)
{
    if (!framework)
        return;
    dw_compose_remove();
    dw_capture_remove();
}

const struct rx3_module rx3_dual_waveform_module = {
    .version = RX3_MODULE_API_VERSION, .size = sizeof(struct rx3_module),
    .name = "dual-waveform", .configured = configured,
    .start = start, .stop = stop
};
