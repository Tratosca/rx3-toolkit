/* SPDX-License-Identifier: MPL-2.0 */
/* TOUCH CUE: with NEEDLE LOCK on and the deck playing, a touch on the overall
 * waveform previews the track from that point in the headphones instead of
 * showing NEEDLE LOCK. It drives the browse preview player that BROWSE's own
 * preview uses, so it is heard exactly where that preview is: the preview
 * channel's headphone cue (MixerEngine, off at start, toggled by key 0x4408)
 * is left as rbp has it. Addresses and guards are rbp 1.19 cf309238 (1.20
 * is the same at every one of them). */
#include "../core/api/rx3_module_api.h"
#include "../core/api/rx3_io.h"

/* ui::PlayerInnards::onKey_NeedleSearch(uif::IKeyInput const&): the overall
   waveform's touch, key 0x4126. */
#define NEEDLE_KEY ((unsigned long)0x0030357cu)
/* ui::Reception::reqMusicLoad(db::DbCallBack::Deck, DBIF_MusicInfo&): every
   track a deck loads, deck 0 or 1, before ui::Player::loadTrack. */
#define MUSIC_LOAD ((unsigned long)0x002be93cu)
/* The browse preview, ui::PlayerPreview behind three C wrappers. */
#define LOAD_PREVIEW ((unsigned long)0x00100150u)
#define PREVIEW_POSITION ((unsigned long)0x00100198u)
#define UNLOAD_PREVIEW ((unsigned long)0x001001c8u)
/* djengine::DjEngineIF queries, (this, EnPlayerChannel). */
#define PLAY_PAUSE ((unsigned long)0x000458d4u)
#define NEEDLE_SEARCHING ((unsigned long)0x0004a200u)
#define JOG_SCRATCHING ((unsigned long)0x000470acu)
#define JOG_SPINNING ((unsigned long)0x0004720cu)
static const uint8_t load_preview_guard[8] = {0x01,0x20,0xa0,0xe1,0x38,0x10,0x9f,0xe5};
static const uint8_t preview_position_guard[8] = {0x08,0x40,0x2d,0xe9,0x00,0x10,0xa0,0xe1};
static const uint8_t unload_preview_guard[8] = {0x08,0x40,0x2d,0xe9,0x1c,0x30,0x9f,0xe5};
static const uint8_t play_pause_guard[8] = {0xf8,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};
static const uint8_t needle_searching_guard[8] = {0xf8,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};
static const uint8_t jog_scratching_guard[8] = {0xf8,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};
static const uint8_t jog_spinning_guard[8] = {0xf8,0x40,0x2d,0xe9,0x01,0x50,0xa0,0xe1};

/* PlayerInnards fields read by onKey_NeedleSearch itself. */
#define INNARDS_DECK 0x26u       /* 1 or 2 */
#define INNARDS_ENGINE 0x30u     /* DjEngineIF * */
#define INNARDS_NEEDLE_LOCK 0xccu
/* IKeyInput: state in the low nibble of byte 0xb, position float at 0x10. */
#define KEY_STATE 0xbu
#define KEY_POSITION 0x10u
#define STATE_PRESS 0u
#define STATE_MOVE 6u
/* sizeof(DBIF_MusicInfo), the memcpy in db::DbTest::set_loaded_song. */
#define MUSIC_INFO_SIZE 0x858u

typedef int (*needle_key_fn)(void *innards, const void *key);
typedef int (*music_load_fn)(void *reception, unsigned int deck, void *info);
typedef int (*load_preview_fn)(const void *info, float position);
typedef void (*preview_position_fn)(float position);
typedef void (*unload_preview_fn)(void);
typedef int (*engine_query_fn)(void *engine, unsigned int channel);

static const struct rx3_services *framework;
static struct installed_hook needle_hook, load_hook;
static needle_key_fn original_needle_key;
static music_load_fn original_music_load;
static unsigned int callbacks;
/* Written on the load path, read on the UI thread: a slot is usable only while
   its flag is set, and the flag drops before the copy changes. */
static uint8_t music_info[2][MUSIC_INFO_SIZE];
static unsigned int music_info_ready[2];
/* UI thread only: the deck whose touch is previewing, 0 for none. */
static unsigned int previewing_deck;
/* ui::PlayerPreview refuses calls made on the UI thread ("Err! [UI Thread]",
   seen on the deck), where the touch arrives; BROWSE calls it from its own
   task. The UI thread posts what it wants here and the loader worker applies
   it, one job in flight at most, so a drag sends only its latest position.
   shortcut: the worker is shared with stem and sample loads, so a preview can
   wait behind one; give the preview its own thread if that shows on the deck. */
static unsigned int wanted_deck, job_pending;
static float wanted_position;
static unsigned int preview_deck;    /* worker only: the deck loaded in the preview */
static float preview_position;

static int ask(unsigned long address, void *engine, unsigned int channel)
{
    return ((engine_query_fn)address)(engine, channel);
}

/* The case where rbp would show NEEDLE LOCK and do nothing: locked, playing,
   no search running, the platter not under the hand. Slip, scan, back cue and
   gate cue also lead there natively; a touch then keeps rbp's own answer.
   shortcut: those four are not tested, a deck slipping still shows NEEDLE LOCK. */
static int would_show_needle_lock(const uint8_t *innards, unsigned int channel)
{
    void *engine = *(void *const *)(innards + INNARDS_ENGINE);
    return engine && innards[INNARDS_NEEDLE_LOCK] &&
           ask(PLAY_PAUSE, engine, channel) &&
           !ask(NEEDLE_SEARCHING, engine, channel) &&
           !ask(JOG_SCRATCHING, engine, channel) &&
           !ask(JOG_SPINNING, engine, channel);
}

/* Loader worker: bring the preview to what the UI thread last asked for. */
static void apply_wanted(void *unused)
{
    (void)unused;
    __atomic_store_n(&job_pending, 0u, __ATOMIC_SEQ_CST);    /* later asks queue a new job */
    unsigned int deck = __atomic_load_n(&wanted_deck, __ATOMIC_SEQ_CST);
    float position;
    __atomic_load(&wanted_position, &position, __ATOMIC_SEQ_CST);
    if (preview_deck && preview_deck != deck) {
        ((unload_preview_fn)UNLOAD_PREVIEW)();
        preview_deck = 0;
    }
    if (!deck || framework->loader->stopping(&wanted_deck))
        return;
    if (!preview_deck) {
        if (!__atomic_load_n(&music_info_ready[deck - 1u], __ATOMIC_ACQUIRE))
            return;
        if (!((load_preview_fn)LOAD_PREVIEW)(music_info[deck - 1u], position)) {
            framework->log_number("touch cue: preview refused on deck ", deck);
            return;
        }
        preview_deck = deck;
        preview_position = position;
        framework->log_number("touch cue: preview on deck ", deck);
    } else if (position != preview_position) {
        ((preview_position_fn)PREVIEW_POSITION)(position);
        preview_position = position;
    }
}

static void want(unsigned int deck, float position)
{
    __atomic_store(&wanted_position, &position, __ATOMIC_SEQ_CST);
    __atomic_store_n(&wanted_deck, deck, __ATOMIC_SEQ_CST);
    if (__atomic_exchange_n(&job_pending, 1u, __ATOMIC_SEQ_CST))
        return;
    static const struct rx3_load_job job = {apply_wanted, 0, 0};
    if (!framework->loader->submit(&wanted_deck, &job))
        __atomic_store_n(&job_pending, 0u, __ATOMIC_SEQ_CST);    /* the next touch event retries */
}

static int needle_key(void *innards_object, const void *key_object)
{
    __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    const uint8_t *innards = innards_object, *key = key_object;
    unsigned int deck = innards[INNARDS_DECK];
    unsigned int state = key[KEY_STATE] & 0xfu;
    float position;
    memcpy(&position, key + KEY_POSITION, sizeof(position));
    int handled = 0;
    if (previewing_deck && previewing_deck == deck) {
        if (state == STATE_MOVE || state == STATE_PRESS) {
            want(deck, position);
        } else if (state == 2u || state == 3u) {    /* release, as rbp reads it */
            want(0, position);
            previewing_deck = 0;
        }
        handled = 1;
    } else if (state == STATE_PRESS && (deck == 1u || deck == 2u) &&
               __atomic_load_n(&music_info_ready[deck - 1u], __ATOMIC_ACQUIRE) &&
               would_show_needle_lock(innards, deck == 2u)) {
        want(deck, position);
        previewing_deck = deck;
        handled = 1;
    }
    int result = handled ? 1 : original_needle_key(innards_object, key_object);
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

/* shortcut: a track loaded while its deck previews keeps the old preview until
   the finger lifts; unloading from the load path would touch UI state off the
   UI thread. */
static int music_load(void *reception, unsigned int deck, void *info)
{
    __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    if (deck < 2u && info) {
        __atomic_store_n(&music_info_ready[deck], 0u, __ATOMIC_RELEASE);
        memcpy(music_info[deck], info, MUSIC_INFO_SIZE);
        __atomic_store_n(&music_info_ready[deck], 1u, __ATOMIC_RELEASE);
    }
    int result = original_music_load(reception, deck, info);
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

static int configured(void)
{
    const char *value = getenv("RX3_TOUCH_CUE");
    return value && value[0] == '1';
}

static int guarded(unsigned long address, const uint8_t guard[8])
{
    return !memcmp((const void *)address, guard, 8);
}

static int start(const struct rx3_services *services)
{
    framework = services;
    static const uint8_t needle_key_guard[8] = {0xf8,0x40,0x2d,0xe9,0x00,0x50,0xa0,0xe1};
    static const uint8_t music_load_guard[8] = {0x00,0x00,0x51,0xe3,0x48,0x30,0x90,0xe5};
    if (!guarded(LOAD_PREVIEW, load_preview_guard) ||
        !guarded(PREVIEW_POSITION, preview_position_guard) ||
        !guarded(UNLOAD_PREVIEW, unload_preview_guard) ||
        !guarded(PLAY_PAUSE, play_pause_guard) ||
        !guarded(NEEDLE_SEARCHING, needle_searching_guard) ||
        !guarded(JOG_SCRATCHING, jog_scratching_guard) ||
        !guarded(JOG_SPINNING, jog_spinning_guard)) {
        framework->log_line("touch cue: player functions differ, staying off");
        return 0;
    }
    if (!framework->loader->claim(&wanted_deck)) {
        framework->log_line("touch cue: no background worker, staying off");
        return 0;
    }
    original_music_load = (music_load_fn)framework->install_hook(
        &load_hook, MUSIC_LOAD, music_load_guard, (void *)music_load, (void **)&original_music_load);
    original_needle_key = (needle_key_fn)framework->install_hook(
        &needle_hook, NEEDLE_KEY, needle_key_guard, (void *)needle_key, (void **)&original_needle_key);
    if (original_music_load && original_needle_key)
        return 1;
    framework->loader->release(&wanted_deck);
    return 0;
}

static void stop(void)
{
    if (!framework)
        return;
    int ok = framework->detach_hook(&needle_hook);
    ok = framework->detach_hook(&load_hook) && ok;
    if (!ok)
        return;
    rx3_wait_idle(&callbacks);
    framework->loader->release(&wanted_deck);    /* returns once no preview job runs */
    if (preview_deck)
        ((unload_preview_fn)UNLOAD_PREVIEW)();
    preview_deck = previewing_deck = 0;
    framework->release_hook(&needle_hook);
    framework->release_hook(&load_hook);
}

const struct rx3_module rx3_touch_cue_module = {
    .version = RX3_MODULE_API_VERSION, .size = sizeof(struct rx3_module),
    .name = "touch-cue", .configured = configured, .start = start, .stop = stop
};
