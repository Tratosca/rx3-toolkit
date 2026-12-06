#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# TOUCH CUE.
# The code lives in the performance core's shared object; this module decides
# whether it runs, and owns its documentation and tests.

module_begin touch-cue touch_cue

TOUCH_CUE_READY=0

touch_cue_prepare()
{
    [ -r "$CORE_OBJECT" ] || {
        say "TOUCH CUE disabled: the performance core is not selected"
        return 0
    }
    export RX3_TOUCH_CUE=1
    TOUCH_CUE_READY=1
    running=$(rbp_environment_value RX3_TOUCH_CUE)
    if [ "$running" != "1" ]; then
        say "TOUCH CUE needs a restart: running rbp carries RX3_TOUCH_CUE=[${running:-none}]"
        request_rbp_restart
    fi
    say "TOUCH CUE prepared"
}

touch_cue_after_launch()
{
    [ "$TOUCH_CUE_READY" = "1" ] || return 0
    say "TOUCH CUE active"
}

register_prepare_hook touch_cue_prepare
register_after_launch_hook touch_cue_after_launch
