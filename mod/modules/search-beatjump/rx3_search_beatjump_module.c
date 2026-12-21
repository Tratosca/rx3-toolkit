/* SPDX-License-Identifier: MPL-2.0 */
#include "../core/api/rx3_module_api.h"

#define ON_KEY_SEARCH_REV 0x00304908u
#define ON_KEY_SEARCH_FWD 0x00304bb0u
#define DJ_IS_BEAT_JUMP_ENABLE 0x00049da8u
#define DJ_PLAY_BEAT_JUMP 0x00049ae0u

typedef int (*search_fn)(void *, const void *);
typedef int (*jump_enabled_fn)(void *, unsigned int, unsigned int);
typedef void (*jump_fn)(void *, unsigned int, unsigned int);

static search_fn original_rev, original_fwd;
static unsigned int active, callbacks;
static const uint8_t search_guard[8] = {
    0x70, 0x40, 0x2d, 0xe9, 0x00, 0x40, 0xa0, 0xe1
};

#ifdef RX3_SEARCH_BEATJUMP_TEST
static int jump_enabled(void *, unsigned int, unsigned int);
static void play_jump(void *, unsigned int, unsigned int);
#else
#define jump_enabled ((jump_enabled_fn)DJ_IS_BEAT_JUMP_ENABLE)
#define play_jump ((jump_fn)DJ_PLAY_BEAT_JUMP)
#endif

static int search(void *player, const void *input, unsigned int jump, search_fn original)
{
    __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    int result = 0;
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || !player || !input) {
        result = original(player, input);
    } else {
        const uint8_t *deck = player;
        const uint8_t *event = input;
        uint32_t status;
        memcpy(&status, deck + 0x64u, sizeof(status));
        /* Only the first press. Repeats and releases must not start a seek. */
        if (status != 2u && (event[0x0bu] & 0x0fu) == 0u) {
            /* The engine counts channels from zero. */
            unsigned int channel = deck[0x26u] == 2u ? 1u : 0u;
            if (jump_enabled(0, channel, jump))
                play_jump(0, channel, jump);
            result = 1;
        }
    }
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

static int reverse(void *player, const void *input)
{
    return search(player, input, 7u, original_rev); /* -4 beats */
}

static int forward(void *player, const void *input)
{
    return search(player, input, 8u, original_fwd); /* +4 beats */
}

static int start(void)
{
    /* A mismatched player keeps both stock actions. An installation failure
       after the checks rolls back through the core's normal ownership path. */
    if (memcmp(rx3_framework->stock_code(ON_KEY_SEARCH_REV), search_guard, 8) ||
        memcmp(rx3_framework->stock_code(ON_KEY_SEARCH_FWD), search_guard, 8)) {
        rx3_framework->log_line("SEARCH Beat Jump disabled: player handlers differ");
        return 1;
    }
    if (!rx3_hook(ON_KEY_SEARCH_REV, search_guard, reverse, (void **)&original_rev) ||
        !rx3_hook(ON_KEY_SEARCH_FWD, search_guard, forward, (void **)&original_fwd))
        return 0;
    __atomic_store_n(&active, 1u, __ATOMIC_RELEASE);
    return 1;
}

/* The core detaches both hooks before stop and releases them afterwards. */
static void stop(void)
{
    __atomic_store_n(&active, 0u, __ATOMIC_RELEASE);
    rx3_wait_idle(&callbacks);
    original_rev = original_fwd = 0;
}

RX3_MODULE(rx3_search_beatjump_module,
    .name = "search-beatjump", .start = start, .stop = stop);
