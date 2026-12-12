/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_SCREEN_API_H
#define RX3_SCREEN_API_H
#include "rx3_platform.h"
/* Native screen extension points: a client may replace a native image draw,
 * drop a native text draw, or capture a touch gesture. `image` and `text` are
 * the player's own draw records, borrowed for the call. Every callback is
 * optional and runs on the native UI thread, which draws and dispatches
 * touches: no allocation, I/O or waiting. Clients have process lifetime;
 * claim at start: the core releases the client when its module stops.
 */
struct rx3_screen_client {
    /* Once per native draw, before the core's own pending UI work. */
    void (*pending)(void);
    /* Nonzero when the client drew this native image itself. */
    int (*draw_image)(void *render, const void *image);
    /* Nonzero drops this native text draw. */
    int (*hide_text)(const void *text);
    /* Screen pixels (1280x800). A client that consumes the first press of a
       gesture captures it: it alone receives the rest, through the release,
       and the player sees none of it, even if the client is released
       meanwhile. Return nonzero on that first press to capture. */
    int (*touch)(int x, int y, int pressed);
    /* Nonzero skips this native image, once the core has accounted for it. */
    int (*hide_image)(const void *image);
    /* After the native image is drawn. `draw` paints a text record the way
       the core paints the player's own text. */
    void (*after_image)(void *render, const void *image, void (*draw)(void *, void *));
    /* Nonzero when the client drew this native text itself, with `draw`. */
    int (*draw_text)(void *render, void *text, void (*draw)(void *, void *));
};
struct rx3_screen_service {
    /* Only from start(); the client is released when its module stops. */
    int (*claim)(const struct rx3_screen_client *);
    /* UI thread: draw `image_id` over x1,y1..x2,y2, in the window and layer
       of the native record `model`, in that window's coordinates. */
    void (*draw_image)(void *render, const void *model,
                       int x1, int y1, int x2, int y2, uint32_t image_id);
    /* A deck view is on screen, not BROWSE. */
    int (*deck_view)(void);
};
extern const struct rx3_screen_service rx3_screen;
#endif
