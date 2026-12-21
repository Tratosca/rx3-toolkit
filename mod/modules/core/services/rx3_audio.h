/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_AUDIO_H
#define RX3_AUDIO_H
#include "../api/rx3_audio_api.h"
/* The owner-taking entries behind the owner-less ones. Only the module
   runtime calls them: it registers for the module that is starting and
   releases by that module when it stops. */
struct rx3_audio_owned {
    int (*claim_deck_stream)(const void *owner, rx3_deck_stream_fn);
    void (*release_deck_stream)(const void *owner);
    int (*claim_deck_position)(const void *owner, rx3_deck_position_fn);
    void (*release_deck_position)(const void *owner);
    int (*claim_master)(const void *owner, rx3_master_fn);
    void (*release_master)(const void *owner);
    int (*claim_beat_fx)(const void *owner, const struct rx3_beat_fx_client *);
    void (*release_beat_fx)(const void *owner);
};
extern const struct rx3_audio_owned rx3_audio_owned;
/* Deck identity, published by the core's PcmReader::load adapter. */
void rx3_audio_track_loading(unsigned int deck);
void rx3_audio_track_loaded(unsigned int deck, void *reader);
int rx3_audio_deck_for_reader(const void *reader);
#endif
