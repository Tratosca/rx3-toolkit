/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_SCREEN_H
#define RX3_SCREEN_H
#include "../api/rx3_screen_api.h"
/* The module runtime releases a client when its module stops. */
void rx3_screen_release(const struct rx3_screen_client *);
/* The core's side of rx3_screen: the native hooks call these. */
void rx3_screen_bind(void (*draw)(void *, const void *, int, int, int, int, uint32_t),
                     int (*deck_view)(void));
unsigned int rx3_screen_clients(void);
void rx3_screen_pending(void);
int rx3_screen_draw_image(void *render, const void *image);
int rx3_screen_hide_text(const void *text);
int rx3_screen_hide_image(const void *image);
void rx3_screen_after_image(void *render, const void *image, void (*draw)(void *, void *));
int rx3_screen_draw_text(void *render, void *text, void (*draw)(void *, void *));
/* `begin` is the first press of a native gesture. Nonzero: consumed. */
int rx3_screen_touch(int x, int y, int pressed, int begin);
#endif
