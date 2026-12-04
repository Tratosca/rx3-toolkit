# SPDX-License-Identifier: MPL-2.0
"""Screen tests written for Node that no other test_*.py runs."""

import pathlib
import shutil
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPTS = (
    "samples_drafts.cjs",
    "stems_audio.cjs",
    "stems_migration_progress.cjs",
    "stems_wave_worker.cjs",
)


@unittest.skipUnless(shutil.which("node"), "Node runs the UI event tests")
class NodeScreenTests(unittest.TestCase):
    def test_each_script_passes(self):
        for script in SCRIPTS:
            with self.subTest(script=script):
                result = subprocess.run(["node", f"tests/{script}"], cwd=ROOT,
                                        capture_output=True, text=True, timeout=60)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_every_node_script_has_a_runner(self):
        # A script nobody runs passes forever; this keeps the list honest.
        runners = "".join(path.read_text(encoding="utf-8")
                          for path in (ROOT / "tests").glob("test_*.py"))
        unrun = [path.name for path in (ROOT / "tests").glob("*.cjs")
                 if path.name not in runners]
        self.assertEqual(unrun, [])


if __name__ == "__main__":
    unittest.main()
