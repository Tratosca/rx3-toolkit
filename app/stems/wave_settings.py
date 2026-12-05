# SPDX-License-Identifier: MPL-2.0
"""Waveform formats a stem package may carry, and which of them this reads."""

FORMATS = {'blue': b'PWV3', 'rgb': b'PWV5', '3band': b'PWV7'}


def supports(info, format=None):
    return bool(info and (info['version'] == 3 or
                         format is not None and info['version'] == 4 and info['format'] == FORMATS[format]))
