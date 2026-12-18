# SPDX-License-Identifier: MPL-2.0
"""Every module switched on at once must fit the guarded-word workspace.

autoexec.sh keeps each guarded word as three 4-byte files (stock, patched,
previous). On a RAM filesystem each of those files takes a whole page, so the
space they need grows with the number of registered words, not their size.
Free space below was read off an RX3 on firmware 1.19 (`df` in session.txt):
`/tmp` is a 512 KB tmpfs with 452 KB free; `/dev/shm` has about 508 MB free.
"""

import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = 4096
FILES_PER_WORD = 3
# Free kilobytes measured on the device, per mount point.
MEASURED_FREE = {"/tmp": 452 * 1024, "/dev/shm": 508_512 * 1024}


def workspace() -> str:
    text = (ROOT / "mod/autoexec.sh").read_text(encoding="utf-8")
    return re.search(r"^TMP=(\S+)$", text, re.MULTILINE).group(1)


def registered_words() -> int:
    return sum(
        1
        for module in (ROOT / "mod/modules").glob("*/module.sh")
        for line in module.read_text(encoding="utf-8").splitlines()
        if line.startswith("register_patch ")
    )


class GuardedWordRoomTests(unittest.TestCase):
    def test_every_guarded_word_fits_the_workspace(self):
        path = workspace()
        mount = max((m for m in MEASURED_FREE if path.startswith(m + "/")), key=len, default=None)
        self.assertIsNotNone(mount, f"{path} is on no filesystem measured on the device")
        needed = registered_words() * FILES_PER_WORD * PAGE
        self.assertLessEqual(
            needed, MEASURED_FREE[mount] // 2,
            f"{registered_words()} words need {needed // 1024} KB in {mount}, "
            f"which has {MEASURED_FREE[mount] // 1024} KB free",
        )


if __name__ == "__main__":
    unittest.main()
