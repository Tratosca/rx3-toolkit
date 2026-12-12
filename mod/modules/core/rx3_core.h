/* SPDX-License-Identifier: MPL-2.0 */
/* What rx3_core_hook.c shares with the core units it used to include. */
#ifndef RX3_CORE_H
#define RX3_CORE_H
#include "api/rx3_platform.h"
uint64_t monotonic_enough_us(void);
extern volatile unsigned int text_template_ready;
extern volatile unsigned int performance_refresh_pending;
extern const uint16_t text_empty[];
/* Compatibility marker for the pad-fill call; captions use the glyph atlas. */
#define PAD_COLOUR_INHERIT  0x00000000u
unsigned int now_ms(void);
const void *pad_button_face(void);
void draw_native_box_local(void *render, const void *model, const void *window_model,
                           uint8_t target_window, int x1, int y1, int x2, int y2,
                           const uint16_t *label, uint32_t foreground, uint32_t background);
void draw_native_image_local(void *render, const void *model, uint8_t target_window,
                             int x1, int y1, int x2, int y2, uint32_t image_id);
#endif
