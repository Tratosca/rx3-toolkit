/* SPDX-License-Identifier: MPL-2.0 */
/* The main-screen wordmark. The module owns the artwork, its size and its
 * native placement; the core's image service owns the tables that point at
 * it. */
#include "../core/api/rx3_module_api.h"
static const struct rx3_services *framework;
#define log_line framework->log_line
#define log_number framework->log_number
#include "rx3_logo_decl.h"

#include "rx3_logo_feature.h"

/* The module exports RX3_LOGO=1 only when the artwork reached the drive. */
static int logo_configured(void)
{
    const char *logo = getenv("RX3_LOGO");
    return logo && logo[0] == '1';
}

static int logo_start(const struct rx3_services *services)
{
    framework = services;
    if (!services->images || !services->images->replace) return 0;
    /* Read once at startup: the artwork has no controls, and the player asks
       for it while it builds the screen rather than when a deck loads. */
    if (!logo_feature_install()) {
        log_line("module failed: logo artwork or placement");
        return 0;
    }
    /* The core keeps its own copy of the pixels. */
    int replaced = services->images->replace(LOGO_IMAGE_INDEX, main_logo_pixels,
                                             main_logo_light_ready ? main_logo_light_pixels : 0,
                                             main_logo_width, main_logo_height);
    logo_free_pixels();
    if (!replaced) {
        logo_restore_position((uint32_t *)LOGO_PLACEMENT);
        log_line("module failed: logo image could not be registered");
        return 0;
    }
    log_line("main logo replaces the stock wordmark");
    log_number("  width  =", main_logo_width);
    log_number("  height =", main_logo_height);
    return 1;
}

/* Once a published image table has the artwork, it keeps its placement too. */
static void logo_stop(void)
{
    if (!framework || !framework->images) return;
    if (framework->images->replaced(LOGO_IMAGE_INDEX)) {
        log_line("logo retained: the published image table references it");
        return;
    }
    logo_restore_position((uint32_t *)LOGO_PLACEMENT);
}

const struct rx3_module rx3_logo_module = {
    .version = RX3_MODULE_API_VERSION, .size = sizeof(struct rx3_module),
    .name = "logo", .configured = logo_configured,
    .start = logo_start, .stop = logo_stop
};
