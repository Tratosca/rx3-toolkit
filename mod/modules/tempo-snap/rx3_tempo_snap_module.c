/* SPDX-License-Identifier: MPL-2.0 */
/* Tempo Snap: the TEMPO fader lands on whole BPM values. Every fader move
 * reaches the engine through PlayEngine::setTempoSlider, called from
 * ui::PlayerInnards::onKey_TempoSlider only. The hook changes the position it
 * is given and lets rbp do the rest. Addresses and guards are rbp 1.20
 * 3513d34b (1.19 differs from it in three bytes, none of them here). */
#include "../core/api/rx3_module_api.h"
#include "rx3_tempo_snap.h"

/* playengine::PlayEngine::setTempoSlider(djengine::EnPlayerChannel, float) */
#define SET_TEMPO_SLIDER ((unsigned long)0x0005dd70u)
/* playengine::Tempo::setSliderPosition(float), whose rounding the snap
   inverts. Checked, never called. */
#define SET_SLIDER_POSITION ((unsigned long)0x00079ec0u)
/* UiGetPlayOrgnalBpm(deck): the track's BPM x 100, 0 or 0xffff for none. */
#define ORIGINAL_BPM ((unsigned long)0x000fd244u)
/* playengine::Tempo::STEP_TBL_: 6, 10, 16 and 100 % (WIDE). */
#define STEP_TABLE ((unsigned long)0x0041c8b0u)
#define RANGE_WIDE 3u

/* PlayEngine: its std::vector<Player *>. */
#define ENGINE_PLAYERS 0x0cu
#define ENGINE_PLAYERS_END 0x10u
#define PLAYER_TEMPO 0xe94u
/* Tempo: the chosen range, and the lower limit that overrides it while
   `limited` is set and `unlimited` is not. */
#define TEMPO_RANGE 0x08u
#define TEMPO_LIMITED 0x24u
#define TEMPO_UNLIMITED 0x25u
#define TEMPO_RANGE_LIMIT 0x28u

typedef int (*set_tempo_slider_fn)(void *engine, unsigned int channel, float position);
typedef int (*original_bpm_fn)(unsigned int deck);

static set_tempo_slider_fn original_set_tempo_slider;
static unsigned int callbacks;

/* The range setSliderPosition is about to use, RANGE_WIDE when unknown. */
static unsigned int active_range(const uint8_t *engine, unsigned int channel)
{
    uint8_t *const *players = *(uint8_t *const *const *)(engine + ENGINE_PLAYERS);
    uint8_t *const *end = *(uint8_t *const *const *)(engine + ENGINE_PLAYERS_END);
    if (!players || channel >= (unsigned int)(end - players) || !players[channel])
        return RANGE_WIDE;
    const uint8_t *tempo = *(const uint8_t *const *)(players[channel] + PLAYER_TEMPO);
    if (!tempo)
        return RANGE_WIDE;
    int range = *(const int *)(tempo + TEMPO_RANGE);
    int limit = *(const int *)(tempo + TEMPO_RANGE_LIMIT);
    if (tempo[TEMPO_LIMITED] && !tempo[TEMPO_UNLIMITED] && range < limit)
        range = limit;
    return range < 0 || range > (int)RANGE_WIDE ? RANGE_WIDE : (unsigned int)range;
}

/* UI thread. WIDE moves in 0.5 % steps, too coarse for a whole BPM: stock. */
static int set_tempo_slider(void *engine, unsigned int channel, float position)
{
    __atomic_add_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    unsigned int range = channel < 2u ? active_range(engine, channel) : RANGE_WIDE;
    if (range < RANGE_WIDE)
        position = tempo_snap_position(
            (unsigned int)((original_bpm_fn)ORIGINAL_BPM)(channel),
            (const struct tempo_range *)STEP_TABLE + range, position);
    int result = original_set_tempo_slider(engine, channel, position);
    __atomic_sub_fetch(&callbacks, 1u, __ATOMIC_SEQ_CST);
    return result;
}

static int start(void)
{
    static const uint8_t slider_guard[8] = {0x08,0x40,0x2d,0xe9,0x0c,0x30,0x90,0xe5};
    static const uint8_t position_guard[8] = {0x00,0x7a,0xb7,0xee,0x90,0x1a,0x07,0xee};
    static const uint8_t bpm_guard[8] = {0x08,0x40,0x2d,0xe9,0x00,0x10,0xa0,0xe1};
    static const int steps[3][2] = {{6, 2}, {10, 5}, {16, 5}};
    int known = !memcmp((const void *)SET_SLIDER_POSITION, position_guard, 8) &&
                !memcmp((const void *)ORIGINAL_BPM, bpm_guard, 8);
    for (unsigned int i = 0; known && i < 3u; i++)
        known = !memcmp((const struct tempo_range *)STEP_TABLE + i, steps[i], 8);
    if (!known) {
        rx3_framework->log_line("tempo snap: player functions differ, staying off");
        return 0;
    }
    return rx3_hook(SET_TEMPO_SLIDER, slider_guard, (void *)set_tempo_slider,
                    (void **)&original_set_tempo_slider) != 0;
}

/* The core has detached the hook and releases it once this returns. The tempo
   stays where it is until the fader moves. */
static void stop(void)
{
    rx3_wait_idle(&callbacks);
}

RX3_MODULE(rx3_tempo_snap_module,
    .name = "tempo-snap", .start = start, .stop = stop);
