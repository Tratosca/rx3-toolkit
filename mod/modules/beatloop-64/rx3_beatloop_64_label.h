/* SPDX-License-Identifier: MPL-2.0
 *
 * The "64" pad label, composed on the deck from the player's own labels.
 *
 * The player ships no 64. It does ship 16, 4 and 32, each a 148x20 image in
 * its pad typeface, with a lit variant framed in blue. So the 6 is cut out of
 * 16, the 4 out of 4, and the two are set where 32 sets its two digits: the
 * same gap between them, centred on the same point. No pixel of Pioneer's
 * artwork travels with the toolkit; the label is put together from the
 * owner's own firmware, on the owner's own deck, every time it starts.
 *
 * Pure integer code over plain arrays, with no player types and no libc, so a
 * test can compile it for the computer and run it on synthetic labels.
 */
#ifndef RX3_BEATLOOP_64_LABEL_H
#define RX3_BEATLOOP_64_LABEL_H

#define BL64_W 148u
#define BL64_H 20u
#define BL64_PIXELS (BL64_W * BL64_H)
/* Where ink is looked for: inside the lit variant's one-pixel frame, with a
   pixel of margin. Every stock digit lies in rows 2..17. */
#define BL64_LEFT 2u
#define BL64_RIGHT (BL64_W - 2u)
#define BL64_TOP 2u
#define BL64_BOTTOM (BL64_H - 2u)

struct bl64_run { unsigned int from, to; };   /* columns [from, to) */

/* The label's ground: middle of the left edge, inside any frame. */
static inline unsigned short bl64_ground(const unsigned short *px)
{
    return px[(BL64_H / 2u) * BL64_W + BL64_LEFT];
}

static inline int bl64_inked(const unsigned short *px, unsigned int x, unsigned short ground)
{
    for (unsigned int y = BL64_TOP; y < BL64_BOTTOM; y++)
        if (px[y * BL64_W + x] != ground) return 1;
    return 0;
}

/* Runs of inked columns, left to right. Returns how many, or -1 past `max`. */
static inline int bl64_runs(const unsigned short *px, struct bl64_run *runs, unsigned int max)
{
    unsigned short ground = bl64_ground(px);
    unsigned int count = 0, x = BL64_LEFT;
    while (x < BL64_RIGHT) {
        if (!bl64_inked(px, x, ground)) { x++; continue; }
        if (count == max) return -1;
        runs[count].from = x;
        while (x < BL64_RIGHT && bl64_inked(px, x, ground)) x++;
        runs[count++].to = x;
    }
    return (int)count;
}

/* out = 32 with its digits replaced by the 6 of 16 and the 4 of 4. Returns 1,
   or 0 when a source does not have the shape this expects, leaving out
   untouched. All four arrays are BL64_PIXELS long. */
static inline int bl64_compose(const unsigned short *thirty_two, const unsigned short *sixteen,
                               const unsigned short *four, unsigned short *out)
{
    struct bl64_run r32[3], r16[3], r4[2];
    if (bl64_runs(thirty_two, r32, 3) != 2 || bl64_runs(sixteen, r16, 3) != 2 ||
        bl64_runs(four, r4, 2) != 1)
        return 0;
    unsigned short ground = bl64_ground(thirty_two);
    if (bl64_ground(sixteen) != ground || bl64_ground(four) != ground) return 0;
    unsigned int gap = r32[1].from - r32[0].to;
    unsigned int six = r16[1].to - r16[1].from, width4 = r4[0].to - r4[0].from;
    unsigned int total = six + gap + width4;
    unsigned int centre2 = r32[0].from + r32[1].to;       /* twice the centre */
    if (centre2 < total) return 0;
    unsigned int x0 = (centre2 - total) / 2u, x1 = x0 + six + gap;
    if (x0 < BL64_LEFT || x1 + width4 > BL64_RIGHT) return 0;

    for (unsigned int i = 0; i < BL64_PIXELS; i++) out[i] = thirty_two[i];
    for (unsigned int y = BL64_TOP; y < BL64_BOTTOM; y++) {
        unsigned short *row = out + y * BL64_W;
        for (unsigned int x = r32[0].from; x < r32[1].to; x++) row[x] = ground;
        for (unsigned int k = 0; k < six; k++) row[x0 + k] = sixteen[y * BL64_W + r16[1].from + k];
        for (unsigned int k = 0; k < width4; k++) row[x1 + k] = four[y * BL64_W + r4[0].from + k];
    }
    return 1;
}

#endif
