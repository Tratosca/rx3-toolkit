/* SPDX-License-Identifier: MPL-2.0 */
#ifndef RX3_THEME_CONVERSION_H
#define RX3_THEME_CONVERSION_H
/* One render-owned job. Both classification and conversion spend this budget;
   records never point into a partially filled allocation. */
#define THEME_PIXEL_BUDGET 8192u
#define THEME_JOB_BUDGET 4u
static uint8_t theme_requested[(STOCK_IMAGE_COUNT + 7u) / 8u];
static unsigned int theme_request_cursor;
static uint64_t theme_memory_next_us;
static struct {
    const uint16_t *source;
    unsigned int image, count, cursor, opaque, vivid, plate, width, height, classifying;
    int light, artwork, clear_icon_backdrop, plated;
} theme_job;

/* Watcher only: no renderer opens /proc or allocates the image arena. The
   allocation remains resident, including during theme changes and shutdown. */
static void theme_prepare_conversion(void)
{
    if (!theme_enabled || !rx3_framework->images->variants_ready()) return;
    uint64_t now = monotonic_enough_us();
    if (now < theme_memory_next_us) return;
    theme_memory_next_us = now + 250000u;
    const struct rx3_memory_service *memory = rx3_framework->memory;
    unsigned long available = memory->available_kb();
    __atomic_store_n(&theme_memory_kb, available, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&theme_arena, __ATOMIC_SEQ_CST) || available < THEME_ARENA_FLOOR_KB) return;
    /* The same floor through the shared ledger: the arena itself is inside
       it, and allocations other modules have in flight are counted. */
    if (!memory->reserve(&theme_enabled, THEME_ARENA_BYTES,
                         THEME_ARENA_FLOOR_KB - THEME_ARENA_BYTES / 1024u)) return;
    void *arena = mmap(0, THEME_ARENA_BYTES, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (arena == MAP_FAILED) {
        memory->abandon(&theme_enabled, THEME_ARENA_BYTES);
        return;
    }
    memory->settle(&theme_enabled, THEME_ARENA_BYTES);
    __atomic_store_n(&theme_arena, arena, __ATOMIC_SEQ_CST);
}

/* Render thread, from the core just before a stock image is drawn. Images the
   core has replaced never reach the conversion: native_image() refuses them. */
static void theme_remap_image(unsigned int image)
{
    /* Native BROWSE category-on artwork carries white ink over blue. */
    if (image == 0x83cu || image == 0x859u || image == 0x806u ||
        image == 0x80cu || image == 0x823u || image == 0x84au ||
        image == 0x829u || image == 0x820u || image == 0x81au ||
        image == 0x7eeu || image == 0x7fbu ||
        image == 0x96du) return;
    if (!rx3_framework->images->variants_ready() || image >= STOCK_IMAGE_COUNT) return;
    unsigned int bit = 1u << (image & 7u);
    if (!(theme_id_done[image >> 3u] & bit)) theme_requested[image >> 3u] |= bit;
}

static void theme_publish_conversion(unsigned int image, const uint16_t *pixels)
{
    (void)rx3_framework->images->publish_variant(image, pixels);
    unsigned int bit = 1u << (image & 7u);
    theme_id_done[image >> 3u] |= bit;
    theme_requested[image >> 3u] &= ~bit;
}

/* At most one full scan per admission; the number of admissions is bounded. */
static int theme_next_request(void)
{
    for (unsigned int n = 0; n < STOCK_IMAGE_COUNT; n++) {
        unsigned int image = theme_request_cursor++;
        if (theme_request_cursor == STOCK_IMAGE_COUNT) theme_request_cursor = 0;
        if (theme_requested[image >> 3u] & (1u << (image & 7u))) return (int)image;
    }
    return -1;
}

static int theme_begin_conversion(unsigned int image)
{
    struct rx3_native_image native;
    int known = rx3_framework->images->native_image(image, &native);
    uint64_t bytes = known ? (uint64_t)native.width * native.height * 2u : 0u;
    const uint16_t *source = known ? native.pixels : 0;
    if (!known || (native.format != THEME_FORMAT_RGB565 &&
                   native.format != THEME_FORMAT_RGB565_KEYED) || native.paletted ||
        !native.width || !native.height || bytes > THEME_IMAGE_MAX_BYTES) {
        theme_id_done[image >> 3u] |= 1u << (image & 7u);
        theme_requested[image >> 3u] &= ~(1u << (image & 7u));
        return 0;
    }
    for (unsigned int i = 0; i < theme_seen_count; i++) {
        if (theme_seen_source[i] == source) {
            theme_publish_conversion(image, theme_seen_pixels[i]);
            return 1;
        }
    }
    if (bytes > THEME_ARENA_BYTES - theme_arena_used) {
        theme_id_done[image >> 3u] |= 1u << (image & 7u);
        theme_requested[image >> 3u] &= ~(1u << (image & 7u));
        return 0;
    }
    memset(&theme_job, 0, sizeof(theme_job));
    theme_job.source = source;theme_job.image = image;
    theme_job.count = native.width * native.height;
    theme_job.width = native.width;
    theme_job.height = native.height;
    /* A switchable DARK screen prewarms its dormant LIGHT table. The global
       dark remap is a separate mode and still converts to dark pixels. */
    theme_job.light = !theme_global_dark;
    /* Native list icons are keyed bitmaps, but some use an opaque neutral
       square behind the symbol. Let the LIGHT row colour show through. */
    theme_job.clear_icon_backdrop = theme_job.light &&
        native.format == THEME_FORMAT_RGB565_KEYED &&
        native.width <= 32u && native.height <= 32u &&
        source[0] == 0x2945u;
    theme_job.classifying = theme_job.light;
    return 0;
}

static int theme_run_conversions(void)
{
    uint8_t *arena = __atomic_load_n(&theme_arena, __ATOMIC_SEQ_CST);
    if (!arena || !rx3_framework->images->variants_ready() ||
        __atomic_load_n(&theme_memory_kb, __ATOMIC_SEQ_CST) < THEME_CONVERT_RESERVE_KB) return 0;
    /* A partial result belongs to the mode it was started in. Its source stays
       queued, and its uncommitted arena space can be reused on a mode change. */
    if (theme_job.source) {
        struct rx3_native_image native;
        if (theme_job.light != !theme_global_dark ||
            !rx3_framework->images->native_image(theme_job.image, &native) ||
            theme_job.source != native.pixels ||
            theme_job.count != native.width * native.height)
            memset(&theme_job, 0, sizeof(theme_job));
    }
    unsigned int urgent = !theme_light_active() &&
        __atomic_load_n(&theme_toggle_pending, __ATOMIC_SEQ_CST);
    unsigned int remaining = urgent ? THEME_PIXEL_BUDGET * 8u : THEME_PIXEL_BUDGET;
    int changed = 0;
    for (unsigned int jobs = 0; jobs < (urgent ? 16u : THEME_JOB_BUDGET) && remaining; jobs++) {
        if (!theme_job.source) {
            int image = theme_next_request();
            if (image < 0) break;
            changed |= theme_begin_conversion((unsigned int)image);
            if (!theme_job.source) continue;
        }
        if (theme_job.classifying) {
            while (remaining && theme_job.cursor < theme_job.count) {
                uint16_t pixel = theme_job.source[theme_job.cursor++];remaining--;
                if (pixel == COLOUR_KEY) continue;
                unsigned int red, green, blue;
                theme_unpack(pixel, &red, &green, &blue);
                theme_job.opaque++;
                if (theme_spread(red, green, blue) > THEME_VIVID_SPREAD) theme_job.vivid++;
                theme_job.plate += (unsigned int)theme_plate_rgb(red, green, blue);
            }
            if (theme_job.cursor != theme_job.count) break;
            theme_job.artwork = theme_job.opaque &&
                theme_job.opaque * THEME_ARTWORK_PERCENT <= theme_job.vivid * 100u;
            theme_job.plated = theme_job.artwork &&
                theme_is_plated(theme_job.width, theme_job.height,
                                theme_job.opaque, theme_job.plate);
            theme_job.classifying = 0;theme_job.cursor = 0;
        }
        uint16_t *converted = (void *)(arena + theme_arena_used);
        while (remaining && theme_job.cursor < theme_job.count) {
            unsigned int i = theme_job.cursor++;remaining--;
            uint16_t pixel = theme_job.source[i];
            converted[i] = theme_job.clear_icon_backdrop && pixel == 0x2945u ?
                COLOUR_KEY : theme_job.light ?
                theme_pixel_light_for_image(theme_job.image, pixel, theme_job.artwork &&
                    !(theme_job.plated && theme_plate_pixel(pixel))) :
                theme_pixel_dark(pixel);
        }
        if (theme_job.cursor != theme_job.count) break;
        theme_arena_used += theme_job.count * 2u;
        if (theme_seen_count < 4096u) {
            theme_seen_source[theme_seen_count] = theme_job.source;
            theme_seen_pixels[theme_seen_count++] = converted;
        }
        theme_publish_conversion(theme_job.image, converted);
        theme_job.source = 0;changed = 1;
    }
    return changed;
}
#endif
