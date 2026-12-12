/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_MODULE_API_H
#define RX3_MODULE_API_H
#include "rx3_platform.h"
#include "rx3_hook_types.h"
#include "rx3_mix_types.h"
#include "rx3_notice_api.h"
#include "rx3_dsp.h"
#include "rx3_panel_api.h"
#include "rx3_image_api.h"
#include "rx3_text_api.h"
#include "rx3_browse_api.h"
#include "rx3_screen_api.h"
#include "rx3_input_api.h"
#include "rx3_audio_api.h"
#include "rx3_memory_api.h"
#include "rx3_loader_api.h"
#include "rx3_settings_api.h"
#include "rx3_utility_api.h"
/* Static composition contract, not a promise of a stable dynamic ABI:
 * everything is compiled in one command, so the compiler checks it.
 * All descriptors have process lifetime. Startup is serial and explicit.
 * A failed start is followed by stop, including partial installation.
 * No module calls another module or sees its descriptor/state.
 */
/* Render-thread observation; text is borrowed for this callback only. */
struct rx3_text_observation {
    unsigned int layer;
    uint16_t box[4];
    const uint16_t *text;
    unsigned int length;
};
struct rx3_services {
    void (*log_line)(const char *);
    struct rx3_mix_state (*mix_state)(unsigned int deck);
    const struct rx3_notice_service *notices;
    const struct rx3_dsp_service *dsp;
    const struct rx3_panel_service *panels;
    /* Copies BLUE (format 0, stride 1), RGB (1, stride 2), legacy 3Band
       (2, stride 3), or PWV7 (3, stride 3) columns on the native 150 Hz grid. Never
       returns a provider pointer. count must equal the complete track axis.
       Returns 0 for unavailable, count on success, UINT32_MAX for axis mismatch. */
    /* 0xfffffffe: intentional audio-only package, preserve native display.
       0xffffffff: incompatible column axis. A count=0 probe writes nothing. */
    unsigned int (*waveform)(unsigned int deck, unsigned int mask, unsigned int format, uint8_t *out, unsigned int count);
    const struct rx3_image_service *images;
    const struct rx3_browse_service *browse;
    const struct rx3_screen_service *screen;
    const struct rx3_input_service *input;
    const struct rx3_audio_service *audio;
    void (*log_number)(const char *label, unsigned long value);
    const struct rx3_memory_service *memory;
    /* Firmware bytes (at most eight) are replaced only while they still hold
       `expected`; the previous bytes survive any failure. Serial startup,
       shutdown or the render thread only. Null when unavailable. */
    int (*write_guarded)(unsigned long address, const void *expected,
                         const void *replacement, unsigned int length);
    /* The single provider behind mix_state() and waveform(). A second
       provider is refused. Readers run on render and waveform threads: no
       allocation, I/O or waiting. Provide from start(): the provider is
       withdrawn when its module stops. */
    int (*provide_mix)(struct rx3_mix_state (*)(unsigned int deck));
    int (*provide_waveform)(unsigned int (*)(unsigned int deck, unsigned int mask,
                            unsigned int format, uint8_t *out, unsigned int count));
    const struct rx3_loader_service *loader;
    const struct rx3_text_service *text;
    /* The options a module declares in its manifest (rx3_settings_api.h). */
    const struct rx3_settings_service *settings;
    /* Whether the module with this id is on in this session: in the image and
       not switched off. The core starts a descriptor only when its name is. */
    int (*module_active)(const char *id);
    /* Rows a module adds among UTILITY's own (rx3_utility_api.h). */
    const struct rx3_utility_service *utility;
    /* Install a hook for the module that is starting, only from start(). The
       last argument receives the original entry point before the detour is
       live; pass the variable the replacement calls through. When the module
       stops, the core detaches its hooks before anything else, calls stop()
       so the module can wait for its own callbacks in flight, then releases
       them. A hook that cannot be detached leaves the whole module in place. */
    void *(*hook)(struct installed_hook *, unsigned long,
                  const uint8_t[8], void *, void **);
    /* The eight stock bytes at `address`, also while a hook sits on it: what a
       module compares before it calls a native function it does not hook. */
    const uint8_t *(*stock_code)(unsigned long address);
};
struct rx3_module {
    const char *name;
    int (*configured)(void);
    int (*start)(const struct rx3_services *);
    void (*stop)(void);
    /* On the native load thread, after the original load and providers. */
    void (*track_did_load)(unsigned int deck, void *reader, const void *track_info);
    /* Audio device callback, after the native format has been established. */
    void (*audio_started)(unsigned int sample_rate);
    void (*text_observed)(const struct rx3_text_observation *);
    /* Diagnostic worker; must not mutate audio state. */
    void (*report)(void);
    /* Invalidate old metadata before the native load can publish new text. */
    void (*track_will_load)(unsigned int deck, void *reader, const void *track_info);
    /* Watcher thread, every 50 ms, even when rbp draws nothing. Return
       promptly: no allocation, I/O or waiting. */
    void (*tick)(void);
};
/* Declares a module. The core starts the modules in link order, which is
   the manifests' `order`, and stops them in reverse. */
#ifdef __APPLE__
#define RX3_MODULE_SECTION "__DATA,rx3_modules" /* host tests: Mach-O */
#else
#define RX3_MODULE_SECTION "rx3_modules"
#endif
#define RX3_MODULE(symbol, ...) \
    __attribute__((used, section(RX3_MODULE_SECTION))) \
    const struct rx3_module symbol = { __VA_ARGS__ }
#endif
