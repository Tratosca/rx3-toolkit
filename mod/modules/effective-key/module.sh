#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Heard key: with MASTER TEMPO off, the deck's key follows the tempo fader.
# The code lives in Key Shift, which starts it while this module is on.

module_begin effective-key effective_key

effective_key_prepare()
{
    say "Heard key prepared: MASTER TEMPO off moves the shown key with the tempo fader"
}

register_prepare_hook effective_key_prepare
