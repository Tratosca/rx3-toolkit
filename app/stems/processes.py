# SPDX-License-Identifier: MPL-2.0
"""Own child processes for one cancellable preparation or installation."""
import contextlib
import contextvars
import os
import signal
import subprocess
import sys
import threading


class Cancelled(Exception):
    pass


_current = contextvars.ContextVar("stems_processes", default=None)


def stop(process):
    """Stop the owned process group, including FFmpeg started by a separator."""
    if os.name == "nt":
        if process.poll() is None:
            subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                           capture_output=True, timeout=10)
            if process.poll() is None:
                process.kill()
    else:
        try:
            os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(timeout=0.5)
            except subprocess.TimeoutExpired:
                pass
            # A child can outlive the group leader.
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait(timeout=10)


class Control:
    def __init__(self):
        self._lock = threading.Lock()
        self._cancelled = threading.Event()
        self._children = set()

    def checkpoint(self):
        if self._cancelled.is_set():
            raise Cancelled()

    def start(self, command, **kwargs):
        with self._lock:
            self.checkpoint()
            process = _spawn(command, **kwargs)
            self._children.add(process)
        return process

    def cancel(self):
        with self._lock:
            self._cancelled.set()
            children = tuple(self._children)
        for process in children:
            if process.poll() is None:
                stop(process)

    @contextlib.contextmanager
    def bind(self):
        token = _current.set(self)
        try:
            yield self
        finally:
            try:
                for process in tuple(self._children):
                    if process.poll() is None:
                        stop(process)
            finally:
                _current.reset(token)


_DLL_SEARCH = threading.Lock()


@contextlib.contextmanager
def _system_dll_search():
    """Give a child the system DLL search path instead of the app bundle's.

    The packaged Windows app searches its bundle for DLLs first (PyInstaller's
    SetDllDirectory), and children inherit that: the separation engine's Python
    then loaded the bundle's _ctypes and failed (#64). The bundle's path is put
    back once the child exists, for the app's own later loads.
    """
    bundle = getattr(sys, "_MEIPASS", None)
    if os.name != "nt" or not bundle:
        yield
        return
    import ctypes
    kernel32 = ctypes.windll.kernel32
    with _DLL_SEARCH:
        kernel32.SetDllDirectoryW(None)
        try:
            yield
        finally:
            kernel32.SetDllDirectoryW(bundle)


def _spawn(command, **kwargs):
    if os.name != "nt":
        kwargs["start_new_session"] = True
    with _system_dll_search():
        return subprocess.Popen(command, **kwargs)


def start(command, **kwargs):
    control = _current.get()
    return control.start(command, **kwargs) if control else _spawn(command, **kwargs)


def checkpoint():
    control = _current.get()
    if control:
        control.checkpoint()


def run(command, **kwargs):
    if kwargs.pop("capture_output", False):
        kwargs.update(stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    timeout = kwargs.pop("timeout", None)
    check = kwargs.pop("check", False)
    with start(command, **kwargs) as process:
        try:
            stdout, stderr = process.communicate(timeout=timeout)
        except BaseException:
            stop(process)
            raise
    checkpoint()
    if check and process.returncode:
        raise subprocess.CalledProcessError(process.returncode, command, stdout, stderr)
    return subprocess.CompletedProcess(command, process.returncode, stdout, stderr)
