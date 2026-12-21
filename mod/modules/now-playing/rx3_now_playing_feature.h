/* SPDX-License-Identifier: MPL-2.0
 * Now playing implementation of the core runtime-feature lifecycle.
 *
 * The hooks run on the player's own threads, so they do the least they can: a
 * load copies the title and track id into a per-deck record, and every event
 * sets a bit and wakes the worker. The worker owns everything else: the
 * player's accessors, the text of the datagram and the socket. A slow or absent
 * computer therefore never holds up the player.
 */

#ifndef RX3_NOW_PLAYING_FEATURE_H
#define RX3_NOW_PLAYING_FEATURE_H

#include "rx3_now_playing_analysis.h"

struct now_playing_deck {
    volatile unsigned int revision;  /* odd while a load is writing */
    uint8_t  loaded;
    uint32_t track_id;
    uint32_t load_id;
    const void *reader;
    uint16_t title[NOW_PLAYING_TITLE_UNITS];
};

struct now_playing_position {
    uint32_t load_id;
    int frame;
    const void *reader;
};

static now_playing_status_fn original_now_playing_status;
static now_playing_load_fn   original_now_playing_load;
static now_playing_unload_fn original_now_playing_unload;
static now_playing_mixer_fn  original_now_playing_mixer;

static struct now_playing_deck now_playing_decks[2];
static struct now_playing_position now_playing_positions[2];
static volatile uint32_t now_playing_load_sequence;
static uint32_t now_playing_session_id;
static volatile uint32_t now_playing_session_sequence;
static int now_playing_position_valid[2];
static int now_playing_position_last_frame[2];
static unsigned int now_playing_position_moved_at[2];
static volatile unsigned int now_playing_pending;
static volatile unsigned int now_playing_analysis_pending;
static volatile unsigned int now_playing_phrase_lock;
static volatile unsigned int now_playing_analysis_generation[2];
static struct now_playing_phrase_map now_playing_phrase_maps[2];
enum now_playing_analysis_state {
    NOW_PLAYING_STATE_WAITING,
    NOW_PLAYING_STATE_LOADING,
    NOW_PLAYING_STATE_QUEUED,
    NOW_PLAYING_STATE_NO_TRACK_INFO,
    NOW_PLAYING_STATE_LOADER_UNAVAILABLE,
    NOW_PLAYING_STATE_INVALID_PATH,
    NOW_PLAYING_STATE_JOB_ALLOCATION_FAILED,
    NOW_PLAYING_STATE_QUEUE_FULL,
    NOW_PLAYING_STATE_EXPORT_NOT_FOUND,
    NOW_PLAYING_STATE_TRACK_NOT_FOUND,
    NOW_PLAYING_STATE_UNSUPPORTED_PATH,
    NOW_PLAYING_STATE_EXT_NOT_FOUND,
    NOW_PLAYING_STATE_EXT_INVALID,
    NOW_PLAYING_STATE_READY
};
static unsigned int now_playing_analysis_states[2];
static uint32_t now_playing_analysis_track_ids[2];
static unsigned int now_playing_callbacks;
static volatile int now_playing_running;
static int now_playing_wake[2] = {-1, -1};
static int now_playing_socket = -1;
static unsigned int now_playing_sequence;
static pthread_t now_playing_thread;
static int now_playing_thread_started;
static int now_playing_loader_claimed;
static const uint16_t now_playing_no_title[1] = {0};

struct now_playing_analysis_job
{
    unsigned int deck;
    unsigned int generation;
    uint32_t track_id;
    uint32_t load_id;
    char track_path[NOW_PLAYING_ANALYSIS_PATH_MAX];
};

static void now_playing_read_deck(unsigned int index,
                                  struct now_playing_deck *copy);

/* Events --------------------------------------------------------------------- */

static void now_playing_signal(unsigned int decks)
{
    if (!decks)
        return;
    unsigned int before = __sync_fetch_and_or(&now_playing_pending, decks);
    if (!before && now_playing_wake[0] >= 0) {
        uint8_t wake = 1u;
        (void)send(now_playing_wake[0], &wake, sizeof(wake), NOW_PLAYING_DONTWAIT);
    }
}

static void now_playing_signal_analysis(unsigned int decks)
{
    unsigned int before = __sync_fetch_and_or(&now_playing_analysis_pending, decks);
    if (!before && now_playing_wake[0] >= 0)
    {
        uint8_t wake = 1u;
        (void)send(now_playing_wake[0], &wake, sizeof(wake), NOW_PLAYING_DONTWAIT);
    }
}

static void now_playing_lock_phrase_map(void)
{
    while (__sync_lock_test_and_set(&now_playing_phrase_lock, 1u))
        usleep(1000u);
}

static void now_playing_unlock_phrase_map(void)
{
    __sync_lock_release(&now_playing_phrase_lock);
}

static void now_playing_release_grid(struct now_playing_phrase_map *map)
{
    if (!map->beat_times_ms)
        return;
    (void)munmap(map->beat_times_ms, map->beat_grid_bytes);
    if (rx3_framework->memory && rx3_framework->memory->release)
        rx3_framework->memory->release(&now_playing_decks, map->beat_grid_bytes);
    map->beat_times_ms = 0;
    map->beat_count = 0;
    map->beat_grid_bytes = 0;
}

static const char *now_playing_analysis_state_name(unsigned int state)
{
    static const char *const names[] = {
        "waiting-for-track-load",
        "track-loading",
        "queued",
        "track-info-unavailable",
        "loader-unavailable",
        "track-path-invalid",
        "job-allocation-failed",
        "queue-full",
        "export-pdb-not-found",
        "track-not-found-in-export-pdb",
        "analysis-path-unsupported",
        "ext-file-not-found",
        "ext-invalid-or-no-pssi",
        "ready"
    };
    return state < sizeof(names) / sizeof(names[0]) ? names[state] : "unknown";
}

static unsigned int now_playing_analysis_result_state(
    enum now_playing_analysis_result result)
{
    switch (result)
    {
    case NOW_PLAYING_ANALYSIS_INVALID_TRACK_PATH:
        return NOW_PLAYING_STATE_INVALID_PATH;
    case NOW_PLAYING_ANALYSIS_EXPORT_NOT_FOUND:
        return NOW_PLAYING_STATE_EXPORT_NOT_FOUND;
    case NOW_PLAYING_ANALYSIS_TRACK_NOT_FOUND:
        return NOW_PLAYING_STATE_TRACK_NOT_FOUND;
    case NOW_PLAYING_ANALYSIS_UNSUPPORTED_PATH:
        return NOW_PLAYING_STATE_UNSUPPORTED_PATH;
    case NOW_PLAYING_ANALYSIS_EXT_NOT_FOUND:
        return NOW_PLAYING_STATE_EXT_NOT_FOUND;
    case NOW_PLAYING_ANALYSIS_EXT_INVALID:
        return NOW_PLAYING_STATE_EXT_INVALID;
    case NOW_PLAYING_ANALYSIS_OK:
    default:
        return NOW_PLAYING_STATE_READY;
    }
}

static void now_playing_set_analysis_state(unsigned int deck, unsigned int state,
                                           uint32_t track_id)
{
    if (deck >= 2u)
        return;
    now_playing_lock_phrase_map();
    now_playing_analysis_states[deck] = state;
    now_playing_analysis_track_ids[deck] = track_id;
    now_playing_unlock_phrase_map();
    now_playing_signal_analysis(1u << deck);
}

static void now_playing_clear_phrase_map(unsigned int deck)
{
    if (deck >= 2u)
        return;
    (void)__atomic_add_fetch(&now_playing_analysis_generation[deck], 1u, __ATOMIC_SEQ_CST);
    now_playing_lock_phrase_map();
    now_playing_release_grid(&now_playing_phrase_maps[deck]);
    memset(&now_playing_phrase_maps[deck], 0, sizeof(now_playing_phrase_maps[deck]));
    now_playing_analysis_states[deck] = NOW_PLAYING_STATE_LOADING;
    now_playing_analysis_track_ids[deck] = 0u;
    now_playing_unlock_phrase_map();
    now_playing_signal_analysis(1u << deck);
}

static void now_playing_analysis_job_discard(void *opaque)
{
    if (opaque)
        munmap(opaque, 4096u);
}

static void now_playing_analysis_job_run(void *opaque)
{
    struct now_playing_analysis_job *job = opaque;
    if (job->deck >= 2u || __atomic_load_n(&now_playing_analysis_generation[job->deck],
                                           __ATOMIC_SEQ_CST) != job->generation)
    {
        munmap(job, 4096u);
        return;
    }
    struct now_playing_phrase_map map;
    memset(&map, 0, sizeof(map));
    enum now_playing_analysis_result result =
        now_playing_load_phrase_map(job->track_path, rx3_framework->memory,
                                    &now_playing_decks, &map);
    int publish = 0;
    now_playing_lock_phrase_map();
    if (__atomic_load_n(&now_playing_analysis_generation[job->deck],
                        __ATOMIC_SEQ_CST) == job->generation)
    {
        if (result == NOW_PLAYING_ANALYSIS_OK || map.beat_times_ms)
        {
            now_playing_release_grid(&now_playing_phrase_maps[job->deck]);
            map.load_id = job->load_id;
            now_playing_phrase_maps[job->deck] = map;
            map.beat_times_ms = 0;
        }
        now_playing_analysis_states[job->deck] =
            result == NOW_PLAYING_ANALYSIS_OK ? NOW_PLAYING_STATE_READY :
            now_playing_analysis_result_state(result);
        now_playing_analysis_track_ids[job->deck] =
            map.track_id ? map.track_id : job->track_id;
        publish = 1;
    }
    now_playing_unlock_phrase_map();
    if (publish)
    {
        now_playing_signal_analysis(1u << job->deck);
        rx3_framework->log_number("now playing: PQTZ beats = ", map.beat_count);
    }
    if (publish && result != NOW_PLAYING_ANALYSIS_OK)
    {
        rx3_framework->log_line("now playing: phrase analysis lookup did not succeed");
    }
    now_playing_release_grid(&map);
    munmap(job, 4096u);
}

static void now_playing_feature_track_will_load(unsigned int deck, void *reader,
                                                const void *track_info)
{
    (void)reader;
    (void)track_info;
    if (deck >= 2u)
        return;
    struct now_playing_deck *state = &now_playing_decks[deck];
    (void)__sync_add_and_fetch(&state->revision, 1u);
    /* Player metadata can already be committed when PcmReader opens.
       Only player load/unload owns loaded, track_id and title. */
    uint32_t load_id = __sync_add_and_fetch(&now_playing_load_sequence, 1u);
    if (!load_id)
        load_id = __sync_add_and_fetch(&now_playing_load_sequence, 1u);
    __atomic_store_n(&state->load_id, load_id, __ATOMIC_SEQ_CST);
    __atomic_store_n(&state->reader, 0, __ATOMIC_SEQ_CST);
    __sync_synchronize();
    (void)__sync_add_and_fetch(&state->revision, 1u);
    __atomic_store_n(&now_playing_positions[deck].load_id, load_id, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_positions[deck].reader, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_positions[deck].frame, -1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_valid[deck], 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_last_frame[deck], -1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_moved_at[deck], 0u, __ATOMIC_SEQ_CST);
    now_playing_clear_phrase_map(deck);
    now_playing_signal(1u << deck);
}

static void now_playing_feature_track_did_load(unsigned int deck, void *reader,
                                               const void *track_info)
{
    if (deck >= 2u)
        return;
    struct now_playing_deck deck_state;
    now_playing_read_deck(deck, &deck_state);
    (void)__sync_add_and_fetch(&now_playing_decks[deck].revision, 1u);
    __atomic_store_n(&now_playing_decks[deck].reader, reader, __ATOMIC_SEQ_CST);
    __sync_synchronize();
    (void)__sync_add_and_fetch(&now_playing_decks[deck].revision, 1u);
    if (!track_info)
    {
        now_playing_set_analysis_state(deck, NOW_PLAYING_STATE_NO_TRACK_INFO,
                                       deck_state.track_id);
        return;
    }
    if (!now_playing_loader_claimed)
    {
        now_playing_set_analysis_state(deck, NOW_PLAYING_STATE_LOADER_UNAVAILABLE,
                                       deck_state.track_id);
        return;
    }
    size_t length;
    const char *path = track_info;
    if (!now_playing_path_length(path, &length))
    {
        rx3_framework->log_line("now playing: loaded track path is unavailable");
        now_playing_set_analysis_state(deck, NOW_PLAYING_STATE_INVALID_PATH,
                                       deck_state.track_id);
        return;
    }
    struct now_playing_analysis_job *job = mmap(0, 4096u, PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (job == MAP_FAILED)
    {
        rx3_framework->log_line("now playing: could not queue phrase analysis");
        now_playing_set_analysis_state(
            deck, NOW_PLAYING_STATE_JOB_ALLOCATION_FAILED,
            deck_state.track_id);
        return;
    }
    memset(job, 0, sizeof(*job));
    job->deck = deck;
    job->track_id = deck_state.track_id;
    job->load_id = deck_state.load_id;
    job->generation = __atomic_load_n(&now_playing_analysis_generation[deck],
                                      __ATOMIC_SEQ_CST);
    memcpy(job->track_path, path, length);
    job->track_path[length] = '\0';
    const struct rx3_load_job task = {
        now_playing_analysis_job_run, now_playing_analysis_job_discard, job
    };
    now_playing_set_analysis_state(deck, NOW_PLAYING_STATE_QUEUED,
                                   deck_state.track_id);
    if (!rx3_framework->loader->submit(&now_playing_decks, &task))
    {
        now_playing_analysis_job_discard(job);
        rx3_framework->log_line("now playing: phrase analysis queue is full");
        now_playing_set_analysis_state(deck, NOW_PLAYING_STATE_QUEUE_FULL,
                                       deck_state.track_id);
    }
}

static int now_playing_index(void *player)
{
    unsigned int channel = *((const uint8_t *)player + NOW_PLAYING_PLAYER_CHANNEL);
    return channel >= 1u && channel <= 2u ? (int)channel - 1 : -1;
}

static unsigned int now_playing_mask(void *player)
{
    int index = now_playing_index(player);
    return index >= 0 ? 1u << (unsigned int)index : 3u;
}

static void hooked_now_playing_status(void *player, int force)
{
    __atomic_add_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
    original_now_playing_status(player, force);
    now_playing_signal(now_playing_mask(player));
    __atomic_sub_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
}

static int hooked_now_playing_load(void *player, const void *music)
{
    __atomic_add_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
    int result = original_now_playing_load(player, music);
    int index = now_playing_index(player);
    if (!result || index < 0 || !music)
        goto done;
    struct now_playing_deck *deck = &now_playing_decks[index];
    (void)__sync_add_and_fetch(&deck->revision, 1u);
    uint32_t track_id;
    memcpy(&track_id, (const uint8_t *)music + NOW_PLAYING_MUSIC_ID,
           sizeof(track_id));
    __atomic_store_n(&deck->track_id, track_id, __ATOMIC_SEQ_CST);
    const uint8_t loaded = track_id != 0u;
    __atomic_store_n(&deck->loaded, loaded, __ATOMIC_SEQ_CST);
    if (loaded)
        memcpy(deck->title, (const uint8_t *)music + NOW_PLAYING_MUSIC_TITLE,
               sizeof(deck->title));
    else
        memset(deck->title, 0, sizeof(deck->title));
    deck->title[NOW_PLAYING_TITLE_UNITS - 1u] = 0;
    __sync_synchronize();
    (void)__sync_add_and_fetch(&deck->revision, 1u);
    now_playing_signal(1u << (unsigned int)index);
    /* The reader may have finished analysis before the player committed. */
    now_playing_signal_analysis(1u << (unsigned int)index);
done:
    __atomic_sub_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

/* An unload reports its result before the player lets go of the track, so the
   deck counts as empty only once the player's own reference has cleared. */
static void hooked_now_playing_unload(void *player, int result, unsigned int device,
                                      unsigned int number)
{
    __atomic_add_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
    original_now_playing_unload(player, result, device, number);
    int index = now_playing_index(player);
    if (index < 0 ||
        ((now_playing_current_track_fn)NOW_PLAYING_CURRENT_TRACK)(player, 0))
        goto done;
    struct now_playing_deck *deck = &now_playing_decks[index];
    int changed = deck->loaded || deck->track_id || deck->title[0];
    (void)__sync_add_and_fetch(&deck->revision, 1u);
    __atomic_store_n(&deck->loaded, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&deck->track_id, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&deck->reader, 0, __ATOMIC_SEQ_CST);
    memset(deck->title, 0, sizeof(deck->title));
    __sync_synchronize();
    (void)__sync_add_and_fetch(&deck->revision, 1u);
    __atomic_store_n(&now_playing_positions[index].reader, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_positions[index].frame, -1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_valid[index], 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_last_frame[index], -1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&now_playing_position_moved_at[index], 0u, __ATOMIC_SEQ_CST);
    now_playing_clear_phrase_map((unsigned int)index);
    if (changed)
        now_playing_signal(1u << (unsigned int)index);
done:
    __atomic_sub_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
}

static void hooked_now_playing_mixer(void *mixer)
{
    __atomic_add_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
    uint8_t a = *((const uint8_t *)mixer + NOW_PLAYING_MIXER_ON_AIR_A);
    uint8_t b = *((const uint8_t *)mixer + NOW_PLAYING_MIXER_ON_AIR_B);
    original_now_playing_mixer(mixer);
    if (a != *((const uint8_t *)mixer + NOW_PLAYING_MIXER_ON_AIR_A) ||
        b != *((const uint8_t *)mixer + NOW_PLAYING_MIXER_ON_AIR_B))
        now_playing_signal(3u);
    __atomic_sub_fetch(&now_playing_callbacks, 1u, __ATOMIC_SEQ_CST);
}

static void now_playing_observe_stream(unsigned int deck, const void *reader,
                                       int position)
{
    if (deck >= 2u || !reader || position < 0)
        return;
    struct now_playing_deck *state = &now_playing_decks[deck];
    if (!__atomic_load_n(&state->loaded, __ATOMIC_SEQ_CST) ||
        __atomic_load_n(&state->reader, __ATOMIC_SEQ_CST) != reader)
        return;
    uint32_t load_id = __atomic_load_n(&state->load_id, __ATOMIC_SEQ_CST);
    if (!load_id)
        return;
    struct now_playing_position *sample = &now_playing_positions[deck];
    __atomic_store_n(&sample->load_id, load_id, __ATOMIC_SEQ_CST);
    __atomic_store_n(&sample->reader, reader, __ATOMIC_SEQ_CST);
    __atomic_store_n(&sample->frame, position, __ATOMIC_SEQ_CST);
}

/* The datagram ----------------------------------------------------------------- */

struct now_playing_text {
    char         bytes[NOW_PLAYING_DATAGRAM_MAX];
    unsigned int length;
};

/* Everything is appended through here, so a title however long cuts the
   datagram short rather than writing past it. */
static void now_playing_put(struct now_playing_text *text, const char *value,
                            unsigned int count)
{
    if (text->length + count >= sizeof(text->bytes))
        count = sizeof(text->bytes) - 1u - text->length;
    memcpy(text->bytes + text->length, value, count);
    text->length += count;
}

static void now_playing_literal(struct now_playing_text *text, const char *value)
{
    now_playing_put(text, value, (unsigned int)strlen(value));
}

/* Unsigned and signed apart: long is 32 bits here, so a track id past 2^31
   cast to it would come out negative. */
static void now_playing_unsigned(struct now_playing_text *text, unsigned int value,
                                 int negative)
{
    char digits[12];
    unsigned int count = 0;
    do {
        digits[sizeof(digits) - 1u - count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value);
    if (negative)
        digits[sizeof(digits) - 1u - count++] = '-';
    now_playing_put(text, digits + sizeof(digits) - count, count);
}

static void now_playing_signed(struct now_playing_text *text, int value)
{
    now_playing_unsigned(text, value < 0 ? 0u - (unsigned int)value : (unsigned int)value,
                         value < 0);
}

/* The player keeps titles as UTF-16. JSON wants UTF-8 with quotes, backslashes
   and control characters escaped; an unpaired surrogate becomes U+FFFD. */
static void now_playing_title(struct now_playing_text *text, const uint16_t *title)
{
    now_playing_put(text, "\"", 1u);
    for (unsigned int i = 0; i < NOW_PLAYING_TITLE_UNITS && title[i]; i++) {
        uint32_t point = title[i];
        if (point >= 0xd800u && point <= 0xdbffu && i + 1u < NOW_PLAYING_TITLE_UNITS &&
            title[i + 1u] >= 0xdc00u && title[i + 1u] <= 0xdfffu)
            point = 0x10000u + ((point - 0xd800u) << 10u) + (title[++i] - 0xdc00u);
        else if (point >= 0xd800u && point <= 0xdfffu)
            point = 0xfffdu;

        char bytes[6];
        unsigned int count = 0;
        if (point == '"' || point == '\\') {
            bytes[count++] = '\\';
            bytes[count++] = (char)point;
        } else if (point < 0x20u) {
            static const char hex[] = "0123456789abcdef";
            now_playing_literal(text, "\\u00");
            bytes[count++] = hex[point >> 4u];
            bytes[count++] = hex[point & 0xfu];
        } else if (point < 0x80u) {
            bytes[count++] = (char)point;
        } else if (point < 0x800u) {
            bytes[count++] = (char)(0xc0u | (point >> 6u));
            bytes[count++] = (char)(0x80u | (point & 0x3fu));
        } else if (point < 0x10000u) {
            bytes[count++] = (char)(0xe0u | (point >> 12u));
            bytes[count++] = (char)(0x80u | ((point >> 6u) & 0x3fu));
            bytes[count++] = (char)(0x80u | (point & 0x3fu));
        } else {
            bytes[count++] = (char)(0xf0u | (point >> 18u));
            bytes[count++] = (char)(0x80u | ((point >> 12u) & 0x3fu));
            bytes[count++] = (char)(0x80u | ((point >> 6u) & 0x3fu));
            bytes[count++] = (char)(0x80u | (point & 0x3fu));
        }
        /* Never half a character: stop before one that does not fit, leaving
           room for the rest of the datagram's structure. */
        if (text->length + count + 64u >= sizeof(text->bytes))
            break;
        now_playing_put(text, bytes, count);
    }
    now_playing_put(text, "\"", 1u);
}

/* A consistent copy of one deck's record, retried while a load is writing. */
static void now_playing_read_deck(unsigned int index, struct now_playing_deck *copy)
{
    struct now_playing_deck *deck = &now_playing_decks[index];
    for (;;) {
        unsigned int before = deck->revision;
        if (before & 1u)
            continue;
        __sync_synchronize();
        copy->loaded = __atomic_load_n(&deck->loaded, __ATOMIC_SEQ_CST);
        copy->track_id = __atomic_load_n(&deck->track_id, __ATOMIC_SEQ_CST);
        copy->load_id = __atomic_load_n(&deck->load_id, __ATOMIC_SEQ_CST);
        copy->reader = __atomic_load_n(&deck->reader, __ATOMIC_SEQ_CST);
        memcpy(copy->title, deck->title, sizeof(copy->title));
        __sync_synchronize();
        if (deck->revision == before)
            return;
    }
}

static int now_playing_screen_title;

/* The deck's title as its screen line shows it. The UI thread rewrites that
   line on a load, so a copy whose length moved meanwhile is read again. */
static void now_playing_read_title(unsigned int index, uint16_t *title)
{
    const uint8_t *line = (const uint8_t *)(unsigned long)
        (NOW_PLAYING_GUI_TITLE + index * NOW_PLAYING_GUI_STRIDE);
    const volatile uint16_t *length = (const volatile uint16_t *)(line + NOW_PLAYING_GUI_LENGTH);
    for (unsigned int attempt = 0; attempt < 3u; attempt++) {
        uint16_t count = *length;
        unsigned int units = count < NOW_PLAYING_TITLE_UNITS ? count : NOW_PLAYING_TITLE_UNITS - 1u;
        memcpy(title, line + NOW_PLAYING_GUI_TEXT, units * sizeof(uint16_t));
        title[units] = 0;
        if (*length == count)
            return;
    }
}

/* Every datagram carries both decks whole, so a listener that missed one, or
   started late, is right again at the next. The units are the player's own:
   BPM in hundredths, tempo and play mode as read, until a capture on hardware
   says what their values mean. */
static struct now_playing_text now_playing_last_decks;

/* `changes_only` drops a datagram whose decks match the last one sent: the
   player reports status many times a second while nothing a listener sees
   has moved. The heartbeat still goes out every NOW_PLAYING_HEARTBEAT_MS. */
static int now_playing_send(const char *reason, int changes_only)
{
    struct now_playing_text text;
    text.length = 0;
    now_playing_literal(&text, "{\"type\":\"now-playing\",\"version\":1,\"sequence\":");
    now_playing_unsigned(&text, now_playing_sequence, 0);
    now_playing_literal(&text, ",\"sessionId\":");
    now_playing_unsigned(&text, now_playing_session_id, 0);
    now_playing_literal(&text, ",\"reason\":\"");
    now_playing_literal(&text, reason);
    now_playing_literal(&text, "\",\"decks\":[");
    unsigned int decks_start = text.length;
    for (unsigned int index = 0; index < 2u; index++) {
        struct now_playing_deck deck;
        now_playing_read_deck(index, &deck);
        int bpm = ((now_playing_deck_int_fn)NOW_PLAYING_PLAY_BPM)(index);
        if (!deck.loaded || bpm < 0 || bpm == 0xffff)
            bpm = 0;
        now_playing_literal(&text, index ? ",{\"deck\":" : "{\"deck\":");
        now_playing_unsigned(&text, index + 1u, 0);
        now_playing_literal(&text, ",\"loadId\":");
        now_playing_unsigned(&text, deck.load_id, 0);
        now_playing_literal(&text, deck.loaded ? ",\"loaded\":true" : ",\"loaded\":false");
        now_playing_literal(&text,
            ((now_playing_on_air_fn)NOW_PLAYING_ON_AIR)(index, 0)
                ? ",\"onAir\":true" : ",\"onAir\":false");
        now_playing_literal(&text, ",\"trackId\":");
        now_playing_unsigned(&text, deck.track_id, 0);
        now_playing_literal(&text, ",\"bpmX100\":");
        now_playing_signed(&text, bpm);
        now_playing_literal(&text, ",\"tempoRaw\":");
        now_playing_signed(&text, (int16_t)
            ((now_playing_deck_int_fn)NOW_PLAYING_PLAY_TEMPO)(index));
        now_playing_literal(&text, ",\"playModeRaw\":");
        now_playing_signed(&text,
            ((now_playing_deck_int_fn)NOW_PLAYING_PLAY_MODE)(index));
        now_playing_literal(&text, ",\"title\":");
        if (deck.loaded && now_playing_screen_title)
            now_playing_read_title(index, deck.title);
        now_playing_title(&text, deck.loaded ? deck.title : now_playing_no_title);
        now_playing_literal(&text, "}");
    }
    now_playing_literal(&text, "]}\n");

    unsigned int decks_length = text.length - decks_start;
    if (changes_only && decks_length == now_playing_last_decks.length &&
        !memcmp(text.bytes + decks_start, now_playing_last_decks.bytes, decks_length))
        return 0;
    memcpy(now_playing_last_decks.bytes, text.bytes + decks_start, decks_length);
    now_playing_last_decks.length = decks_length;
    now_playing_sequence++;

    struct now_playing_address to;
    memset(&to, 0, sizeof(to));
    to.family = NOW_PLAYING_AF_INET;
    to.port = (uint16_t)((NOW_PLAYING_PORT >> 8u) | ((NOW_PLAYING_PORT & 0xffu) << 8u));
    to.address = NOW_PLAYING_BROADCAST;
    /* No computer on the link is the ordinary case, not an error. */
    (void)sendto(now_playing_socket, text.bytes, text.length, NOW_PLAYING_DONTWAIT,
                 &to, sizeof(to));
    return 1;
}

static void now_playing_read_position(unsigned int index,
                                      struct now_playing_position *copy)
{
    struct now_playing_position *sample = &now_playing_positions[index];
    copy->load_id = __atomic_load_n(&sample->load_id, __ATOMIC_SEQ_CST);
    copy->reader = __atomic_load_n(&sample->reader, __ATOMIC_SEQ_CST);
    copy->frame = __atomic_load_n(&sample->frame, __ATOMIC_SEQ_CST);
}

static int now_playing_beat_at_frame(const struct now_playing_phrase_map *map,
                                     int frame, uint32_t *beat)
{
    if (!map || !beat || frame < 0 || !map->beat_times_ms || !map->beat_count)
        return 0;
    const uint64_t position_ms = (uint64_t)(unsigned int)frame * 1000u / 44100u;
    /* Without a following grid point we cannot bound the final interval. */
    if (position_ms > map->beat_times_ms[map->beat_count - 1u])
        return 0;
    uint32_t low = 0, high = map->beat_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (map->beat_times_ms[middle] <= position_ms)
            low = middle + 1u;
        else
            high = middle;
    }
    if (!low)
        return 0;
    *beat = low;
    return 1;
}

static void now_playing_send_position(unsigned int index, unsigned int now)
{
    struct now_playing_deck deck;
    now_playing_read_deck(index, &deck);
    if (!deck.loaded || !deck.load_id)
        return;
    struct now_playing_position sample;
    now_playing_read_position(index, &sample);
    const int sample_valid = sample.load_id == deck.load_id && sample.reader &&
                             sample.reader == deck.reader && sample.frame >= 0;
    int valid = sample_valid;
    uint32_t beat = 0;
    const char *reason = "waiting-for-audio-position";
    if (valid) {
        now_playing_lock_phrase_map();
        const struct now_playing_phrase_map *map = &now_playing_phrase_maps[index];
        if (map->load_id == deck.load_id && map->track_id == deck.track_id &&
            map->beat_times_ms && map->beat_count) {
            if (!now_playing_beat_at_frame(map, sample.frame, &beat))
                valid = 0;
            reason = "outside-beat-grid";
        } else {
            valid = 0;
            reason = "beat-grid-unavailable";
        }
        now_playing_unlock_phrase_map();
    }

    /* A stationary cue is not evidence of playback. Wait for a second sample. */
    const int had_sample = __atomic_load_n(&now_playing_position_valid[index], __ATOMIC_SEQ_CST);
    if (sample_valid && (!had_sample ||
        __atomic_load_n(&now_playing_position_last_frame[index], __ATOMIC_SEQ_CST) != sample.frame)) {
        __atomic_store_n(&now_playing_position_last_frame[index], sample.frame, __ATOMIC_SEQ_CST);
        __atomic_store_n(&now_playing_position_moved_at[index], had_sample ? now : now - 400u, __ATOMIC_SEQ_CST);
    }
    __atomic_store_n(&now_playing_position_valid[index], sample_valid, __ATOMIC_SEQ_CST);
    const unsigned int moved_at =
        __atomic_load_n(&now_playing_position_moved_at[index], __ATOMIC_SEQ_CST);
    const int playing = sample_valid && now - moved_at < 400u;
    static uint32_t reported_load[2];
    if (valid && reported_load[index] != deck.load_id) {
        reported_load[index] = deck.load_id;
        rx3_framework->log_number(index ? "now playing: deck 2 first beat = " :
                                      "now playing: deck 1 first beat = ", beat);
    }

    struct now_playing_text text;
    text.length = 0;
    now_playing_literal(&text,
        "{\"type\":\"track-position\",\"version\":1,\"sequence\":");
    now_playing_unsigned(&text, now_playing_sequence++, 0);
    now_playing_literal(&text, ",\"sessionId\":");
    now_playing_unsigned(&text, now_playing_session_id, 0);
    now_playing_literal(&text, ",\"deck\":");
    now_playing_unsigned(&text, index + 1u, 0);
    now_playing_literal(&text, ",\"trackId\":");
    now_playing_unsigned(&text, deck.track_id, 0);
    now_playing_literal(&text, ",\"loadId\":");
    now_playing_unsigned(&text, deck.load_id, 0);
    if (valid) {
        now_playing_literal(&text, ",\"valid\":true,\"beat\":");
        now_playing_unsigned(&text, beat, 0);
        now_playing_literal(&text, playing ? ",\"state\":\"playing\"" :
                                               ",\"state\":\"paused\"");
        now_playing_literal(&text, ",\"positionFrame\":");
        now_playing_signed(&text, sample.frame);
    } else {
        now_playing_literal(&text, ",\"valid\":false,\"reason\":\"");
        now_playing_literal(&text, reason);
        now_playing_literal(&text, "\"");
        if (sample_valid)
            now_playing_literal(&text, playing ? ",\"state\":\"playing\"" :
                                                   ",\"state\":\"paused\"");
    }
    now_playing_literal(&text, "}\n");

    struct now_playing_address to;
    memset(&to, 0, sizeof(to));
    to.family = NOW_PLAYING_AF_INET;
    to.port = (uint16_t)((NOW_PLAYING_PORT >> 8u) |
                         ((NOW_PLAYING_PORT & 0xffu) << 8u));
    to.address = NOW_PLAYING_BROADCAST;
    (void)sendto(now_playing_socket, text.bytes, text.length,
                 NOW_PLAYING_DONTWAIT, &to, sizeof(to));
}

static void now_playing_send_phrase_map(unsigned int index, int cached_only)
{
    struct now_playing_phrase_map map;
    struct now_playing_deck deck;
    now_playing_read_deck(index, &deck);
    now_playing_lock_phrase_map();
    map = now_playing_phrase_maps[index];
    now_playing_unlock_phrase_map();
    if (map.count && (!deck.loaded || map.track_id != deck.track_id ||
                      map.load_id != deck.load_id))
        return;
    if (cached_only && !map.count)
        return;

    unsigned int parts = map.count ?
        (map.count + 15u) / 16u : 1u;
    for (unsigned int part = 0; part < parts; part++)
    {
        struct now_playing_text text;
        text.length = 0;
        now_playing_literal(&text,
            "{\"type\":\"track-analysis\",\"version\":1,\"sequence\":");
        now_playing_unsigned(&text, now_playing_sequence++, 0);
        now_playing_literal(&text, ",\"sessionId\":");
        now_playing_unsigned(&text, now_playing_session_id, 0);
        now_playing_literal(&text, ",\"deck\":");
        now_playing_unsigned(&text, index + 1u, 0);
        now_playing_literal(&text, ",\"loadId\":");
        now_playing_unsigned(&text, map.count ? map.load_id : deck.load_id, 0);
        if (!map.count)
        {
            now_playing_literal(&text, ",\"available\":false}\n");
        }
        else
        {
            now_playing_literal(&text, ",\"available\":true,\"trackId\":");
            now_playing_unsigned(&text, map.track_id, 0);
            now_playing_literal(&text, ",\"mood\":");
            now_playing_unsigned(&text, map.mood, 0);
            now_playing_literal(&text, ",\"endBeat\":");
            now_playing_unsigned(&text, map.end_beat, 0);
            now_playing_literal(&text, ",\"bank\":");
            now_playing_unsigned(&text, map.bank, 0);
            now_playing_literal(&text, ",\"phraseCount\":");
            now_playing_unsigned(&text, map.count, 0);
            now_playing_literal(&text, ",\"part\":");
            now_playing_unsigned(&text, part, 0);
            now_playing_literal(&text, ",\"parts\":");
            now_playing_unsigned(&text, parts, 0);
            now_playing_literal(&text, ",\"phrases\":[");
            unsigned int first = part * 16u;
            unsigned int end = first + 16u;
            if (end > map.count)
                end = map.count;
            for (unsigned int i = first; i < end; i++)
            {
                const struct now_playing_phrase *phrase = &map.phrases[i];
                if (i != first)
                    now_playing_literal(&text, ",");
                now_playing_literal(&text, "[");
                now_playing_unsigned(&text, phrase->index, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->beat, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->kind, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->variant, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->beat2, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->beat3, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->beat4, 0);
                now_playing_literal(&text, ",");
                now_playing_unsigned(&text, phrase->fill_beat, 0);
                now_playing_literal(&text, "]");
            }
            now_playing_literal(&text, "]}\n");
        }

        struct now_playing_address to;
        memset(&to, 0, sizeof(to));
        to.family = NOW_PLAYING_AF_INET;
        to.port = (uint16_t)((NOW_PLAYING_PORT >> 8u) |
                             ((NOW_PLAYING_PORT & 0xffu) << 8u));
        to.address = NOW_PLAYING_BROADCAST;
        (void)sendto(now_playing_socket, text.bytes, text.length,
                     NOW_PLAYING_DONTWAIT, &to, sizeof(to));
    }
}

static void now_playing_send_analysis_status(unsigned int index)
{
    unsigned int state;
    uint32_t track_id;
    struct now_playing_deck deck;
    now_playing_read_deck(index, &deck);
    now_playing_lock_phrase_map();
    state = now_playing_analysis_states[index];
    track_id = now_playing_analysis_track_ids[index];
    now_playing_unlock_phrase_map();

    struct now_playing_text text;
    text.length = 0;
    now_playing_literal(&text,
        "{\"type\":\"analysis-status\",\"version\":1,\"sequence\":");
    now_playing_unsigned(&text, now_playing_sequence++, 0);
    now_playing_literal(&text, ",\"sessionId\":");
    now_playing_unsigned(&text, now_playing_session_id, 0);
    now_playing_literal(&text, ",\"deck\":");
    now_playing_unsigned(&text, index + 1u, 0);
    now_playing_literal(&text, ",\"trackId\":");
    now_playing_unsigned(&text, track_id, 0);
    now_playing_literal(&text, ",\"loadId\":");
    now_playing_unsigned(&text, deck.load_id, 0);
    now_playing_literal(&text, ",\"status\":\"");
    now_playing_literal(&text, now_playing_analysis_state_name(state));
    now_playing_literal(&text, "\"}\n");

    struct now_playing_address to;
    memset(&to, 0, sizeof(to));
    to.family = NOW_PLAYING_AF_INET;
    to.port = (uint16_t)((NOW_PLAYING_PORT >> 8u) |
                         ((NOW_PLAYING_PORT & 0xffu) << 8u));
    to.address = NOW_PLAYING_BROADCAST;
    (void)sendto(now_playing_socket, text.bytes, text.length,
                 NOW_PLAYING_DONTWAIT, &to, sizeof(to));
}

/* The worker -------------------------------------------------------------------- */

struct now_playing_timeval { long seconds, microseconds; };
static unsigned int now_playing_ms(void)
{
    struct now_playing_timeval value;
    if (gettimeofday(&value, 0)) return 0;
    return (unsigned int)(((uint64_t)(unsigned long)value.seconds * 1000000u +
                           (uint64_t)(unsigned long)value.microseconds) / 1000u);
}

static int now_playing_phrase_replay_due(unsigned int now, unsigned int last)
{
    return now - last >= 10000u;
}

static void *now_playing_worker(void *unused)
{
    (void)unused;
    struct pollfd wake;
    wake.fd = now_playing_wake[1];
    wake.events = NOW_PLAYING_POLLIN;
    now_playing_send("start", 0);
    now_playing_send_analysis_status(0u);
    now_playing_send_analysis_status(1u);
    unsigned int last_sent = now_playing_ms();
    unsigned int last_replay = last_sent;
    unsigned int last_position_sent = last_sent;
    while (__atomic_load_n(&now_playing_running, __ATOMIC_SEQ_CST)) {
        wake.revents = 0;
        int ready = poll(&wake, 1u, 100);
        if (!__atomic_load_n(&now_playing_running, __ATOMIC_SEQ_CST))
            break;
        /* Status events arrive many times a second while a deck plays, so the
           poll alone would never time out: the heartbeat goes by the clock. */
        unsigned int now = now_playing_ms();
        int replay = now_playing_phrase_replay_due(now, last_replay);
        if (replay || now - last_sent >= NOW_PLAYING_HEARTBEAT_MS) {
            now_playing_send("heartbeat", 0);
            last_sent = now;
        }
        if (ready > 0) {
            uint8_t drained[32];
            while (recv(now_playing_wake[1], drained, sizeof(drained),
                        NOW_PLAYING_DONTWAIT) > 0)
                ;
            /* A load raises status, load and mixer events within a few
               milliseconds. One datagram for all of them. */
            usleep(10000u);
        }
        if (__sync_lock_test_and_set(&now_playing_pending, 0u) &&
            now_playing_send("change", 1))
            last_sent = now_playing_ms();
        unsigned int analysis = __sync_lock_test_and_set(
            &now_playing_analysis_pending, 0u);
        /* Replays use only the bounded in-memory cache; no additional USB I/O.
           An event takes precedence so a pending invalidation is still sent. */
        for (unsigned int deck = 0; deck < 2u; deck++)
            if (analysis & (1u << deck)) {
                now_playing_send_analysis_status(deck);
                now_playing_send_phrase_map(deck, 0);
            } else if (replay) {
                now_playing_send_analysis_status(deck);
                now_playing_send_phrase_map(deck, 1);
            }
        if (replay)
            last_replay = now;
        if (now - last_position_sent >= 100u) {
            for (unsigned int deck = 0; deck < 2u; deck++)
                now_playing_send_position(deck, now);
            last_position_sent = now;
        }
    }
    return 0;
}

/* Lifecycle -------------------------------------------------------------------- */

static void now_playing_release_analysis(void)
{
    if (now_playing_loader_claimed)
    {
        rx3_framework->loader->release(&now_playing_decks);
        now_playing_loader_claimed = 0;
    }
    for (unsigned int i = 0; i < 2u; i++) {
        now_playing_lock_phrase_map();
        now_playing_release_grid(&now_playing_phrase_maps[i]);
        memset(&now_playing_phrase_maps[i], 0, sizeof(now_playing_phrase_maps[i]));
        now_playing_unlock_phrase_map();
    }
}

/* The core has detached the hooks. Stop the worker and wait for the callbacks
   still in flight before closing the descriptors they write to. */
static void now_playing_feature_remove(void)
{
    __atomic_store_n(&now_playing_running, 0, __ATOMIC_SEQ_CST);
    if (now_playing_thread_started) {
        uint8_t wake = 1u;
        (void)send(now_playing_wake[0], &wake, sizeof(wake), NOW_PLAYING_DONTWAIT);
        pthread_join(now_playing_thread, 0);
        now_playing_thread_started = 0;
    }
    rx3_wait_idle(&now_playing_callbacks);
    now_playing_release_analysis();
    original_now_playing_mixer = 0;
    original_now_playing_unload = 0;
    original_now_playing_load = 0;
    original_now_playing_status = 0;
    for (unsigned int i = 0; i < 2u; i++) {
        if (now_playing_wake[i] >= 0)
            close(now_playing_wake[i]);
        now_playing_wake[i] = -1;
    }
    if (now_playing_socket >= 0)
        close(now_playing_socket);
    now_playing_socket = -1;
}

/* Returns 0 on any refusal. The core then takes out the hooks already in
   and calls remove() for the rest. */
static int now_playing_feature_install(void)
{
    if (memcmp((const void *)NOW_PLAYING_CURRENT_TRACK, now_playing_current_track_guard, 8) ||
        memcmp((const void *)NOW_PLAYING_PLAY_MODE, now_playing_play_mode_guard, 8) ||
        memcmp((const void *)NOW_PLAYING_PLAY_BPM, now_playing_play_bpm_guard, 8) ||
        memcmp((const void *)NOW_PLAYING_PLAY_TEMPO, now_playing_play_tempo_guard, 8) ||
        memcmp((const void *)NOW_PLAYING_ON_AIR, now_playing_on_air_guard, 8)) {
        rx3_framework->log_line("now playing refused: an accessor prologue differs");
        return 0;
    }
    const struct rx3_loader_service *loader = rx3_framework->loader;
    now_playing_loader_claimed = loader && loader->claim && loader->submit &&
        loader->release && loader->claim(&now_playing_decks);
    if (!now_playing_loader_claimed)
        rx3_framework->log_line("now playing: no file loader, continuing without analysis");
    now_playing_screen_title = !memcmp((const void *)NOW_PLAYING_TITLE_LITERALS,
                                       now_playing_title_literals_guard, 8);
    if (!now_playing_screen_title)
        rx3_framework->log_line("now playing: title line not found, titles come from the load record");
    if (socketpair(NOW_PLAYING_AF_UNIX, NOW_PLAYING_DGRAM | NOW_PLAYING_NONBLOCK, 0,
                   now_playing_wake)) {
        now_playing_wake[0] = now_playing_wake[1] = -1;
        rx3_framework->log_line("now playing refused: no wake-up socket");
        return 0;
    }
    now_playing_socket = socket(NOW_PLAYING_AF_INET, NOW_PLAYING_DGRAM, 0);
    int on = 1;
    if (now_playing_socket < 0 ||
        setsockopt(now_playing_socket, NOW_PLAYING_SOL_SOCKET, NOW_PLAYING_SO_BROADCAST,
                   &on, sizeof(on))) {
        rx3_framework->log_line("now playing refused: no broadcast socket");
        return 0;
    }
    uint32_t session_token = __sync_add_and_fetch(&now_playing_session_sequence, 1u);
    now_playing_session_id = now_playing_ms() ^ (session_token * 2654435761u);
    if (!now_playing_session_id)
        now_playing_session_id = session_token ? session_token : 1u;

    original_now_playing_status = (now_playing_status_fn)rx3_hook(
        NOW_PLAYING_STATUS_UPDATED,
        now_playing_status_guard, (void *)hooked_now_playing_status, (void **)&original_now_playing_status);
    original_now_playing_load = (now_playing_load_fn)rx3_hook(
        NOW_PLAYING_LOAD_TRACK,
        now_playing_load_guard, (void *)hooked_now_playing_load, (void **)&original_now_playing_load);
    original_now_playing_unload = (now_playing_unload_fn)rx3_hook(
        NOW_PLAYING_UNLOAD_RESULT,
        now_playing_unload_guard, (void *)hooked_now_playing_unload, (void **)&original_now_playing_unload);
    original_now_playing_mixer = (now_playing_mixer_fn)rx3_hook(
        NOW_PLAYING_MIXER_ON_AIR_UPDATE,
        now_playing_mixer_guard, (void *)hooked_now_playing_mixer, (void **)&original_now_playing_mixer);
    if (!original_now_playing_status || !original_now_playing_load ||
        !original_now_playing_unload || !original_now_playing_mixer) {
        rx3_framework->log_line("now playing refused: a player event prologue differs");
        return 0;
    }

    if (!rx3_on_deck_position(now_playing_observe_stream))
        rx3_framework->log_line("now playing: position unavailable, continuing with deck state");

    __atomic_store_n(&now_playing_running, 1, __ATOMIC_SEQ_CST);
    if (pthread_create(&now_playing_thread, 0, now_playing_worker, 0)) {
        rx3_framework->log_line("now playing refused: the worker did not start");
        return 0;
    }
    now_playing_thread_started = 1;
    rx3_framework->log_line("now playing: deck state broadcast on UDP 50123 over the USB link");
    return 1;
}

#endif /* RX3_NOW_PLAYING_FEATURE_H */
