# SPDX-License-Identifier: MPL-2.0
"""An export killed part way must not block every export after it."""

import os
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

from app.stems import overcue


class ExportLockTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.lock = Path(directory.name) / ".rx3-export.lock"

    def test_a_lock_left_by_a_process_that_has_gone_is_taken_over(self):
        gone = subprocess.Popen([sys.executable, "-c", "pass"])
        gone.wait()
        self.lock.write_text(str(gone.pid))
        overcue._take_lock(self.lock)
        self.assertEqual(self.lock.read_text(), str(os.getpid()))

    def test_a_lock_held_by_a_running_process_is_respected(self):
        self.lock.write_text(str(os.getpid()))
        with self.assertRaises(FileExistsError):
            overcue._take_lock(self.lock)

    def test_an_unnamed_lock_is_respected_until_it_is_a_minute_old(self):
        self.lock.write_text("")
        with self.assertRaises(FileExistsError):
            overcue._take_lock(self.lock)
        old = time.time() - 120
        os.utime(self.lock, (old, old))
        overcue._take_lock(self.lock)
        self.assertEqual(self.lock.read_text(), str(os.getpid()))


if __name__ == "__main__":
    unittest.main()
