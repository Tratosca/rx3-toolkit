# SPDX-License-Identifier: MPL-2.0
"""The after-launch check must read the core's log where the core wrote it.

The logging module moves that log from /tmp onto the drive. Reading the old
path then reported a working core as inactive and the hook itself as failed.
"""

import subprocess
import tempfile
import unittest
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1] / "mod" / "modules" / "core" / "module.sh"

STUBS = (
    "module_begin() { :; }\n"
    "register_pid_ready_file() { :; }\n"
    "register_diagnostic_file() { :; }\n"
    "register_runtime_preload() { :; }\n"
    "register_patch() { :; }\n"
    "register_prepare_hook() { :; }\n"
    "register_after_launch_hook() { :; }\n"
    "start_session_watcher() { :; }\n"
    "ready_file_matches_pid() { :; }\n"
    'say() { printf "%s\\n" "$*"; }\n'
)


class CoreAfterLaunchTests(unittest.TestCase):
    def run_hook(self, log_file):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            core_log = root / "rx3-stems.log"
            target = root / log_file if log_file else core_log
            target.write_text("RX3 performance hook active\n", encoding="utf-8")
            session = root / "session.txt"
            export = f"export RX3_LOG_FILE='{target}'\n" if log_file else ""
            result = subprocess.run(
                ["sh", "-c", STUBS + f". '{MODULE}'\n"
                 f"CORE_LOG='{core_log}'\nLOG='{session}'\n"
                 "CORE_INSTALLED=1\nNEW=2\nPID=1\n" + export +
                 "core_after_launch; echo status=$?\n"],
                capture_output=True, text=True, check=True,
            )
            copied = session.read_text(encoding="utf-8") if session.exists() else ""
            return result.stdout, copied

    def test_a_log_moved_to_the_drive_is_read_there(self):
        output, copied = self.run_hook("mod.txt")
        self.assertIn("OK: performance core active", output)
        self.assertIn("status=0", output)
        # Already on the drive: copying it into the session log would double it.
        self.assertEqual(copied, "")

    def test_a_log_left_in_ram_is_read_and_copied(self):
        output, copied = self.run_hook(None)
        self.assertIn("OK: performance core active", output)
        self.assertIn("status=0", output)
        self.assertIn("RX3 performance hook active", copied)


if __name__ == "__main__":
    unittest.main()
