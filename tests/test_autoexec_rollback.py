# SPDX-License-Identifier: MPL-2.0
"""The orchestrator's write, launch and rollback path, run against a fake rbp.

This is the part of mod/autoexec.sh that rewrites the player as root and puts
it back when something goes wrong. The tail of the script runs here as shipped,
with the player itself replaced: launching, liveness and readiness are scripted
by each test, and the guarded words land in a file the test can read back.

Each case runs under every shell found: the system sh, and BusyBox ash when
installed, which is the shell the deck runs.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_media_guard import AUTOEXEC, function

STOCK = b"\x01\x02\x03\x04"
PATCHED = b"\xaa\xbb\xcc\xdd"
OFFSET = 8

SHELLS = [["sh", "-s"]] + ([["busybox", "sh", "-s"]] if shutil.which("busybox") else [])


def tail() -> str:
    """Everything from the rollback helpers to the end, as shipped."""
    source = AUTOEXEC.read_text()
    start = source.index("\nappend_diagnostics()\n")
    return source[start:]


STUBS = r"""
say() { printf '%s\n' "$*"; }
event() { printf '%s\n' "$*" >> "$EVENTS"; }
launch_rbp() { NEW=$((NEW + 1)); event "launch $1 preload=${RBP_PRELOAD:-none}"; }
wait_for_rbp() { :; }
stop_rbp() { event "stop $1"; }
announce_media() { event announce; }
rbp_alive() {
    answer=$(head -1 "$ALIVE")
    tail -n +2 "$ALIVE" > "$ALIVE.next"; mv "$ALIVE.next" "$ALIVE"
    [ "${answer:-1}" = 1 ]
}
ready_file_matches_pid() { [ "$READY" = 1 ]; }
preload_without_runtime() { RBP_PRELOAD=stock-only; echo stock-only; }
commit_runtime_stage() { return 0; }
restore_runtime_stage() { return 0; }
discard_runtime_stage() { :; }
check_audio_device() { :; }
run_hooks() { return 0; }
"""


class RollbackTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def run_tail(self, shell, *, previous=STOCK, alive=(), ready=True, writable=True):
        root = Path(tempfile.mkdtemp(dir=self.root))
        rbp = root / "rbp"
        rbp.write_bytes(b"\0" * OFFSET + previous + b"\0" * 8)
        if not writable:
            rbp.chmod(0o444)
        tmp = root / "tmp"
        tmp.mkdir()
        for prefix, word in (("stock", STOCK), ("patched", PATCHED), ("previous", previous)):
            (tmp / f"{prefix}1").write_bytes(word)
        (root / "lock").mkdir()
        (root / "alive").write_text("".join(f"{int(a)}\n" for a in alive))
        events = root / "events"
        events.touch()
        script = (
            f'TMP="{tmp}"\nLOCK="{root / "lock"}"\nPATCH_STATE="{root / "state"}"\n'
            f'RBP="{rbp}"\nLOG="{root / "log"}"\nEVENTS="{events}"\nALIVE="{root / "alive"}"\n'
            f'READY={int(ready)}\nPATCH_COUNT=1\nPATCH_TABLE="{OFFSET} x y guarded"\n'
            'LOGGING=0\nNEW=100\nPREVIOUS_PRELOAD=/root/pdj/librx3_core.so\n'
            'RBP_PRELOAD=$PREVIOUS_PRELOAD\nRBP_OUTPUT=out\nRBP_RESTORE_OUTPUT=restore\n'
            'RBP_READY_FILES=ready\nRBP_DIAGNOSTIC_FILES=""\n'
            + STUBS + function("read_word") + function("write_words") + function("verify_words")
            + tail()
        )
        result = subprocess.run(shell, input=script, text=True, capture_output=True, check=False)
        rbp.chmod(0o644)
        state = root / "state"
        return {
            "code": result.returncode,
            "output": result.stdout + result.stderr,
            "word": rbp.read_bytes()[OFFSET:OFFSET + 4],
            "state": state.read_text().strip() if state.exists() else None,
            "events": events.read_text().splitlines(),
            "halted": (root / "lock" / "recovery-needed").exists(),
        }

    def each_shell(self, **case):
        for shell in SHELLS:
            with self.subTest(shell=shell[0]):
                yield self.run_tail(shell, **case)

    def test_a_player_that_starts_keeps_the_patched_words(self):
        for run in self.each_shell(alive=(1, 1)):
            self.assertEqual(run["code"], 0, run["output"])
            self.assertEqual(run["word"], PATCHED)
            self.assertEqual(run["state"], "patched")
            self.assertEqual(run["events"], ["launch out preload=/root/pdj/librx3_core.so", "announce"])

    def test_a_player_that_dies_at_launch_goes_back_to_stock_and_sees_the_drive(self):
        for run in self.each_shell(alive=(0,)):
            self.assertEqual(run["code"], 1, run["output"])
            self.assertIn("stock rbp restarted", run["output"])
            self.assertEqual(run["word"], STOCK)
            self.assertEqual(run["state"], "stock")
            self.assertEqual(run["events"][-2:], ["launch restore preload=stock-only", "announce"])

    def test_a_reinsertion_that_dies_does_not_relaunch_the_same_patched_player(self):
        # On a reinsertion the previous words are the patched ones: restoring
        # them would relaunch exactly what just died.
        for run in self.each_shell(previous=PATCHED, alive=(0,)):
            self.assertEqual(run["word"], STOCK)
            self.assertEqual(run["state"], "stock")

    def test_a_player_that_dies_after_readiness_goes_back_to_stock(self):
        for run in self.each_shell(alive=(1, 0)):
            self.assertEqual(run["code"], 1, run["output"])
            self.assertEqual(run["word"], STOCK)
            self.assertEqual(run["state"], "stock")
            self.assertEqual(run["events"][-1], "announce")

    def test_a_player_without_readiness_gets_the_previous_words_back(self):
        for run in self.each_shell(alive=(1,), ready=False):
            self.assertEqual(run["code"], 1, run["output"])
            self.assertIn("previous rbp restarted", run["output"])
            self.assertEqual(run["word"], STOCK)
            self.assertIn("stop 101", run["events"])
            # Announced after the first launch and again after the relaunch.
            self.assertEqual(run["events"].count("announce"), 2)

    @unittest.skipIf(hasattr(os, "geteuid") and os.geteuid() == 0, "root writes anywhere")
    def test_a_write_that_does_not_land_relaunches_the_untouched_player(self):
        for run in self.each_shell(writable=False):
            self.assertEqual(run["code"], 1, run["output"])
            self.assertIn("FAILED: 1 patch word write(s)", run["output"])
            self.assertEqual(run["word"], STOCK)
            self.assertFalse(run["halted"])
            self.assertEqual(run["events"], ["launch restore preload=/root/pdj/librx3_core.so", "announce"])


if __name__ == "__main__":
    unittest.main()
