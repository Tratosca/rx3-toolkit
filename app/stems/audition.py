# SPDX-License-Identifier: MPL-2.0
"""Bounded excerpts from the PCM files the player will actually load."""
from __future__ import annotations

import array
import math
import struct
import sys

from app.localization import LocalizedError
from app.stems import safety, stem
from app.stems.rekordbox import export_stem


def pcm_gain(fmt, reserved):
    if fmt == 2 and reserved == b"\0" * 32:
        return 1.0
    if fmt == 3 and reserved[4:] == b"\0" * 28:
        gain = struct.unpack("<f", reserved[:4])[0]
        if math.isfinite(gain) and 1 <= gain <= 64:
            return gain
    raise ValueError("Invalid PCM gain")


def read_pcm(stream, count, gain=1.0):
    values = array.array("h", stream.read(count * 4))
    if sys.byteorder != "little": values.byteswap()
    # Keep the existing mixer domain, with float32 rounding matching the RX3.
    return values if gain == 1 else array.array("f", (v * gain for v in values))


def gain(path):
    with path.open("rb") as stream:
        fields = stem.HEADER.unpack(stream.read(64))
    return pcm_gain(fields[3], fields[6])


def header(path):
    safety.check_target(path)
    try:
        with path.open("rb") as source:
            magic, rate, channels, fmt, offset, frames, reserved = stem.HEADER.unpack(source.read(64))
        pcm_gain(fmt, reserved)
        if ((magic, rate, channels, offset) != (stem.MAGIC, 44100, 2, 64)
                or not 0 < frames <= 0x5000000 or path.stat().st_size != 64 + frames * 4):
            raise ValueError()
    except (OSError, ValueError, struct.error):
        raise LocalizedError("stems.auditionInvalid", name=path.name) from None
    return frames


def role_files(directory, base):
    from app.stems import package
    container = directory / (base + ".rx3stem")
    if container.is_file() and package.is_package(container):
        try:
            parsed = package.read(container)
            return parsed["members"][:-2], parsed["frames"], []
        except (ValueError, OSError, struct.error):
            raise LocalizedError("stems.auditionInvalid", name=container.name) from None
    files = []
    frames = None
    rejected = []
    for role in stem.ROLE_ORDER:
        path = directory / (base + stem.ROLE_SUFFIXES[role])
        if not path.exists():
            break
        try:
            length = header(path)
            if frames is not None and length != frames:
                raise LocalizedError("stems.auditionLength")
        except LocalizedError:
            if role == "vocals":
                raise
            rejected.append(role)
            break
        frames = length
        files.append(path)
    return files, frames, rejected
