/* SPDX-License-Identifier: MPL-2.0 */
/* FX FREQUENCY, after the buttons of that name on Pioneer's
 * DJM-900NXS2, A9 and V10: SPACE, DUB ECHO and SWEEP become LOW, MID and HIGH.
 * A lit button sends its band through BEAT FX; a dark one keeps that band dry,
 * around the effect. All three lit is the stock effect, sample for sample.
 *
 * Crossover and per-effect strategy are those of the XDJ-AZ 1.30 mixer DSP
 * (C674x, FX FREQUENCY routine), read from its firmware. */
#include "../core/api/rx3_module_api.h"

static const char owner[] = "beatfx-eq";
static const struct rx3_input_service *input;
static const struct rx3_audio_service *audio;

#define BAND_LOW  1u
#define BAND_MID  2u
#define BAND_HIGH 4u
#define BAND_ALL  7u
/* Bands sent to BEAT FX; written by the input thread, read once per block. */
static unsigned int bands = BAND_ALL;

/* (b0, b1, b2, a1, a2), denominator 1 + a1 z^-1 + a2 z^-2: the XDJ-AZ's
   double-precision Butterworth pairs at 3150 Hz and 284 Hz (Q 0.7071068),
   rounded to binary32. Each runs twice, a fourth-order (24 dB/octave) edge.
   The 284 Hz pair is also, to the bit, rbp's isolator IsolatorCoeffs_AllinOne. */
static const float hp_upper[5] = {0.7273361682891846f, -1.4546723365783691f, 0.7273361682891846f,
                                  -1.3788909912109375f, 0.5304535627365112f};
static const float hp_lower[5] = {0.9717935919761658f, -1.9435871839523315f, 0.9717935919761658f,
                                  -1.94279146194458f, 0.9443829655647278f};
static const float lp_upper[5] = {0.037890639156103134f, 0.07578127831220627f, 0.037890639156103134f,
                                  -1.3788909912109375f, 0.5304535627365112f};
static const float lp_lower[5] = {0.0003978797176387161f, 0.0007957594352774322f,
                                  0.0003978797176387161f, -1.94279146194458f, 0.9443829655647278f};

/* The isolator's own gain ramp, SMOOTHING_TIME 3.3 ms in whole frames. */
#define RAMP_FRAMES 145.0f

struct section { float x1, x2, y1, y2; };
/* One crossover per stream, the AZ's tree: HIGH is the 3150 Hz high-pass;
   its low-pass feeds the 284 Hz pair, LOW and MID. Two sections each, per channel. */
struct path {
    struct section upper[2][2], low[2][2], mid[2][2], high[2][2];
    float gain[3]; /* 1 sends the band to the effect, 0 keeps it dry */
    float split;   /* 0 is the untouched block, 1 the band split */
};
/* Audio thread only. The effect input, the Roll pre-capture and the effect
   output are three streams. */
static struct path effect_path, capture_path, output_path;
static struct rx3_stereo dry[RX3_BEAT_FX_CAPTURE_FRAMES];
static unsigned int dry_frames, output_split;

static float run(struct section *s, const float c[5], float x)
{
    float y = c[0] * x + c[1] * s->x1 + c[2] * s->x2 - c[3] * s->y1 - c[4] * s->y2;
    s->x2 = s->x1; s->x1 = x; s->y2 = s->y1; s->y1 = y;
    return y;
}

static float toward(float value, float target)
{
    const float step = 1.0f / RAMP_FRAMES;
    if (value < target) return value + step < target ? value + step : target;
    return value - step > target ? value - step : target;
}

static void neutral(struct path *p)
{
    memset(p, 0, sizeof(*p));
    for (unsigned int b = 0; b < 3u; b++) p->gain[b] = 1.0f;
}

/* The XDJ-AZ splits the effect input for most effects: a dark band leaves
   the effect but its tail rings on. For HELIX, ROLL, TRIPLET ROLL and MOBIUS
   the effect hears everything and its output is split: a dark band is cut,
   tail included. HELIX and ROLL are the two the RX3 has. */
static unsigned int splits_output(unsigned int type)
{
    return type == RX3_BEAT_FX_HELIX || type == RX3_BEAT_FX_ROLL;
}

/* block becomes the lit bands, unless rewrite is 0; keep, when given, gets
   the dark ones. */
static void split(struct path *p, struct rx3_stereo *block, struct rx3_stereo *keep,
                  unsigned int frames, int rewrite)
{
    unsigned int mask = __atomic_load_n(&bands, __ATOMIC_SEQ_CST);
    float target_split = mask == BAND_ALL ? 0.0f : 1.0f;
    for (unsigned int i = 0; i < frames; i++) {
        for (unsigned int b = 0; b < 3u; b++)
            p->gain[b] = toward(p->gain[b], (mask >> b) & 1u ? 1.0f : 0.0f);
        p->split = toward(p->split, target_split);
        float *sample[2] = {&block[i].left, &block[i].right};
        float kept[2];
        for (unsigned int c = 0; c < 2u; c++) {
            float x = *sample[c];
            float upper = run(&p->upper[1][c], lp_upper, run(&p->upper[0][c], lp_upper, x));
            float low = run(&p->low[1][c], lp_lower, run(&p->low[0][c], lp_lower, upper));
            float mid = run(&p->mid[1][c], hp_lower, run(&p->mid[0][c], hp_lower, upper));
            float high = run(&p->high[1][c], hp_upper, run(&p->high[0][c], hp_upper, x));
            float sent = p->gain[0] * low + p->gain[1] * mid + p->gain[2] * high;
            kept[c] = p->split * ((low + mid + high) - sent);
            if (rewrite) *sample[c] = x + p->split * (sent - x);
        }
        if (keep) { keep[i].left = kept[0]; keep[i].right = kept[1]; }
    }
}

/* ROLL records the whole signal when its output is split. */
static void capture(struct rx3_stereo *block, unsigned int frames)
{
    if (splits_output(audio->beat_fx_type())) neutral(&capture_path);
    else split(&capture_path, block, 0, frames, 1);
}

static void send(struct rx3_stereo *block, unsigned int frames)
{
    /* shortcut: a block longer than the dry buffer passes unsplit; native
       blocks are far shorter, recheck if the player's buffer size changes. */
    if (frames > RX3_BEAT_FX_CAPTURE_FRAMES) { dry_frames = 0; return; }
    /* Latched for ret(): the effect may switch inside the native call. */
    output_split = splits_output(audio->beat_fx_type());
    split(&effect_path, block, dry, frames, !output_split);
    dry_frames = frames;
}

static void ret(struct rx3_stereo *block, unsigned int frames)
{
    if (frames != dry_frames) return;
    if (output_split) split(&output_path, block, 0, frames, 1);
    else neutral(&output_path);
    for (unsigned int i = 0; i < frames; i++) {
        block[i].left += dry[i].left;
        block[i].right += dry[i].right;
    }
}

static const struct rx3_beat_fx_client client = {capture, send, ret};

/* Each press arrives once per mixer channel, 1 then 2: channel 1 toggles,
   and every copy is consumed so the native COLOR FX never sees these keys. */
static int on_key(const struct rx3_key_event *e)
{
    unsigned int band = e->key == RX3_KEY_COLOR_FX_SPACE ? 0u :
                        e->key == RX3_KEY_COLOR_FX_DUB_ECHO ? 1u :
                        e->key == RX3_KEY_COLOR_FX_SWEEP ? 2u : 3u;
    if (band > 2u) return 0;
    if (e->operation == 0u && e->channel == 1u) __atomic_fetch_xor(&bands, 1u << band, __ATOMIC_SEQ_CST);
    return 1;
}

/* RX3_LIGHT_COLOR_FX_SPACE, DUB_ECHO and SWEEP are 0, 1 and 2: the band bits. */
static void light(unsigned int deck, unsigned int control, struct rx3_light *state)
{
    (void)deck;
    if (control > RX3_LIGHT_COLOR_FX_SWEEP) return;
    state->state = (__atomic_load_n(&bands, __ATOMIC_SEQ_CST) >> control) & 1u ? RX3_LIGHT_ON
                                                                                : RX3_LIGHT_OFF;
}

static int configured(void)
{
    const char *value = getenv("RX3_BEATFX_EQ");
    return value && value[0] == '1' && !value[1];
}

static void stop(void)
{
    if (audio) audio->release_beat_fx(owner);
    if (input) input->unregister_owner(owner);
    audio = 0; input = 0;
}

static int start(const struct rx3_services *services)
{
    input = services->input; audio = services->audio;
    if (!input || !audio || !audio->beat_fx_type) return 0;
    __atomic_store_n(&bands, BAND_ALL, __ATOMIC_SEQ_CST);
    neutral(&effect_path); neutral(&capture_path); neutral(&output_path);
    dry_frames = output_split = 0;
    if (input->register_key(owner, 10u, on_key) &&
        input->register_lights(owner, RX3_LIGHTS_MIXER, light) &&
        audio->claim_beat_fx(owner, &client)) return 1;
    stop();
    return 0;
}

const struct rx3_module rx3_beatfx_eq_module = {
    RX3_MODULE_API_VERSION, sizeof(struct rx3_module), owner, configured, start, stop,
    0, 0, 0, 0, 0, 0
};
