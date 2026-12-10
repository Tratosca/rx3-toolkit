#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
module_begin beatfx-eq beatfx_eq
beatfx_eq_prepare()
{
    say "BEAT FX bands: SPACE=LOW, DUB ECHO=MID, SWEEP=HIGH; lit goes through the effect"
}
register_prepare_hook beatfx_eq_prepare
