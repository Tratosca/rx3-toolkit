#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Screen frame rate: a measurement only. The code lives in the performance core;
# this module decides whether it runs. Its lines go to RX3_RUNTIME/mod.txt,
# which is why it requires the troubleshooting report.
module_begin screen-rate screen_rate
screen_rate_prepare()
{
    module_disabled_by_switch screen-rate && return 0
    [ -r "$CORE_OBJECT" ] || return 1
    module_export RX3_SCREEN_RATE 1 "Screen frame rate"
    say "Screen frame rate: one line in RX3_RUNTIME/mod.txt every 10 s while the screen moves"
}
register_prepare_hook screen_rate_prepare
