/* SPDX-License-Identifier: MPL-2.0 */
/* The pad glyph atlas, private to the core: see rx3_pad_atlas.c. */
#ifndef RX3_PAD_ATLAS_H
#define RX3_PAD_ATLAS_H
#include "../api/rx3_platform.h"

#define RX3_PAD_ATLAS_PATH       "/root/pdj/rx3-glyph-atlas-dark.rgb565"
#define RX3_PAD_ATLAS_LIGHT_PATH "/root/pdj/rx3-glyph-atlas-light.rgb565"

/* Private image ids for the glyphs, past the tab strip's four. The reserve is
   larger than the repertoire so a character added to the artwork does not move
   the lookup bound, which is a guarded byte patch on the player and the one
   number here that is expensive to change. */
#define RX3_PAD_GLYPH_IMAGE_BASE 0x1610u
#define RX3_PAD_GLYPH_IMAGE_MAX  150u

/* Grounds, in the order the artwork stores them. These name a ground, not a
   widget state: the atlas never learns what a button is. */
#define RX3_PAD_INK_INACTIVE 0u
#define RX3_PAD_INK_PRESSED  1u
#define RX3_PAD_INK_SELECTED 2u

#define RX3_PAD_ATLAS_MAX_BYTES (512u * 1024u)

struct __attribute__((packed)) rx3_pad_atlas_header {
    char magic[8];
    uint16_t cell_height;
    uint16_t glyph_count;
    uint16_t state_count;
    uint16_t colour_key;
    uint16_t space_advance;
    uint16_t ink_left;
};

struct __attribute__((packed)) rx3_pad_glyph {
    uint16_t codepoint;
    uint16_t width;
    uint16_t advance;
    uint16_t reserved;
    uint32_t offset;
};

extern uint8_t *pad_atlas_blob;
extern uint8_t *pad_atlas_light_blob;
extern struct rx3_pad_atlas_header pad_atlas;
extern unsigned int pad_atlas_ready;
void pad_atlas_load(void);
unsigned int pad_atlas_cell_width(unsigned int codepoint);
unsigned int pad_atlas_advance(unsigned int codepoint);
unsigned int pad_atlas_text_width(const uint16_t *text);
uint32_t pad_atlas_ground_colour(unsigned int ink);
void pad_atlas_install_records(uint8_t *table, const uint8_t *blob);
unsigned int pad_atlas_image_id(unsigned int codepoint, unsigned int ink);
#endif
