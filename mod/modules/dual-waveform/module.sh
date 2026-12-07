#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Dual Waveform.
# The code lives in the performance core's shared object; this module decides
# whether it runs, and owns its documentation and tests.
module_begin dual-waveform dual_waveform
dual_waveform_prepare()
{
    [ -r "$CORE_OBJECT" ] || return 1
    module_disabled_by_switch dual-waveform && return 0
    # Same defaults as the Toolkit. Words are matched against fixed lists and
    # never evaluated.
    dw_style=$(module_setting dual-waveform.style modern)
    dw_time=$(module_setting dual-waveform.time remain)
    case "$dw_style" in modern|classic) ;; *) dw_style=modern ;; esac
    case "$dw_time" in remain|elapsed) ;; *) dw_time=remain ;; esac
    module_export RX3_DUAL_WAVEFORM 1 "Dual Waveform"
    module_export RX3_DUAL_WAVEFORM_STYLE "$dw_style" "Dual Waveform design"
    module_export RX3_DUAL_WAVEFORM_TIME "$dw_time" "Dual Waveform time display"
    return 0
}
register_prepare_hook dual_waveform_prepare
