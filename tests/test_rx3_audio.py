# SPDX-License-Identifier: MPL-2.0
"""USB master receiver checks. No external traffic or actual audio device writes."""
from concurrent.futures import ThreadPoolExecutor
from contextlib import redirect_stdout
import io
import socket
import struct
import unittest
from unittest.mock import Mock, patch

from scripts import rx3_audio as audio


TOKEN = b"cd" * 32
GREETING = b"RX3PCM01" + struct.pack("<I", 44100)


class ReceiverTests(unittest.TestCase):
    def test_loopback(self):
        def sender():
            with listener.accept()[0] as peer:
                peer.settimeout(3)
                with peer.makefile("rb") as stream:
                    self.assertEqual(stream.read(72), b"RX3PLAY1" + TOKEN)
                peer.sendall(GREETING[:5])
                peer.sendall(GREETING[5:] + struct.pack("<II", 0xffffffff, 1) + b"ab")
                peer.sendall(b"cd" + struct.pack("<II", 0, 1024) + bytes(4096))

        with socket.socket() as listener, ThreadPoolExecutor(1) as pool:
            listener.bind(("127.0.0.1", 0))
            listener.listen()
            listener.settimeout(3)
            future = pool.submit(sender)
            output = io.StringIO()
            with (patch.object(audio, "PORT", listener.getsockname()[1]),
                  patch.object(audio, "local_ip", return_value="127.0.0.1"),
                  patch.object(audio, "peer", return_value="127.0.0.1"),
                  patch.object(audio, "receiver_slot"),
                  patch.object(audio, "pair_path") as path, patch.object(audio, "Cable") as cable,
                  redirect_stdout(output)):
                path.return_value.read_bytes.return_value = TOKEN
                audio.run(None, True, True)
                self.assertIn("1025 stereo", output.getvalue())
                cable.assert_not_called()
            future.result()

    def test_forwards_unmodified_interleaved_pcm(self):
        pcm = struct.pack("<hhhh", -32768, 32767, 1, -2)
        sock = Mock()
        sock.makefile.return_value = io.BytesIO(GREETING + struct.pack("<II", 5, 2) + pcm)
        with (patch.object(audio, "Cable") as cable, redirect_stdout(io.StringIO()),
              patch.object(audio.time, "monotonic", return_value=0)):
            self.assertEqual(audio.receive(sock, TOKEN, False), 2)
            cable.assert_called_once_with(44100, audio.CABLE)
            cable.return_value.__enter__.return_value.write.assert_called_once_with(pcm)

    def test_skip_only_startup_backlog(self):
        sock = Mock()
        packets = [struct.pack("<II", i, 441) + bytes([i]) * (441 * 4) for i in range(5)]
        sock.makefile.return_value = io.BytesIO(GREETING + b"".join(packets))
        with (patch.object(audio, "Cable") as cable, redirect_stdout(io.StringIO()),
              patch.object(audio.time, "monotonic", side_effect=[0] + [0.031] * 8)):
            self.assertEqual(audio.receive(sock, TOKEN, False), 5 * 441)
            calls = cable.return_value.__enter__.return_value.write.call_args_list
            self.assertEqual([entry.args[0] for entry in calls], [p[8:] for p in packets[3:]])

    def test_reject_malformed_or_truncated_frames(self):
        for data in (b"", b"badmagic" + bytes(4), b"RX3PCM01" + bytes(4),
                     GREETING, GREETING + bytes(7), GREETING + bytes(8),
                     GREETING + struct.pack("<II", 0, 1025),
                     GREETING + struct.pack("<II", 0, 1) + b"abc"):
            sock = Mock()
            sock.makefile.return_value = io.BytesIO(data)
            with self.subTest(data=data), self.assertRaises(OSError), redirect_stdout(io.StringIO()):
                audio.receive(sock, TOKEN, True)

    def test_adapter_only_and_directed_discovery(self):
        with patch.object(audio.socket, "socket") as factory:
            udp = factory.return_value.__enter__.return_value
            local = "169.254.100.15"
            udp.recvfrom.return_value = b"RX3HERE1", ("169.254.2.3", 50132)
            self.assertEqual(audio.peer(local, None), "169.254.2.3")
            udp.bind.assert_called_once_with((local, 0))
            udp.sendto.assert_called_once_with(b"RX3FIND1", ("169.254.255.255", 50132))
            for remote in (local, "169.254.255.255", "127.0.0.1", "192.168.10.32"):
                udp.recvfrom.return_value = b"RX3HERE1", (remote, 50132)
                with self.assertRaises(ValueError):
                    audio.peer(local, None)
            for msg, port in ((b"unexpected", 50132), (b"RX3HERE1", 50003)):
                udp.recvfrom.return_value = msg, ("169.254.2.3", port)
                with self.assertRaises(OSError):
                    audio.peer(local, None)
            udp.recvfrom.side_effect = TimeoutError()
            with self.assertRaises(TimeoutError):
                audio.peer(local, None)

    def test_never_fall_back_to_default_or_ambiguous_endpoint(self):
        for names in (["speakers"], [audio.CABLE, audio.CABLE]):
            with patch.object(audio, "outputs", return_value=names), self.assertRaises(OSError):
                audio.cable_index()

    def test_wasapi_queue_reset_and_error(self):
        api = Mock()
        api.cable_open.return_value = 0
        api.cable_write.side_effect = [0, 1, -1]
        with patch.object(audio.c, "CDLL", return_value=api), patch.object(audio, "cable_index", return_value=3):
            with audio.Cable(48000) as sink:
                api.cable_open.assert_called_once_with(3, 48000, audio.CABLE)
                sink.write(bytes(480 * 4))
                self.assertEqual(api.cable_write.call_args.args[1], 480)
                self.assertEqual(sink.resets, 0)
                sink.write(bytes(480 * 4))
                self.assertEqual(sink.resets, 1)
                with self.assertRaises(OSError):
                    sink.write(bytes(480 * 4))
            api.cable_close.assert_called_once()

    def test_reconnect_after_failed_discovery(self):
        with (patch.object(audio, "local_ip", return_value="169.254.3.2"),
              patch.object(audio, "peer", side_effect=[TimeoutError(), "169.254.1.1"]),
              patch.object(audio, "pair_path") as path, patch.object(audio, "receiver_slot"),
              patch.object(audio.socket, "create_connection") as connect, redirect_stdout(io.StringIO()),
              patch.object(audio, "receive", side_effect=KeyboardInterrupt), self.assertRaises(KeyboardInterrupt)):
            path.return_value.read_bytes.return_value = TOKEN
            stop = Mock()
            stop.is_set.return_value = False
            audio.run(None, True, False, stop=stop)
        connect.assert_called_once_with(("169.254.1.1", 50132), timeout=3, source_address=("169.254.3.2", 0))
