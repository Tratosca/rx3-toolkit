/* SPDX-License-Identifier: MPL-2.0 */
/* The pad row's painter and touch machine, private to the core: see
   rx3_pad_widgets.c. */
#ifndef RX3_PAD_WIDGETS_H
#define RX3_PAD_WIDGETS_H
#include "../api/rx3_panel_api.h"
void pad_row_paint(void *render, const void *model, uint8_t window,
                   unsigned int deck, const struct rx3_pad_row *row);
void pad_row_clear_press(void);
int pad_row_touch(const struct rx3_pad_row *row, unsigned int deck,
                  int x, unsigned int phase);
#endif
