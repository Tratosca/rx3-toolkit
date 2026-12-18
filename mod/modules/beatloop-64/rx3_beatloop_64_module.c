/* SPDX-License-Identifier: MPL-2.0
 *
 * The 64 on BEAT LOOP pad 8.
 *
 * module.sh moves the loop lengths; this puts a label on the pad that now
 * starts 64 beats. The label is composed at startup from the player's own 16,
 * 4 and 32 (rx3_beatloop_64_label.h), read from the deck's image file, and
 * takes the place of the 1/4 label: that pair of images is no longer shown on
 * the page, and nothing else in the player draws it. Only once both images
 * are registered does pad 8 point at them.
 *
 * Everything here is optional to the deck: any surprise leaves pad 8 showing
 * 32 and the loop lengths as module.sh set them. start() never fails, because
 * one refused module stops every module the core runs.
 */
#include "../core/api/rx3_module_api.h"
#include "../core/api/rx3_io.h"
#include "rx3_beatloop_64_label.h"

#define log_line rx3_framework->log_line

#define IMAGE_FILE "/root/gui/pset/imagedata/imagedata.dat"
#define RECORD_BYTES 44u

/* Stock labels, by image id. */
#define LABEL_16_OFF 5113u
#define LABEL_16_ON  5114u
#define LABEL_32_OFF 5123u
#define LABEL_32_ON  5124u
#define LABEL_4_OFF  5131u
#define LABEL_4_ON   5132u
/* The 1/4 pair this takes over. */
#define LABEL_64_OFF 5119u
#define LABEL_64_ON  5120u

/* Image id word (+12) of Obj_CTRL_PAD_GRP_BEATLOOP_GRP_BEATLOOP1_LNK_PAD8_IMG_32_OFF/_ON,
   firmware 1.19. */
#define PAD8_OFF_IMAGE 0x0052ee6cul
#define PAD8_ON_IMAGE  0x0052ee54ul

static uint16_t sources[6][BL64_PIXELS];
static uint16_t composed[2][BL64_PIXELS];
static int pad8_pointed;

/* One stock label's pixels, checked to be the 148x20 keyed image expected. */
static int read_label(int fd, off_t size, unsigned int image, uint16_t *pixels)
{
    uint8_t record[RECORD_BYTES];
    uint16_t width, height;
    uint32_t offset;
    if (lseek(fd, (off_t)(image * RECORD_BYTES), 0) < 0 ||
        rx3_read_exactly(fd, record, sizeof(record)) < 0)
        return 0;
    memcpy(&width, record + 4u, 2u);
    memcpy(&height, record + 6u, 2u);
    memcpy(&offset, record + 0x20u, 4u);
    if (width != BL64_W || height != BL64_H || record[0x18u] != 2u || record[0x19u] != 0u)
        return 0;
    if ((off_t)offset > size || size - (off_t)offset < (off_t)(BL64_PIXELS * 2u)) return 0;
    return lseek(fd, (off_t)offset, 0) >= 0 &&
           rx3_read_exactly(fd, pixels, BL64_PIXELS * 2u) == 0;
}

static int compose_labels(void)
{
    static const unsigned int wanted[6] = {
        LABEL_32_OFF, LABEL_16_OFF, LABEL_4_OFF, LABEL_32_ON, LABEL_16_ON, LABEL_4_ON,
    };
    int fd = open(IMAGE_FILE, O_RDONLY);
    if (fd < 0) return 0;
    off_t size = lseek(fd, 0, 2);
    int ok = size > 0;
    for (unsigned int i = 0; ok && i < 6u; i++) ok = read_label(fd, size, wanted[i], sources[i]);
    close(fd);
    return ok &&
           bl64_compose(sources[0], sources[1], sources[2], composed[0]) &&
           bl64_compose(sources[3], sources[4], sources[5], composed[1]);
}

static int point_pad8(uint32_t from_off, uint32_t from_on, uint32_t to_off, uint32_t to_on)
{
    if (!rx3_framework->write_guarded(PAD8_OFF_IMAGE, &from_off, &to_off, 4u)) return 0;
    if (rx3_framework->write_guarded(PAD8_ON_IMAGE, &from_on, &to_on, 4u)) return 1;
    rx3_framework->write_guarded(PAD8_OFF_IMAGE, &to_off, &from_off, 4u);
    return 0;
}

static int beatloop_64_start(void)
{
    pad8_pointed = 0;
    if (!rx3_framework->images || !rx3_framework->images->replace || !rx3_framework->write_guarded) {
        log_line("beatloop-64: no image service; pad 8 keeps the 32 label");
        return 1;
    }
    if (!compose_labels()) {
        log_line("beatloop-64: stock labels not as expected; pad 8 keeps the 32 label");
        return 1;
    }
    /* The core copies the pixels. A dark label only: the light theme shows it too. */
    if (!rx3_replace_image(LABEL_64_OFF, composed[0], 0, BL64_W, BL64_H) ||
        !rx3_replace_image(LABEL_64_ON, composed[1], 0, BL64_W, BL64_H)) {
        log_line("beatloop-64: label images not registered; pad 8 keeps the 32 label");
        return 1;      /* the core releases a registered half when the module stops */
    }
    if (!point_pad8(LABEL_32_OFF, LABEL_32_ON, LABEL_64_OFF, LABEL_64_ON)) {
        log_line("beatloop-64: pad 8 record not stock; pad 8 keeps the 32 label");
        return 1;
    }
    pad8_pointed = 1;
    log_line("beatloop-64: pad 8 shows 64");
    return 1;
}

/* Once a published table holds the label, pad 8 keeps pointing at it. */
static void beatloop_64_stop(void)
{
    if (!pad8_pointed || !rx3_framework || !rx3_framework->images) return;
    if (rx3_framework->images->replaced(LABEL_64_OFF)) return;
    point_pad8(LABEL_64_OFF, LABEL_64_ON, LABEL_32_OFF, LABEL_32_ON);
    pad8_pointed = 0;
}

RX3_MODULE(rx3_beatloop_64_module,
    .name = "beatloop-64",
    .start = beatloop_64_start, .stop = beatloop_64_stop);
