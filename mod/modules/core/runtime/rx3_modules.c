/* SPDX-License-Identifier: MPL-2.0 */
#include "../api/rx3_module_api.h"
#include "rx3_modules.h"
#include "../services/rx3_hooks.h"
#include "../services/rx3_log.h"
#include "../services/rx3_notice.h"
#include "../services/rx3_input.h"
#include "../services/rx3_images.h"
#include "../services/rx3_audio.h"
#include "../services/rx3_text.h"
#include "../services/rx3_browse.h"
#include "../services/rx3_panels.h"
#include "../services/rx3_screen.h"
/* The descriptors RX3_MODULE puts in one section, bounded by the linker. */
#ifdef __APPLE__
extern const struct rx3_module rx3_modules_begin[] __asm("section$start$__DATA$rx3_modules");
extern const struct rx3_module rx3_modules_end[] __asm("section$end$__DATA$rx3_modules");
#else
extern const struct rx3_module rx3_modules_begin[] __asm("__start_rx3_modules")
    __attribute__((visibility("hidden")));
extern const struct rx3_module rx3_modules_end[] __asm("__stop_rx3_modules")
    __attribute__((visibility("hidden")));
#endif
#define MODULE_COUNT ((unsigned int)(rx3_modules_end - rx3_modules_begin))
#define RX3_MODULE_LIMIT 32u
static const struct rx3_settings_service *live_settings;
/* module-api.sh exports "key-sync.range" as RX3_SETTING_KEY_SYNC__RANGE. */
static const char *session_setting(const char *key)
{
    static const char prefix[] = "RX3_SETTING_";
    char name[128];
    unsigned int n = 0;
    for (; prefix[n]; n++) name[n] = prefix[n];
    for (; *key; key++) {
        if (n + 3u > sizeof(name)) return 0;
        if (*key == '.') name[n++] = '_', name[n++] = '_';
        else if (*key == '-') name[n++] = '_';
        else name[n++] = *key >= 'a' && *key <= 'z' ? (char)(*key - 'a' + 'A') : *key;
    }
    name[n] = 0;
    return getenv(name);
}
static const char *setting(const char *key)
{
    if (!key) return 0;
    const char *value = live_settings ? live_settings->value(key) : 0;
    return value ? value : session_setting(key);
}
static const struct rx3_settings_service settings = { setting };
/* Not const: the firmware writer is bound by the core at startup, so host
   builds of this unit never link the ARM instruction adapter. */
static struct rx3_services services = {
    .log_line = log_line, .notices = &rx3_notices,
    .dsp = &rx3_dsp, .log_number = rx3_log_number,
    .memory = &rx3_memory, .loader = &rx3_loader, .settings = &settings,
    .module_active = rx3_module_active
    /* The other services are bound below, with their owner-less entries. */
};

/* What each module registers while it starts, so the core can release it
   when the module stops. Startup is serial: `starting` is the module whose
   start() runs, and its descriptor is the owner the services see. */
enum owned_kind {
    OWNED_HOOK, OWNED_INPUT, OWNED_IMAGES, OWNED_VARIANTS, OWNED_NATIVE, OWNED_DECK_STREAM,
    OWNED_DECK_POSITION, OWNED_MASTER, OWNED_BEAT_FX, OWNED_TEXT, OWNED_BROWSE, OWNED_ROW,
    OWNED_SCREEN, OWNED_UTILITY
};
struct owned {
    const void *item;
    unsigned char module, kind;
};
#define RX3_OWNED_LIMIT 96u
static struct owned owned[RX3_OWNED_LIMIT];
static unsigned int owned_count;
static int starting = -1;
static int (*utility_add)(const struct rx3_utility_choice *);
static void (*utility_drop)(const struct rx3_utility_choice *);

/* The owner for a registration, or 0 outside start() or when the record is
   full: then nothing is registered, and the module's start fails. */
static const void *owner(void)
{
    if (starting < 0 || owned_count >= RX3_OWNED_LIMIT) return 0;
    return &rx3_modules_begin[starting];
}
static int own(unsigned int kind, const void *item)
{
    owned[owned_count].item = item;
    owned[owned_count].module = (unsigned char)starting;
    owned[owned_count].kind = (unsigned char)kind;
    owned_count++;
    return 1;
}

/* The modules' hook handles. A live handle never moves; a slot is free
   again once its hook is released. */
static struct installed_hook hook_handles[RX3_HOOK_LIMIT];
static void *hook(unsigned long address, const uint8_t guard[8], void *replacement,
                  void **original)
{
    if (!owner()) return 0;
    struct installed_hook *handle = 0;
    for (unsigned int i = 0; i < RX3_HOOK_LIMIT && !handle; i++)
        if (!hook_handles[i].record) handle = &hook_handles[i];
    if (!handle) {
        rx3_log_number("hook refused, every handle in use: address = ", address);
        return 0;
    }
    void *entry = install_hook(handle, address, guard, replacement, original);
    if (entry) own(OWNED_HOOK, handle);
    return entry;
}
static int on_pad(unsigned int priority, rx3_pad_handler handler)
{
    const void *o = owner();
    return o && rx3_input_owned.register_pad(o, priority, handler) && own(OWNED_INPUT, o);
}
static int on_key(unsigned int priority, rx3_key_handler handler)
{
    const void *o = owner();
    return o && rx3_input_owned.register_key(o, priority, handler) && own(OWNED_INPUT, o);
}
static int on_lights(unsigned int refresh, rx3_light_fn light)
{
    const void *o = owner();
    return o && rx3_input_owned.register_lights(o, refresh, light) && own(OWNED_INPUT, o);
}
static int close_panels_on_mode_keys(void)
{
    const void *o = owner();
    return o && rx3_input_owned.claim_mode_keys(o) && own(OWNED_INPUT, o);
}
static unsigned int recolour(unsigned int source, uint16_t from, uint16_t to)
{
    const void *o = owner();
    unsigned int image = o ? rx3_images_owned.register_recolour(o, source, from, to) : 0;
    if (image) own(OWNED_IMAGES, o);
    return image;
}
static unsigned int bitmap(unsigned int source, const uint16_t *pixels,
                           unsigned int width, unsigned int height)
{
    const void *o = owner();
    unsigned int image = o ? rx3_images_owned.register_bitmap(o, source, pixels, width, height) : 0;
    if (image) own(OWNED_IMAGES, o);
    return image;
}
static int replace(unsigned int image, const uint16_t *dark, const uint16_t *light,
                   unsigned int width, unsigned int height)
{
    const void *o = owner();
    return o && rx3_images_owned.replace_native(o, image, dark, light, width, height) &&
           own(OWNED_NATIVE, o);
}
static int use_variants(const struct rx3_image_policy *policy)
{
    const void *o = owner();
    return o && rx3_images_owned.claim_variants(o, policy) && own(OWNED_VARIANTS, o);
}
static int on_deck_stream(rx3_deck_stream_fn stream)
{
    const void *o = owner();
    return o && rx3_audio_owned.claim_deck_stream(o, stream) && own(OWNED_DECK_STREAM, o);
}
static int on_deck_position(rx3_deck_position_fn position)
{
    const void *o = owner();
    return o && rx3_audio_owned.claim_deck_position(o, position) && own(OWNED_DECK_POSITION, o);
}
static int on_master(rx3_master_fn master)
{
    const void *o = owner();
    return o && rx3_audio_owned.claim_master(o, master) && own(OWNED_MASTER, o);
}
static int on_beat_fx(const struct rx3_beat_fx_client *client)
{
    const void *o = owner();
    return o && rx3_audio_owned.claim_beat_fx(o, client) && own(OWNED_BEAT_FX, o);
}
static int use_policy(const struct rx3_text_policy *policy)
{
    const void *o = owner();
    return o && rx3_text_owned.claim(o, policy) && own(OWNED_TEXT, o);
}
static int add_column(const struct rx3_browse_column *column)
{
    const void *o = owner();
    return o && rx3_browse_owned.column && rx3_browse_owned.column(o, column) && own(OWNED_BROWSE, o);
}
static int add_marker(const struct rx3_browse_marker *marker)
{
    const void *o = owner();
    return o && rx3_browse_owned.marker && rx3_browse_owned.marker(o, marker) && own(OWNED_BROWSE, o);
}
static int register_row(const struct rx3_pad_row *row)
{
    return owner() && rx3_panels.register_row(row) && own(OWNED_ROW, row);
}
static int claim_screen(const struct rx3_screen_client *client)
{
    return owner() && rx3_screen.claim(client) && own(OWNED_SCREEN, client);
}
static int add_utility_row(const struct rx3_utility_choice *row)
{
    return owner() && utility_add && utility_add(row) && own(OWNED_UTILITY, row);
}

static struct rx3_input_service input;
static struct rx3_image_service images;
static struct rx3_audio_service audio;
static struct rx3_text_service text;
static struct rx3_browse_service browse;
static struct rx3_panel_service panels;
static struct rx3_screen_service screen;
static struct rx3_utility_service utility;
static void bind_services(void)
{
    input = rx3_input;
    input.on_pad = on_pad; input.on_key = on_key; input.on_lights = on_lights;
    input.close_panels_on_mode_keys = close_panels_on_mode_keys;
    images = rx3_images;
    images.recolour = recolour; images.bitmap = bitmap; images.use_variants = use_variants;
    images.replace = replace;
    audio = rx3_audio;
    audio.on_deck_stream = on_deck_stream; audio.on_master = on_master;
    audio.on_deck_position = on_deck_position;
    audio.on_beat_fx = on_beat_fx;
    text = rx3_text; text.use_policy = use_policy;
    browse = rx3_browse; browse.add_column = add_column; browse.add_marker = add_marker;
    panels = rx3_panels; panels.register_row = register_row;
    screen = rx3_screen; screen.claim = claim_screen;
    services.input = &input; services.images = &images; services.audio = &audio;
    services.text = &text; services.browse = &browse; services.panels = &panels;
    services.screen = &screen;
    services.hook = hook;
    services.stock_code = hook_original_code;
}

/* Detach every hook of the module, newest first. 0 when one stays attached. */
static int detach_owned(unsigned int module)
{
    int detached = 1;
    for (unsigned int i = owned_count; i > 0; i--)
        if (owned[i - 1].module == module && owned[i - 1].kind == OWNED_HOOK)
            detached = detach_hook((struct installed_hook *)owned[i - 1].item) && detached;
    return detached;
}
/* Everything else the module registered, newest first. Each service drains
   its own callbacks before it returns. */
static void release_owned(unsigned int module)
{
    const void *o = &rx3_modules_begin[module];
    for (unsigned int i = owned_count; i > 0; i--) {
        const struct owned *entry = &owned[i - 1];
        if (entry->module != module) continue;
        switch (entry->kind) {
        case OWNED_INPUT: rx3_input_owned.unregister_owner(o); break;
        case OWNED_IMAGES: rx3_images_owned.unregister_owner(o); break;
        case OWNED_VARIANTS: rx3_images_owned.release_variants(o); break;
        case OWNED_NATIVE: rx3_images_owned.release_native(o); break;
        case OWNED_DECK_STREAM: rx3_audio_owned.release_deck_stream(o); break;
        case OWNED_DECK_POSITION: rx3_audio_owned.release_deck_position(o); break;
        case OWNED_MASTER: rx3_audio_owned.release_master(o); break;
        case OWNED_BEAT_FX: rx3_audio_owned.release_beat_fx(o); break;
        case OWNED_TEXT: rx3_text_owned.release(o); break;
        case OWNED_BROWSE: if (rx3_browse_owned.unregister_owner) rx3_browse_owned.unregister_owner(o); break;
        case OWNED_ROW: rx3_panels_unregister_row(entry->item); break;
        case OWNED_SCREEN: rx3_screen_release(entry->item); break;
        case OWNED_UTILITY: utility_drop(entry->item); break;
        default: break;
        }
    }
}
/* The trampolines last, once stop() has waited for the module's callbacks;
   then the module's records go. */
static void forget_owned(unsigned int module)
{
    unsigned int kept = 0;
    for (unsigned int i = owned_count; i > 0; i--)
        if (owned[i - 1].module == module && owned[i - 1].kind == OWNED_HOOK)
            release_hook((struct installed_hook *)owned[i - 1].item);
    for (unsigned int i = 0; i < owned_count; i++)
        if (owned[i].module != module) owned[kept++] = owned[i];
    owned_count = kept;
}
/* A module that keeps a hook attached keeps everything, its state included:
   a live hook may still reach any of it. */
static void stop_module(unsigned int module)
{
    if (!detach_owned(module)) {
        log_line("module left installed: a hook could not be detached");
        log_line(rx3_modules_begin[module].name);
        return;
    }
    release_owned(module);
    if (rx3_modules_begin[module].stop) rx3_modules_begin[module].stop();
    forget_owned(module);
}

void rx3_modules_bind_utility(int (*add)(const struct rx3_utility_choice *),
                              void (*drop)(const struct rx3_utility_choice *))
{
    utility_add = add;
    utility_drop = drop;
    utility.add_row = add_utility_row;
    services.utility = add && drop ? &utility : 0;
}
/* The core's Utility rows, which hold the live choices. */
void rx3_modules_bind_settings(const struct rx3_settings_service *live)
{
    live_settings = live;
}
void rx3_modules_bind_writer(int (*writer)(unsigned long, const void *, const void *, unsigned int))
{
    services.write_guarded = writer;
}
static unsigned char active[RX3_MODULE_LIMIT];
static int listed(const char *from, const char *to, const char *id)
{
    while (from < to) {
        while (from < to && *from == ' ') from++;
        const char *word = from;
        while (from < to && *from != ' ') from++;
        unsigned int i = 0;
        while (word + i < from && id[i] && word[i] == id[i]) i++;
        if (i && word + i == from && !id[i]) return 1;
    }
    return 0;
}
/* The orchestrator exports "<loaded ids>|<switched off ids>", spaces between
   ids. Without it, or without the bar, nothing is on. */
int rx3_module_active(const char *id)
{
    const char *set = getenv("RX3_RUNTIME_MODULE_SET");
    if (!set || !id) return 0;
    const char *bar = set;
    while (*bar && *bar != '|') bar++;
    if (!*bar) return 0;
    const char *end = bar + 1;
    while (*end) end++;
    return listed(set, bar, id) && !listed(bar + 1, end, id);
}
static unsigned int failures;
static unsigned int notifications_enabled, notifications_active;
/* Stop closes admission before waiting. A late entrant sees the closed gate
   and never touches a module. No waiting occurs on the callback threads. */
static int enter_notification(void)
{
    __atomic_add_fetch(&notifications_active,1u,__ATOMIC_SEQ_CST);
    if (__atomic_load_n(&notifications_enabled,__ATOMIC_SEQ_CST)) return 1;
    __atomic_sub_fetch(&notifications_active,1u,__ATOMIC_SEQ_CST);
    return 0;
}
static void leave_notification(void)
{
    __atomic_sub_fetch(&notifications_active,1u,__ATOMIC_SEQ_CST);
}
unsigned int rx3_modules_failures(void) { return failures; }
unsigned int rx3_modules_start(void)
{
    failures = 0;
    if (MODULE_COUNT > RX3_MODULE_LIMIT) { failures = 1; return 0; }
    bind_services();
    unsigned int count = 0;
    for (unsigned int i = 0; i < MODULE_COUNT; i++) {
        const struct rx3_module *module = &rx3_modules_begin[i];
        if (active[i]) { count++; continue; }
        if (!module->start) {
            failures++;
            log_line("module refused: no start");
            continue;
        }
        if (!rx3_module_active(module->name) ||
            (module->configured && !module->configured())) continue;
        log_line("module configured:");
        log_line(module->name);
        starting = (int)i;
        if (module->services) *module->services = &services;
        int started = module->start();
        starting = -1;
        if (!started) {
            failures++;
            stop_module(i);
            log_line("module refused: partial installation removed");
            log_line(module->name);
            continue;
        }
        active[i] = 1;
        log_line("module active:");
        log_line(module->name);
        count++;
    }
    __atomic_store_n(&notifications_enabled,1u,__ATOMIC_SEQ_CST);
    return count;
}
void rx3_modules_stop(void)
{
    __atomic_store_n(&notifications_enabled,0u,__ATOMIC_SEQ_CST);
    rx3_wait_idle(&notifications_active);
    if (MODULE_COUNT > RX3_MODULE_LIMIT) return;
    for (unsigned int i = MODULE_COUNT; i > 0; i--) {
        if (!active[i - 1]) continue;
        stop_module(i - 1);
        active[i - 1] = 0;
    }
}

void rx3_modules_track_will_load(unsigned int deck, void *reader, const void *info)
{
    if (!enter_notification()) return;
    for (unsigned int i = 0; i < MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].track_will_load)
            rx3_modules_begin[i].track_will_load(deck, reader, info);
    leave_notification();
}

void rx3_modules_track_did_load(unsigned int deck, void *reader, const void *info)
{
    if (!enter_notification()) return;
    for (unsigned int i = 0; i < MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].track_did_load)
            rx3_modules_begin[i].track_did_load(deck, reader, info);
    leave_notification();
}

void rx3_modules_audio_started(unsigned int rate)
{
    if (!enter_notification()) return;
    for (unsigned int i=0; i<MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].audio_started)
            rx3_modules_begin[i].audio_started(rate);
    leave_notification();
}
void rx3_modules_text_observed(const struct rx3_text_observation *text)
{
    if (!enter_notification()) return;
    for (unsigned int i=0; i<MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].text_observed)
            rx3_modules_begin[i].text_observed(text);
    leave_notification();
}
void rx3_modules_tick(void)
{
    if (!enter_notification()) return;
    for (unsigned int i=0; i<MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].tick) rx3_modules_begin[i].tick();
    leave_notification();
}
void rx3_modules_report(void)
{
    if (!enter_notification()) return;
    for (unsigned int i=0; i<MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].report) rx3_modules_begin[i].report();
    leave_notification();
}

int rx3_modules_uses_track_load(void)
{
    if (MODULE_COUNT > RX3_MODULE_LIMIT) return 0;
    for (unsigned int i = 0; i < MODULE_COUNT; i++)
        if (active[i] && (rx3_modules_begin[i].track_will_load ||
                          rx3_modules_begin[i].track_did_load)) return 1;
    return 0;
}

int rx3_modules_uses_audio(void)
{
    if (MODULE_COUNT > RX3_MODULE_LIMIT) return 0;
    for (unsigned int i=0; i<MODULE_COUNT; i++)
        if (active[i] && rx3_modules_begin[i].audio_started) return 1;
    return 0;
}
