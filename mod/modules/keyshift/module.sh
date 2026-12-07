#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Per-deck key shift. The code lives in the performance core's shared object;
# this module stages its tab artwork, and owns its documentation and tests.

module_begin keyshift keyshift

keyshift_prepare()
{
    stage_panel_asset keyshift key-tab-selected || return 1
    stage_panel_asset keyshift key-tab-none || return 1
    stage_panel_asset keyshift single-key-none || return 1
    stage_panel_asset keyshift single-key-selected || return 1
    say "Key shift prepared: -12..+12 semitones per deck"
}

keyshift_after_launch()
{
    say "KEY tab: down, reset, up"
    say "raising pitch uses the runtime's own shifter, lowering uses rbp's"
}

register_prepare_hook keyshift_prepare
register_after_launch_hook keyshift_after_launch
