/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_MODULE_API_H
#define RX3_MODULE_API_H
#include "rx3_platform.h"
#include "rx3_hook_types.h"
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
    const struct rx3_notice_service *notices;
    const struct rx3_dsp_service *dsp;
    const struct rx3_panel_service *panels;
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
    const struct rx3_loader_service *loader;
    const struct rx3_text_service *text;
    /* The options a module declares in its manifest (rx3_settings_api.h). */
    const struct rx3_settings_service *settings;
    /* Whether the module with this id is on in this session: in the image and
       not switched off. The core starts a descriptor only when its name is. */
    int (*module_active)(const char *id);
    /* Rows a module adds among UTILITY's own (rx3_utility_api.h). */
    const struct rx3_utility_service *utility;
    /* Install a hook for the module that is starting, only from start(); the
       core keeps its handle. The
       last argument receives the original entry point before the detour is
       live; pass the variable the replacement calls through. When the module
       stops, the core detaches its hooks before anything else, calls stop()
       so the module can wait for its own callbacks in flight, then releases
       them. A hook that cannot be detached leaves the whole module in place. */
    void *(*hook)(unsigned long address, const uint8_t guard[8],
                  void *replacement, void **original);
    /* The eight stock bytes at `address`, also while a hook sits on it: what a
       module compares before it calls a native function it does not hook. */
    const uint8_t *(*stock_code)(unsigned long address);
};
/* The services of the unit that includes this header. RX3_MODULE hands its
   address to the core, which fills it before start(): a module stores nothing. */
static const struct rx3_services *rx3_framework __attribute__((unused));
struct rx3_module {
    const char *name;
    int (*configured)(void);
    int (*start)(void);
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
    /* Filled by the core before start(). Set by RX3_MODULE. */
    const struct rx3_services **services;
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
    const struct rx3_module symbol = { .services = &rx3_framework, __VA_ARGS__ }

/* Registrations, in flat functions. Each one belongs to the module whose
   start() runs, and the core undoes it when that module stops. A missing
   service answers 0. */
#define RX3_CALL(family, entry, ...) \
    __typeof__(rx3_framework->family->entry) call = \
        rx3_framework && rx3_framework->family ? rx3_framework->family->entry : 0; \
    return call ? call(__VA_ARGS__) : 0

/* Input (rx3_input_api.h). */
static inline int rx3_on_pad(unsigned int priority, rx3_pad_handler handler)
{ RX3_CALL(input, on_pad, priority, handler); }
static inline int rx3_on_key(unsigned int priority, rx3_key_handler handler)
{ RX3_CALL(input, on_key, priority, handler); }
static inline int rx3_lights(unsigned int refresh, rx3_light_fn light)
{ RX3_CALL(input, on_lights, refresh, light); }
static inline int rx3_close_panels_on_mode_keys(void)
{ RX3_CALL(input, close_panels_on_mode_keys, ); }

/* Audio (rx3_audio_api.h). */
static inline int rx3_on_deck_stream(rx3_deck_stream_fn stream)
{ RX3_CALL(audio, on_deck_stream, stream); }
static inline int rx3_on_deck_position(rx3_deck_position_fn position)
{ RX3_CALL(audio, on_deck_position, position); }
static inline int rx3_on_master(rx3_master_fn master)
{ RX3_CALL(audio, on_master, master); }
static inline int rx3_claim_beat_fx(const struct rx3_beat_fx_client *client)
{ RX3_CALL(audio, on_beat_fx, client); }

/* Images (rx3_image_api.h). */
static inline unsigned int rx3_recolour(unsigned int source, uint16_t from, uint16_t to)
{ RX3_CALL(images, recolour, source, from, to); }
static inline unsigned int rx3_bitmap(unsigned int source, const uint16_t *pixels,
                                      unsigned int width, unsigned int height)
{ RX3_CALL(images, bitmap, source, pixels, width, height); }
static inline int rx3_use_image_variants(const struct rx3_image_policy *policy)
{ RX3_CALL(images, use_variants, policy); }
static inline int rx3_replace_image(unsigned int image, const uint16_t *dark, const uint16_t *light,
                                    unsigned int width, unsigned int height)
{ RX3_CALL(images, replace, image, dark, light, width, height); }

/* Text (rx3_text_api.h). */
static inline int rx3_use_text_policy(const struct rx3_text_policy *policy)
{ RX3_CALL(text, use_policy, policy); }

/* Panels (rx3_panel_api.h). */
static inline int rx3_register_row(const struct rx3_pad_row *row)
{ RX3_CALL(panels, register_row, row); }

/* Screen (rx3_screen_api.h). */
static inline int rx3_claim_screen(const struct rx3_screen_client *client)
{ RX3_CALL(screen, claim, client); }

/* UTILITY rows (rx3_utility_api.h). */
static inline int rx3_add_utility_row(const struct rx3_utility_choice *row)
{ RX3_CALL(utility, add_row, row); }

/* BROWSE (rx3_browse_api.h). */
static inline int rx3_add_column(const struct rx3_browse_column *column)
{ RX3_CALL(browse, add_column, column); }
static inline int rx3_add_marker(const struct rx3_browse_marker *marker)
{ RX3_CALL(browse, add_marker, marker); }

/* Native hooks: rx3_services.hook above. */
static inline void *rx3_hook(unsigned long address, const uint8_t guard[8],
                             void *replacement, void **original)
{
    return rx3_framework && rx3_framework->hook ?
        rx3_framework->hook(address, guard, replacement, original) : 0;
}
#endif
