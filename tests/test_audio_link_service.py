# SPDX-License-Identifier: MPL-2.0
"""Toolkit receiver ownership, output selection and live status without a player."""
import io
import os
import socket
import struct
import sys
import threading
import unittest
from unittest.mock import Mock, patch

from app.services.audio_link import AudioLink
from scripts import rx3_audio as rx


class DesktopAudioTests(unittest.TestCase):
    def setUp(self):
        def replace(target, name, **kwargs):
            item = patch.object(target, name, **kwargs)
            self.addCleanup(item.stop)
            return item.start()

        replace(sys, "platform", new="win32")
        replace(rx, "asset_dir").return_value.__truediv__.return_value.is_file.return_value = True
        self.external = replace(rx, "external_receiver", return_value=False)
        self.link = AudioLink()
        self.addCleanup(self.link.stop)

    def test_select_unambiguous_virtual_cable_only(self):
        renamed = "QLC (VB-Audio Virtual Cable)"
        for devices, selected in ((["Speakers"], ""), (["Speakers", renamed], renamed),
                                  (["CABLE Input (VB-Audio Virtual Cable)"[:31]], "CABLE Input (VB-Audio Virtual Cable)"[:31]),
                                  ([rx.CABLE, renamed], rx.CABLE),
                                  ([rx.CABLE, rx.CABLE], "")):
            with self.subTest(devices=devices), patch.object(rx, "outputs", return_value=devices):
                result = self.link.devices()
                self.assertEqual(result["selected"], selected)
                self.assertEqual(result["devices"], [n for n in devices if devices.count(n) == 1])
        self.assertEqual(self.link.start("")["state"], "error")

    def test_external_receiver_never_interrupted(self):
        self.external.return_value = True
        with patch.object(rx, "run") as run:
            self.assertEqual(self.link.status()["state"], "external")
            self.assertEqual(self.link.start("Example")["state"], "external")
            self.link.stop()
            self.assertEqual(self.link.status()["state"], "external")
            run.assert_not_called()
        self.external.return_value = False
        self.assertEqual(self.link.status()["state"], "idle")

    def test_worker_updates_and_socket_shutdown(self):
        ready, done = threading.Event(), threading.Event()
        sock = Mock()

        def run(*args, **kw):
            kw["on_socket"](sock)
            kw["update"](state="streaming", peer="169.254.2.3", rate=44100,
                         queueMs=21, gaps=1, resets=0)
            ready.set()
            kw["stop"].wait(2)
            kw["update"](state="waiting")  # late messages must not undo Stop
            done.set()

        with patch.object(rx, "run", side_effect=run) as worker:
            self.assertEqual(self.link.start("Headset")["state"], "waiting")
            self.assertTrue(ready.wait(1))
            status = self.link.start("Another")
            self.assertEqual((status["state"], status["device"], status["queueMs"]),
                             ("streaming", "Headset", 21))
            worker.assert_called_once()
            self.link.stop()
            self.assertTrue(done.wait(1))
            sock.shutdown.assert_called_once_with(socket.SHUT_RDWR)
            self.assertEqual(self.link.status()["state"], "idle")

    def test_quick_restart_queues_one_replacement(self):
        first, release, second = threading.Event(), threading.Event(), threading.Event()

        def run(*args, **kw):
            if kw["device"] == "A":
                first.set()
                release.wait(2)
            else:
                second.set()
                kw["stop"].wait(2)

        with patch.object(rx, "run", side_effect=run) as worker:
            self.link.start("A")
            self.assertTrue(first.wait(1))
            self.link.stop()
            self.link.start("B")
            release.set()
            self.assertTrue(second.wait(1))
            self.assertEqual(worker.call_count, 2)
            self.assertEqual(self.link.status()["device"], "B")
            self.link.stop()

    def test_stream_counters_come_from_active_sink(self):
        sock, update = Mock(), Mock()
        data = b"RX3PCM01" + struct.pack("<I", 48000)
        data += struct.pack("<II", 0, 256) + bytes(1024)
        data += struct.pack("<II", 2, 256) + bytes(1024)
        sock.makefile.return_value = io.BytesIO(data)
        with patch.object(rx, "Cable") as cable, patch.object(rx.time, "monotonic",
                                                              side_effect=[0, 0, 1, 2]):
            sink = cable.return_value.__enter__.return_value
            sink.queued.value = 1200
            sink.resets = 3
            rx.receive(sock, b"aa" * 32, False, device="Headset", update=update)
            cable.assert_called_once_with(48000, "Headset")
            update.assert_called_with(state="streaming", rate=48000, queueMs=25, gaps=1, resets=3)


class OwnershipTests(unittest.TestCase):
    def test_unavailable_outside_windows(self):
        with patch.object(sys, "platform", "linux"), patch.object(rx, "outputs") as outputs:
            receiver = AudioLink()
            self.assertFalse(receiver.devices()["available"])
            self.assertEqual(receiver.status()["state"], "idle")
            self.assertEqual(receiver.start("Speakers")["state"], "error")
            outputs.assert_not_called()

    @unittest.skipUnless(sys.platform == "win32", "Uses a dedicated Windows test mutex")
    def test_mutex_blocks_second_receiver_then_releases(self):
        with patch.object(rx, "MUTEX", rx.MUTEX + ".test." + str(os.getpid())), \
             patch.object(rx, "legacy_connection", return_value=False):
            self.assertFalse(rx.external_receiver())
            with rx.receiver_slot():
                self.assertTrue(rx.external_receiver())
                with self.assertRaises(rx.ExternalReceiver), rx.receiver_slot():
                    self.fail("duplicate receiver")
            self.assertFalse(rx.external_receiver())
