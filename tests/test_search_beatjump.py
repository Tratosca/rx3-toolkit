# SPDX-License-Identifier: MPL-2.0
"""Physical SEARCH controls, driven by host doubles for the player."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from app.runtime.build import _utility_rows, discover_patches, resolve_patches


class SearchBeatJumpTests(unittest.TestCase):
    def test_selectable_on_both_firmwares_without_changing_defaults(self):
        for firmware in ("1.19", "1.20"):
            selected = resolve_patches(discover_patches(firmware=firmware), ["search-beatjump"])
            core, search = selected
            self.assertFalse(search.default)
            self.assertIn("search-beatjump/rx3_search_beatjump_module.c", core.arm_hook.sources)
            self.assertEqual(_utility_rows(selected), [(search, "SEARCH ONE-BAR BEAT JUMP")])

    def test_button_dispatch_and_partial_installation(self):
        compiler = shutil.which("gcc") or shutil.which("cc") or shutil.which("clang")
        if not compiler:
            self.skipTest("a host C compiler is required")
        with tempfile.TemporaryDirectory() as work:
            exe = Path(work) / "search.exe"
            subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror",
                            Path(__file__).with_suffix(".c"), "-o", exe], check=True)
            subprocess.run([exe], check=True, timeout=5)
