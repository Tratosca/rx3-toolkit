/* SPDX-License-Identifier: MPL-2.0 */
#include "../core/api/rx3_module_api.h"
#include "rx3_now_playing_decl.h"

#include "rx3_now_playing_feature.h"
static int start(void)
{
    return now_playing_feature_install();
}
RX3_MODULE(rx3_now_playing_module,
    .name = "now-playing", .start = start, .stop = now_playing_feature_remove,
    .track_did_load = now_playing_feature_track_did_load,
    .track_will_load = now_playing_feature_track_will_load);
