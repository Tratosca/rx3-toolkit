# SPDX-License-Identifier: MPL-2.0
"""Master TCP build resources. Only the USB image carries the user's pairing."""
import os
from pathlib import Path
import re
import secrets
import sys
import tempfile

from app.firmware import key_source


AUDIO = "audio-link"


def asset_dir() -> Path:
    if hasattr(sys, "_MEIPASS"):
        return Path(sys._MEIPASS) / "resources/live"
    return Path(__file__).resolve().parents[2] / "build/live"


def pair_path() -> Path:
    return key_source.directory() / AUDIO / "pair"


def pairing() -> bytes:
    path = pair_path()
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        # A concurrent build must either win or reuse the same complete token.
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
            f.write(secrets.token_hex(32).encode("ascii"))
        try:
            if os.name == "nt":
                os.rename(f.name, path)
            else:
                os.link(f.name, path)
        except FileExistsError:
            pass
        finally:
            Path(f.name).unlink(missing_ok=True)
    data = path.read_bytes()
    if not re.fullmatch(b"[a-f0-9]{64}", data):
        raise ValueError("Invalid Master TCP pairing file. Restore it before building.")
    return data


def resources(selected, supplied):
    if not any(patch.patch_id == AUDIO for patch in selected):
        return supplied
    if supplied.get(AUDIO):
        raise ValueError("Master TCP files are managed by the Toolkit.")
    sender = asset_dir() / "sender"
    if not sender.is_file():
        raise ValueError("Build Master TCP first with python -m scripts.build_audio_link.")
    return {**supplied, AUDIO: {"sender": sender.read_bytes(), "pair": pairing()}}
