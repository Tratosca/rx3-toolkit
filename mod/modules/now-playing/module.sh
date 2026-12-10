#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Now playing. The code lives in the performance core's shared object; this
# module only tells the operator where to listen.

module_begin now-playing now_playing

now_playing_prepare()
{
    say "Now playing prepared: deck state goes out on UDP 50123 over the rear USB link"
}

now_playing_after_launch()
{
    say "Now playing: listen on UDP 50123 on the computer plugged into the rear USB port"
}

register_prepare_hook now_playing_prepare
register_after_launch_hook now_playing_after_launch
