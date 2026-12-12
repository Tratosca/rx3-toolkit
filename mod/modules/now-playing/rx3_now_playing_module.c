/* SPDX-License-Identifier: MPL-2.0 */
#include "../core/api/rx3_module_api.h"
#include "rx3_now_playing_decl.h"
static const struct rx3_services *framework;

#include "rx3_now_playing_feature.h"
static int start(const struct rx3_services *services)
{
    framework = services;
    return now_playing_feature_install();
}
RX3_MODULE(rx3_now_playing_module,
    .name = "now-playing", .start = start, .stop = now_playing_feature_remove);
