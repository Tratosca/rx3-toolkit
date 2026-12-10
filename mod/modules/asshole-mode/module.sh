#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
module_begin asshole-mode asshole_mode
asshole_mode_prepare()
{
    say "Asshole mode: tap each deck's eye to hide or show its title"
}
register_prepare_hook asshole_mode_prepare
