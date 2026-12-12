/* SPDX-License-Identifier: MPL-2.0 */
#include "rx3_screen.h"
#define SCREEN_CLIENTS 4u
static const struct rx3_screen_client *clients[SCREEN_CLIENTS];
/* Touch state belongs to the native UI thread. `held` survives the release of
   its client so the rest of the gesture never reaches the player. */
static const struct rx3_screen_client *capturing;
static int held;
static void (*native_draw)(void *, const void *, int, int, int, int, uint32_t);
static int (*native_deck_view)(void);

void rx3_screen_bind(void (*draw)(void *, const void *, int, int, int, int, uint32_t),
                     int (*deck_view)(void))
{
    native_draw = draw;
    native_deck_view = deck_view;
}
static int claim(const struct rx3_screen_client *client)
{
    if (!client) return 0;
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++)
        if (__atomic_load_n(&clients[i], __ATOMIC_ACQUIRE) == client) return 0;
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *empty = 0;
        if (__atomic_compare_exchange_n(&clients[i], &empty, client, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;
    }
    return 0;
}
static void release(const struct rx3_screen_client *client)
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *expected = client;
        __atomic_compare_exchange_n(&clients[i], &expected, 0, 0,
                                    __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    }
    const struct rx3_screen_client *expected = client;
    __atomic_compare_exchange_n(&capturing, &expected, 0, 0,
                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}
static void draw_image(void *render, const void *model,
                       int x1, int y1, int x2, int y2, uint32_t image_id)
{
    if (native_draw) native_draw(render, model, x1, y1, x2, y2, image_id);
}
static int deck_view(void)
{
    return native_deck_view && native_deck_view();
}
void rx3_screen_release(const struct rx3_screen_client *client) { release(client); }
const struct rx3_screen_service rx3_screen = {claim, draw_image, deck_view};

unsigned int rx3_screen_clients(void)
{
    unsigned int count = 0;
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++)
        count += __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE) != 0;
    return count;
}
void rx3_screen_pending(void)
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->pending) c->pending();
    }
}
int rx3_screen_draw_image(void *render, const void *image)
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->draw_image && c->draw_image(render, image)) return 1;
    }
    return 0;
}
int rx3_screen_hide_text(const void *text)
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->hide_text && c->hide_text(text)) return 1;
    }
    return 0;
}
int rx3_screen_hide_image(const void *image)
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->hide_image && c->hide_image(image)) return 1;
    }
    return 0;
}
void rx3_screen_after_image(void *render, const void *image, void (*draw)(void *, void *))
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->after_image) c->after_image(render, image, draw);
    }
}
int rx3_screen_draw_text(void *render, void *text, void (*draw)(void *, void *))
{
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->draw_text && c->draw_text(render, text, draw)) return 1;
    }
    return 0;
}
int rx3_screen_touch(int x, int y, int pressed, int begin)
{
    if (held) {
        const struct rx3_screen_client *c = __atomic_load_n(&capturing, __ATOMIC_ACQUIRE);
        if (c) c->touch(x, y, pressed);
        if (!pressed) {
            held = 0;
            __atomic_store_n(&capturing, 0, __ATOMIC_RELEASE);
        }
        return 1;
    }
    if (!pressed || !begin) return 0;
    for (unsigned int i = 0; i < SCREEN_CLIENTS; i++) {
        const struct rx3_screen_client *c = __atomic_load_n(&clients[i], __ATOMIC_ACQUIRE);
        if (c && c->touch && c->touch(x, y, pressed)) {
            __atomic_store_n(&capturing, c, __ATOMIC_RELEASE);
            held = 1;
            return 1;
        }
    }
    return 0;
}
