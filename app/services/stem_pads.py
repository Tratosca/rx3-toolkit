# SPDX-License-Identifier: MPL-2.0
"""The STEM PADS layout the app writes for the deck's Utility row."""
from app.localization import LocalizedError
from app.runtime.build import module_setting
PADS = module_setting("stems", "pads")
LAYOUTS = tuple(word for word, _ in PADS.choices)
DEFAULT_LAYOUT = PADS.default

def layout(value=DEFAULT_LAYOUT):
    if type(value) is not str or value not in LAYOUTS:
        raise LocalizedError("error.stemPads")
    return value

def settings(value=DEFAULT_LAYOUT):
    return {"stems.pads": layout(value)}
