# SPDX-License-Identifier: MPL-2.0
"""Dual Waveform settings: inert, strictly validated words, never executed."""
from app.localization import LocalizedError

MODULE_ID = "dual-waveform"
STYLES = ("modern", "classic")
TIMES = ("remain", "elapsed")
DEFAULT_STYLE = "modern"
DEFAULT_TIME = "remain"


def style(value=DEFAULT_STYLE):
    if type(value) is not str or value not in STYLES:
        raise LocalizedError("error.dualWaveform")
    return value


def time_mode(value=DEFAULT_TIME):
    if type(value) is not str or value not in TIMES:
        raise LocalizedError("error.dualWaveform")
    return value


def settings(style_value=DEFAULT_STYLE, time_value=DEFAULT_TIME):
    return {f"{MODULE_ID}.style": style(style_value), f"{MODULE_ID}.time": time_mode(time_value)}
