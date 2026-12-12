/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_STEMS_MIX_H
#define RX3_STEMS_MIX_H
#include "../core/api/rx3_platform.h"
/* What the Stems unit publishes to the Stemwave unit of the same module. Both
 * readers return nothing until Stems has started, and again once it stops.
 * They run on render and waveform threads: no allocation, I/O or waiting. */

/* A copied observation. Role bits match the stem container's public roles.
 * ready=0 means the audible stream is stock: render all available roles.
 * Never retain a pointer into Stems. */
struct stems_mix_state { unsigned int selected, available, ready; };
struct stems_mix_state stems_mix_read(unsigned int deck);

/* Copies BLUE (format 0, stride 1), RGB (1, stride 2), legacy 3Band
   (2, stride 3), or PWV7 (3, stride 3) columns on the native 150 Hz grid. Never
   returns a pointer into Stems. count must equal the complete track axis.
   Returns 0 for unavailable, count on success.
   0xfffffffe: intentional audio-only package, preserve native display.
   0xffffffff: incompatible column axis. A count=0 probe writes nothing. */
unsigned int stems_wave_read(unsigned int deck, unsigned int mask, unsigned int format,
                             uint8_t *out, unsigned int count);
#endif
