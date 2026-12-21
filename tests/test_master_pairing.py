# SPDX-License-Identifier: MPL-2.0
"""Pair only the selected module, using a private, per-account token."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from app.runtime import live
from app.runtime.build import discover_patches, resolve_patches


class PairingTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for setting in (patch.dict("os.environ", RX3_TOOLKIT_HOME=str(self.root / "user")),
                        patch.object(live, "asset_dir", return_value=self.root)):
            setting.start()
            self.addCleanup(setting.stop)
        self.modules = discover_patches(firmware="1.20")
        self.master = resolve_patches(self.modules, ["audio-link", "now-playing"])

    def test_build_keeps_other_files_and_reuses_pairing(self):
        (self.root / "sender").write_bytes(b"fixture")
        other = {"logo": {"image": b"data"}}
        result = live.resources(self.master, other)
        token = result["audio-link"]["pair"]
        self.assertRegex(token, b"^[a-f0-9]{64}$")
        self.assertEqual(result["audio-link"]["sender"], b"fixture")
        self.assertEqual(result["logo"], other["logo"])
        self.assertNotIn("audio-link", other)
        self.assertEqual(token, live.pairing())
        live.pair_path().write_bytes(b"damaged")
        with self.assertRaisesRegex(ValueError, "pairing"):
            live.pairing()
        self.assertEqual(live.pair_path().read_bytes(), b"damaged")

    def test_no_pairing_without_sender_or_explicit_selection(self):
        state = resolve_patches(self.modules, ["now-playing"])
        self.assertEqual(live.resources(state, {}), {})
        with self.assertRaisesRegex(ValueError, "build_audio_link"):
            live.resources(self.master, {})
        with self.assertRaisesRegex(ValueError, "managed"):
            live.resources(self.master, {"audio-link": {"sender": b"other"}})
        self.assertFalse(live.pair_path().exists())
