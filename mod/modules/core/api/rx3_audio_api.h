/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_AUDIO_API_H
#define RX3_AUDIO_API_H
#include "rx3_platform.h"
/* Typed audio stages. Each stage has one owner at a time; a second claim
 * fails without replacing the first. Processing runs on the player's audio
 * threads and must not allocate, perform I/O or wait. The core counts callers
 * in flight: release() detaches the native hook, drains admitted callbacks
 * and only then returns, so it must not be called from a callback. Buffers
 * belong to the player and are valid only during the call.
 */
struct rx3_stereo { float left, right; };

/* A deck's playback stream after speed and master tempo (TimeStretch), the
 * signal the deck actually plays. `position` is the reader frame of the first
 * output frame at 44.1 kHz; `reader` identifies the deck's current PcmReader
 * and changes with each track load. */
typedef void (*rx3_deck_stream_fn)(unsigned int deck, const void *reader, int position,
                                   struct rx3_stereo *output, unsigned int frames);
/* The master bus before the microphone talkover attenuator. */
typedef void (*rx3_master_fn)(struct rx3_stereo *output, unsigned int frames);

/* BEAT FX, on whichever bus it is assigned to (CH1, CH2 or MASTER), once per
 * block. capture() first rewrites a copy of the block that Roll and Slip Roll
 * record ahead of time; the bus is unchanged. send() then rewrites, in place,
 * the block the effect is about to process, and ret() gets that block back
 * from the effect. Blocks longer than RX3_BEAT_FX_CAPTURE_FRAMES are recorded
 * unchanged, without capture(). All three are required. */
#define RX3_BEAT_FX_CAPTURE_FRAMES 4096u
struct rx3_beat_fx_client {
    void (*capture)(struct rx3_stereo *block, unsigned int frames);
    void (*send)(struct rx3_stereo *block, unsigned int frames);
    void (*ret)(struct rx3_stereo *block, unsigned int frames);
};
/* The player's own numbering, djengine::EnBeatEffectType in rbp 1.19. */
enum rx3_beat_fx_type {
    RX3_BEAT_FX_OFF, RX3_BEAT_FX_REVERB, RX3_BEAT_FX_TRANS, RX3_BEAT_FX_ROLL,
    RX3_BEAT_FX_FLANGER, RX3_BEAT_FX_ECHO, RX3_BEAT_FX_DELAY, RX3_BEAT_FX_SPIRAL,
    RX3_BEAT_FX_PITCH, RX3_BEAT_FX_PHASER, RX3_BEAT_FX_FILTER, RX3_BEAT_FX_VINYL_BRAKE,
    RX3_BEAT_FX_SLIP_ROLL, RX3_BEAT_FX_PING_PONG, RX3_BEAT_FX_HELIX
};

struct rx3_audio_service {
    int (*claim_deck_stream)(const void *owner, rx3_deck_stream_fn);
    void (*release_deck_stream)(const void *owner);
    int (*claim_master)(const void *owner, rx3_master_fn);
    void (*release_master)(const void *owner);
    int (*claim_beat_fx)(const void *owner, const struct rx3_beat_fx_client *);
    void (*release_beat_fx)(const void *owner);
    /* The player's BPM for a deck in hundredths, 0 when it has none. A call
       into the player: never from an audio callback. */
    int (*deck_bpm)(unsigned int deck);
    /* The rx3_beat_fx_type running on the block in flight, read just before
       capture() and before send(). Only from those callbacks and ret(). */
    unsigned int (*beat_fx_type)(void);
    /* Only from start(). The core keeps what this registers for the module
       that is starting and releases it when that module stops. */
    int (*on_deck_stream)(rx3_deck_stream_fn);
    int (*on_master)(rx3_master_fn);
    int (*on_beat_fx)(const struct rx3_beat_fx_client *);
};
extern const struct rx3_audio_service rx3_audio;
#endif
