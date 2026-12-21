# SPDX-License-Identifier: MPL-2.0
"""One desktop receiver, separate from the Toolkit's USB build job."""
import socket
import sys
import threading

from scripts import rx3_audio as rx


def _snapshot(state="idle", device="", message=""):
    return dict(state=state, device=device, message=message, rate=0, queueMs=0,
                gaps=0, resets=0, peer="")


class AudioLink:
    def __init__(self):
        self._lock = threading.Lock()
        self._thread = None
        self._restart = None
        self._stop = threading.Event()
        self._socket = None
        self._current = _snapshot()

    def devices(self):
        if sys.platform != "win32" or not (rx.asset_dir() / "wasapi.dll").is_file():
            return dict(available=False, devices=[], selected="")
        names = rx.outputs()
        # WinMM shortens names to 31 characters. An ambiguous output cannot
        # be rechecked by name when a cable disconnects or devices reorder.
        devices = [d for d in names if d and names.count(d) == 1]
        with self._lock:
            chosen = self._current["device"]
        return dict(available=True, devices=devices,
                    selected=chosen if chosen in devices else rx.preferred(devices))

    def status(self):
        with self._lock:
            if self._thread is None and self._current["state"] == "idle":
                return self._idle_status()
            return self._current.copy()

    @staticmethod
    def _idle_status():
        try:
            return _snapshot("external" if rx.external_receiver() else "idle")
        except OSError as exc:
            return _snapshot("error", message=str(exc))

    def start(self, device):
        with self._lock:
            if self._thread is not None and not self._stop.is_set():
                return self._current.copy()
            if sys.platform != "win32" or not (rx.asset_dir() / "wasapi.dll").is_file():
                return _snapshot("error", message="Master TCP requires the Windows audio helper.")
            if not isinstance(device, str) or not device:
                return _snapshot("error", message="Select a playback device.")
            if self._thread is not None:
                # The previous worker is still closing or finishing discovery.
                self._restart = device
                self._current = _snapshot("waiting", device)
            else:
                state = self._idle_status()
                if state["state"] != "idle":
                    self._current = _snapshot()
                    return state
                self._start_locked(device)
            return self._current.copy()

    def _start_locked(self, device):
        self._current = _snapshot("waiting", device)
        self._stop.clear()
        worker = threading.Thread(target=self._listen, args=(device,), name="Master TCP", daemon=True)
        worker.start()
        self._thread = worker

    def stop(self):
        with self._lock:
            self._stop.set()
            self._restart = None
            sock = self._socket
            self._current = _snapshot()
        if sock is not None:
            # Wake a blocked read without waiting on the UI. The receiver
            # thread owns socket close, WASAPI cleanup and mutex release.
            try:
                sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
        return _snapshot()

    def _bind(self, sock):
        with self._lock:
            self._socket = sock

    def _update(self, **fields):
        with self._lock:
            if not self._stop.is_set():
                self._current.update(fields)

    def _listen(self, device):
        result = _snapshot()
        try:
            rx.run(None, False, False, device=device, stop=self._stop,
                   update=self._update, on_socket=self._bind)
        except rx.ExternalReceiver:
            # status() checks again so the external state clears as soon as
            # the other process exits.
            pass
        except Exception as exc:
            result = _snapshot("error", device, str(exc) or type(exc).__name__)
        finally:
            with self._lock:
                self._thread = None
                self._socket = None
                self._current = _snapshot() if self._stop.is_set() else result
                if self._restart is not None:
                    device, self._restart = self._restart, None
                    self._start_locked(device)
