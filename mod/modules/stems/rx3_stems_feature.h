/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_STEMS_FEATURE_H
#define RX3_STEMS_FEATURE_H

#include "rx3_stems_loader.h"
#include "rx3_stems_echo.h"

static int block_is_silent(const struct rx3_stereo *output, unsigned int frames)
{
    for (unsigned int i = 0; i < frames; i++)
        if (output[i].left != 0.0f || output[i].right != 0.0f)
            return 0;
    return 1;
}

/* Audio thread, after the deck's TimeStretch stage. The reader check keeps a
   stale request from mixing into the next track. */
static void stems_stream(unsigned int deck, const void *reader, int position,
                         struct rx3_stereo *output, unsigned int frames)
{
    if (deck >= 2u || !__atomic_load_n(&stems_callbacks_enabled, __ATOMIC_SEQ_CST)) return;
    struct stems_deck_context *context = &stems_decks[deck];
    __sync_add_and_fetch(&context->readers_active, 1u);
    if (__atomic_load_n(&context->reader, __ATOMIC_SEQ_CST) == reader) {
        int silent = block_is_silent(output, frames);
        if (!stems_echo_pads) {
            if (!silent) stems_mix(context, position, output, frames);
            __sync_sub_and_fetch(&context->readers_active, 1u);
            return;
        }
        int advanced = stems_echo_begin(context, position, frames);
        /* Silence that does not move is a stopped deck: the echo holds. */
        if (!silent || advanced) {
            stems_echo_capture(context, position, output, frames);
            if (!silent) stems_mix(context, position, output, frames);
            stems_echo_render(context, position, output, frames);
        }
    }
    __sync_sub_and_fetch(&context->readers_active, 1u);
}

/* SLIP LOOP pads toggle the prepared roles once the set is resident: pads 5
   to 7 by default, or pads 1 to 3 with pads 5 to 7 echoing them out when STEM
   PADS is ECHO OUT. Pads without a role stay native. A
   captured press also takes its release, so the native loop never sees half of
   a gesture. */
static int stems_pad(const struct rx3_pad_event *event)
{
    unsigned int code = event->code;
    if (!__atomic_load_n(&stems_callbacks_enabled, __ATOMIC_SEQ_CST) ||
        code < 0x4117u || code > 0x411eu || event->deck >= 2u) return 0;
    unsigned int operation = event->operation;
    unsigned int deck = event->deck, pad = code - 0x4117u, captured = 1u << pad;
    if (!stems_echo_pads && pad < 4u) return 0;
    struct stems_deck_context *context = &stems_decks[deck];
    unsigned int bit = stems_display_order[pad & 3u];
    if (!operation && event->pad_mode == 2u &&
        context->status == 2u && context->reader && context->armed && (stems_available(context) & bit)) {
        __atomic_fetch_or(&captured_pad_mask[deck], captured, __ATOMIC_SEQ_CST);
        if (pad < 4u || !stems_echo_pads) {
            stems_toggle(context, bit);
        } else {
            int bpm = rx3_framework->audio->deck_bpm(deck);
            __atomic_store_n(&context->echo_report, (unsigned int)bpm + 1u, __ATOMIC_SEQ_CST);
            stems_echo_out(context, bit, stems_beat_frames(bpm));
        }
        return 1;
    }
    if (__atomic_load_n(&captured_pad_mask[deck], __ATOMIC_SEQ_CST) & captured) {
        if (operation == 2u || operation == 3u)
            __atomic_fetch_and(&captured_pad_mask[deck], ~captured, __ATOMIC_SEQ_CST);
        return 1;
    }
    return 0;
}

/* SLIP LOOP pads blink while the set loads. Then the toggle pads hold their
   role colour, dimmed when the role is off. With ECHO OUT, pads 5 to 7 sit
   dimmed while they have a role to echo, blink while it rings and go dark
   while it is off. Pads without a role stay native. */
static void stems_light(unsigned int deck, unsigned int control, struct rx3_light *light)
{
    if (deck >= 2u || control > 7u || (!stems_echo_pads && control < 4u)) return;
    struct stems_deck_context *context = &stems_decks[deck];
    if (!__atomic_load_n(&stems_callbacks_enabled, __ATOMIC_SEQ_CST) ||
        !context->reader || !context->armed) return;
    unsigned int slot = control & 3u, bit = stems_display_order[slot];
    if (!(stems_available(context) & bit)) return;
    const struct stems_rgb *c = &stems_pad_colour[slot];
    light->rgb = ((uint32_t)c->red << 16u) | ((uint32_t)c->green << 8u) | c->blue;
    if (!context->payloads[0].data) {
        light->state = RX3_LIGHT_BLINK;
    } else if (control < 4u || !stems_echo_pads) {
        light->state = stems_selected(context) & bit ? RX3_LIGHT_ON : RX3_LIGHT_DIM;
    } else if (stems_echo_running(context, bit)) {
        light->state = RX3_LIGHT_BLINK;
    } else {
        light->state = RX3_LIGHT_DIM;
        if (!(stems_selected(context) & bit)) light->rgb = 0u;
    }
    if (!stems_any_deck_loading()) stems_blink_idle();
}

/* Whether Stemwave may read the two functions below: set once the stream is
   hooked, cleared first when Stems stops. */
static unsigned int stems_publishing;

/* Publish values to Stemwave, never the PCM context. */
static struct stems_mix_state stems_mix_state(unsigned int deck)
{
    const struct stems_deck_context *context = &stems_decks[deck];
    struct stems_mix_state state = {
        stems_selected(context), stems_available(context),
        __atomic_load_n(&context->reader, __ATOMIC_SEQ_CST) &&
        __atomic_load_n(&context->armed, __ATOMIC_SEQ_CST) &&
        __atomic_load_n(&context->payloads[0].data, __ATOMIC_SEQ_CST)
    };
    return state;
}

/* Copy under the same reader barrier as PCM. Loading/unloading never exposes
   stale package pointers to the separate Stemwave module. */
/* Formats: 0 blue, 1 RGB, 3 three-band. 2 was the three-band of the old v2
   envelopes, which nothing asks for: such a package keeps the drawn waveform. */
static unsigned int stems_waveform(unsigned int deck, unsigned int mask,
                                    unsigned int format, uint8_t *out, unsigned int count)
{
    if(deck>=2u || format>3u || format==2u || !out) return 0;
    struct stems_deck_context *context=&stems_decks[deck];
    unsigned int copied=0, stride=format==3u?3u:format+1u;
    __sync_add_and_fetch(&context->readers_active,1u);
    if (!__atomic_load_n(&context->reader,__ATOMIC_SEQ_CST) ||
        !context->armed) goto done;
    /* Audio without prepared waveforms must retain the native display. */
    if(context->payloads[0].data && !context->payloads[0].wave) {
        copied=0xfffffffeu; goto done;
    }
    if(!context->payloads[0].wave) goto done;
    const uint8_t *wave=context->payloads[0].wave;
    const struct rx3_wave_header *header=(const void *)wave;
    if(header->version==4u && stride!=header->stride) {
        copied=0xfffffffeu; goto done;
    }
    /* Rekordbox measures a lossy source a few columns from the decoder that built
       the package, as much as four across a real library. Copy the columns both
       axes share and leave a missing tail silent; only a larger gap, or a legacy
       file, keeps the native waveform. */
    unsigned int shared=count<header->count?count:header->count;
    unsigned int gap=count<header->count?header->count-count:count-header->count;
    if(!count || gap>(header->version>=2u?8u:0u)) { copied=0xffffffffu; goto done; }
    if(mask & ~stems_available(context)) goto done;
    if(!mask) { memset(out,0,count*stride); copied=count; goto done; }
    const struct rx3_wave_entry *entries=(const void *)(wave+128u);
    if(header->version==4u) {
        if(mask>header->roles) goto done;
        memcpy(out,wave+(unsigned int)entries[mask-1u].offset,shared*stride);
        memset(out+shared*stride,0,(count-shared)*stride);
        copied=count;
    } else if(header->version>=2u) {
        if(format==3u && header->version!=3u) goto done;
        if(mask>header->roles) goto done;
        const uint8_t *data=wave+(unsigned int)entries[mask-1u].offset;
        unsigned int offset=format==0u?0u:format==1u?1u:3u;
        for(unsigned int i=0;i<shared;i++)
            memcpy(out+i*stride,data+i*6u+offset,stride);
        memset(out+shared*stride,0,(count-shared)*stride);
        copied=count;
    } else {
        /* Old files only contain single-role curves in one display format.
           Never pass an envelope sum off as the waveform of a mixed signal. */
        if(stride!=header->stride || format>=2u || (mask & (mask-1u))) goto done;
        unsigned int role=mask==2u?0u:mask==1u?1u:2u;
        if(role>=header->roles || (mask==1u && header->roles==4u)) goto done;
        memcpy(out,wave+(unsigned int)entries[role].offset,count*stride);
        copied=count;
    }
done:
    __sync_sub_and_fetch(&context->readers_active,1u);
    return copied;
}

struct stems_mix_state stems_mix_read(unsigned int deck)
{
    struct stems_mix_state empty = {0, 0, 0};
    if (deck >= 2u || !__atomic_load_n(&stems_publishing, __ATOMIC_SEQ_CST)) return empty;
    return stems_mix_state(deck);
}

unsigned int stems_wave_read(unsigned int deck, unsigned int mask, unsigned int format,
                             uint8_t *out, unsigned int count)
{
    return deck < 2u && format < 4u && out && __atomic_load_n(&stems_publishing, __ATOMIC_SEQ_CST)
        ? stems_waveform(deck, mask, format, out, count) : 0;
}

static int stems_setting_is(const char *value, const char *word)
{
    if (!value) return 0;
    while (*value && *value == *word) { value++; word++; }
    return *value == *word;
}

static int stems_feature_install(void)
{
    /* STEM PADS: bottom keeps the roles on pads 5 to 7, echo moves them to
       pads 1 to 3 and echoes them out from pads 5 to 7. */
    stems_echo_pads = (unsigned int)stems_setting_is(rx3_framework->settings->value("stems.pads"), "echo");
#ifdef RX3_OVERCUE_PROTOTYPE
    if(getenv("RX3_OVERCUE_ROOT")&&!rx3_overcue_start())return 0;
#endif
    for (unsigned int i = 0; i < 2u; i++) {
        stems_decks[i].selection = 0u;
        stems_decks[i].transition_cursor = TRANSITION_FRAMES;
    }
    if (!rx3_framework->audio->on_deck_stream(stems_stream) ||
        !rx3_framework->input->on_pad(20u, stems_pad) ||
        !rx3_framework->input->on_lights(RX3_LIGHTS_SLIP_LOOP, stems_light) ||
        !rx3_framework->loader->claim(&stems_decks)) return 0;
    __atomic_store_n(&stems_publishing, 1u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&stems_callbacks_enabled, 1u, __ATOMIC_SEQ_CST);
    return rx3_framework->panels->register_row(&stems_row);
}

/* The core has already withdrawn the row, and drained the stream, pad and LED
   callbacks. Stemwave stops reading here; the deck drains below cover a
   waveform read already under way. */
static void stems_feature_remove(void)
{
    __atomic_store_n(&stems_publishing, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&stems_callbacks_enabled, 0u, __ATOMIC_SEQ_CST);
    /* Queued loads are dropped and a running one finishes before this
       returns; pending requests are released below. */
    rx3_framework->loader->release(&stems_decks);
    for (unsigned int deck = 0; deck < 2u; deck++) {
        stems_release_request(stems_pending_loads[deck]);
        stems_pending_loads[deck] = 0;
        __atomic_store_n(&stems_decks[deck].reader, 0, __ATOMIC_SEQ_CST);
        stems_drain(&stems_decks[deck]);
        for (unsigned int i = 0; i < 3u; i++) {
            if (stems_decks[deck].pending_fds[i] >= 0) close(stems_decks[deck].pending_fds[i]);
            stems_decks[deck].pending_fds[i] = -1;
            release_payload(&stems_decks[deck].payloads[i]);
        }
        stems_decks[deck].payload_count = 0u;
    }
#ifdef RX3_OVERCUE_PROTOTYPE
    rx3_overcue_stop();
#endif
}

#endif /* RX3_STEMS_FEATURE_H */
