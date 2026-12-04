# SPDX-License-Identifier: MPL-2.0
"""The word checks must not read a full /tmp as success.

/tmp on the deck is half a megabyte. When a file there cannot be written, a
count taken from that file reads zero, and zero failures let the core load on
a binary whose words were never written.
"""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_media_guard import function

HELPERS = function("read_word") + function("words_complete") + function("verify_words")


def run(body, tmp, rbp):
    return subprocess.run(
        ["sh", "-s"], text=True, capture_output=True, check=False,
        input=f'TMP="{tmp}"\nRBP="{rbp}"\nPATCH_COUNT=1\n'
              'PATCH_TABLE="4 x y label"\n' + HELPERS + body,
    )


class PatchWordTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.tmp = self.root / "tmp"
        self.tmp.mkdir()
        self.rbp = self.root / "rbp"
        self.rbp.write_bytes(b"\0\0\0\0AAAA\0\0\0\0")

    @unittest.skipIf(hasattr(os, "geteuid") and os.geteuid() == 0, "root writes anywhere")
    def test_a_mismatch_counts_even_when_tmp_is_read_only(self):
        (self.tmp / "patched1").write_bytes(b"BBBB")
        self.tmp.chmod(0o500)
        self.addCleanup(self.tmp.chmod, 0o700)
        result = run('verify_words patched\n', self.tmp, self.rbp)
        self.assertEqual(result.stdout.strip(), "1", result.stderr)

    def test_a_matching_word_counts_zero(self):
        (self.tmp / "patched1").write_bytes(b"AAAA")
        result = run('verify_words patched\n', self.tmp, self.rbp)
        self.assertEqual(result.stdout.strip(), "0", result.stderr)

    def test_a_short_word_file_is_refused(self):
        (self.tmp / "stock1").write_bytes(b"")
        result = run('words_complete stock && echo complete || echo short\n', self.tmp, self.rbp)
        self.assertEqual(result.stdout.strip(), "short", result.stderr)
        (self.tmp / "stock1").write_bytes(b"AAAA")
        result = run('words_complete stock && echo complete || echo short\n', self.tmp, self.rbp)
        self.assertEqual(result.stdout.strip(), "complete", result.stderr)


if __name__ == "__main__":
    unittest.main()
