#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Dual Waveform.
# The code lives in the performance core's shared object; this module decides
# whether it runs, and owns its documentation and tests.

module_begin dual-waveform dual_waveform

DUAL_WAVEFORM_READY=0

# Settings come from the toolkit as one line "<style> <time>" in settings.txt.
# Words are matched against fixed lists and never evaluated.
DUAL_WAVEFORM_SETTINGS=/mnt/iso/modules/dual-waveform/settings.txt

dual_waveform_prepare()
{
    [ -r "$CORE_OBJECT" ] || {
        say "Dual Waveform disabled: the performance core is not selected"
        return 0
    }
    dw_style=3000x
    dw_time=remain
    if [ -r "$DUAL_WAVEFORM_SETTINGS" ]; then
        read -r dw_style dw_time _ < "$DUAL_WAVEFORM_SETTINGS"
    fi
    case "$dw_style" in 3000x|classic) ;; *) dw_style=3000x ;; esac
    case "$dw_time" in remain|elapsed) ;; *) dw_time=remain ;; esac
    module_export RX3_DUAL_WAVEFORM 1 "Dual Waveform"
    module_export RX3_DUAL_WAVEFORM_STYLE "$dw_style" "Dual Waveform design"
    module_export RX3_DUAL_WAVEFORM_TIME "$dw_time" "Dual Waveform time display"
    DUAL_WAVEFORM_READY=1
    say "Dual Waveform prepared: design $dw_style, time $dw_time"
    return 0
}

dual_waveform_after_launch()
{
    [ "$DUAL_WAVEFORM_READY" = "1" ] || return 0
    say "Dual Waveform active"
}

register_prepare_hook dual_waveform_prepare
register_after_launch_hook dual_waveform_after_launch
