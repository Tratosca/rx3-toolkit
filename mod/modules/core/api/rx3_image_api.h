/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_IMAGE_API_H
#define RX3_IMAGE_API_H
#include "rx3_platform.h"
/* The core owns the native image tables: it builds the private extended
 * table, publishes it, keeps an optional light variant and selects between
 * them. Modules contribute pixels and policy; they never write a table.
 *
 * Immutable small RGB565 variants; zero is failure. The core unregisters them
 * when their module stops, after its hooks are detached. */

/* Stock records the player ships: native_image() and publish_variant()
   accept IDs below this. */
#define RX3_NATIVE_IMAGE_COUNT 0x15cdu

/* A stock record as the dark table holds it. `pixels` is absolute. */
struct rx3_native_image {
    unsigned int width, height, format, paletted;
    const uint16_t *pixels;
};

/* Display-mode policy, supplied by one owner. Both callbacks run on the
 * render thread and must not allocate, perform I/O or wait. */
struct rx3_image_policy {
    /* A stock image is about to be drawn. */
    void (*drawn)(unsigned int image);
    /* A solid fill while the light variant is shown, outside the core's own
       panel painting. Colour: blue bits 0-4, green 8-13, red 16-20. Return
       the colour to fill with. */
    unsigned int (*fill)(unsigned int colour, unsigned int width, unsigned int height);
};

struct rx3_image_service {
    /* Nonzero once both tables exist. */
    int (*variants_ready)(void);
    /* Render thread. Private, replaced and table-resident records return 0. */
    int (*native_image)(unsigned int image, struct rx3_native_image *);
    /* Render thread. Point the light record at resident converted pixels. */
    int (*publish_variant)(unsigned int image, const uint16_t *pixels);
    /* Render thread, at a render-pass boundary. */
    void (*select_variant)(int light);
    int (*light_active)(void);
    /* Nonzero while a module's pixels replace this stock image: from replace()
       until its module stops, and for good once a published table has them. */
    int (*replaced)(unsigned int image);
    /* Only from start(). The core keeps what this registers for the module
       that is starting and releases it when that module stops. */
    unsigned int (*recolour)(unsigned int source, uint16_t from, uint16_t to);
    /* Copies raw RGB565 pixels; native colour-key format follows source. */
    unsigned int (*bitmap)(unsigned int source, const uint16_t *pixels,
                           unsigned int width, unsigned int height);
    /* One policy at a time. It requests a light table and installs the
       shared fill adapter; when its module stops, the dark table is
       selected again. */
    int (*use_variants)(const struct rx3_image_policy *);
    /* Replace one stock record with colour-keyed RGB565 pixels (format 2),
       before the performance tables are built. `light` may be null. The core
       copies the pixels, so the caller may free its own at once. It frees the
       copy when the module stops, unless a published table points at it:
       then the copy stays for the life of the process. */
    int (*replace)(unsigned int image, const uint16_t *dark, const uint16_t *light,
                   unsigned int width, unsigned int height);
};
extern const struct rx3_image_service rx3_images;
#endif
