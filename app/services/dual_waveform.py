# SPDX-License-Identifier: MPL-2.0
"""Dual Waveform settings: inert, strictly validated words, never executed."""
from app.localization import LocalizedError

MODULE_ID = "dual-waveform"
STYLES = ("3000x", "classic")
TIMES = ("remain", "elapsed")
DEFAULT_STYLE = "3000x"
DEFAULT_TIME = "remain"


def style(value=DEFAULT_STYLE):
    if type(value) is not str or value not in STYLES:
        raise LocalizedError("error.dualWaveform")
    return value


def time_mode(value=DEFAULT_TIME):
    if type(value) is not str or value not in TIMES:
        raise LocalizedError("error.dualWaveform")
    return value


def files(style_value=DEFAULT_STYLE, time_value=DEFAULT_TIME):
    line = f"{style(style_value)} {time_mode(time_value)}\n"
    return {"settings.txt": line.encode("ascii")}
