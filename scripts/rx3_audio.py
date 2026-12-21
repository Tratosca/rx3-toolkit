# SPDX-License-Identifier: MPL-2.0
"""Receive a stereo RX3 master on the dedicated USB network and play it on Windows."""
import argparse
from contextlib import contextmanager, nullcontext
import ctypes as c
from ipaddress import IPv4Address
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import threading
import time

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from app.runtime.live import asset_dir, pair_path

PORT = 50132
MUTEX = r"Local\RX3Toolkit.MasterTCP.50132"
# WinMM exposes a maximum of 31 display characters in WAVEOUTCAPS.
CABLE = "VirtualAUDIO (VB-Audio Virtual Cable)"[:31]
ADAPTER_QUERY = r"""
foreach ($nic in [System.Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
    if ($nic.Description -match '^AlphaTheta Network Adapter( #\d+)?$') {
        foreach ($ip in $nic.GetIPProperties().UnicastAddresses) {
            if ($ip.Address.AddressFamily -eq 'InterNetwork') { $ip.Address.ToString() }
        }
    }
}
"""


def local_ip():
    shell = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
    result = subprocess.check_output([shell, "-NoProfile", "-NonInteractive", "-Command", ADAPTER_QUERY],
                                     timeout=6, text=True,
                                     creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    addresses = [ip for ip in result.splitlines() if IPv4Address(ip).is_link_local]
    if len(addresses) != 1:
        raise OSError("Connect the rear USB port to this PC and wait for an AlphaTheta USB address.")
    return addresses[0]


def peer(local, remote):
    if remote:
        if not IPv4Address(remote).is_link_local or remote in (local, "169.254.255.255"):
            raise ValueError("Choose the RX3 link-local address on the USB adapter.")
        return remote
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind((local, 0))
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        probe.settimeout(1.0)
        probe.sendto(b"RX3FIND1", ("169.254.255.255", PORT))
        data, (addr, port) = probe.recvfrom(32)
        if data != b"RX3HERE1" or port != PORT:
            raise OSError("Unexpected discovery reply on the RX3 USB network.")
        return peer(local, addr)


class ExternalReceiver(OSError):
    """A standalone receiver or a second Toolkit already has this USB link."""


def legacy_connection():
    """Detect pre-mutex receivers via the local IPv4 TCP table, without probing RX3."""
    get_table = c.WinDLL("iphlpapi").GetTcpTable
    size = c.c_uint32(0)
    for _ in range(4):
        table = c.create_string_buffer(size.value) if size.value else None
        code = get_table(table, c.byref(size), 0)
        if code == 122:  # ERROR_INSUFFICIENT_BUFFER, also if rows appeared between calls
            continue
        if code:
            raise c.WinError(code)
        entries, = struct.unpack_from("<I", table)
        for i in range(entries):
            # MIB_TCPROW state is native endian. Both IPs and ports use network order.
            state, local, _, remote, port = struct.unpack_from("<I4sI4s4s", table, 4 + 20 * i)
            if (state == 5 and int.from_bytes(port[:2], "big") == PORT
                    and IPv4Address(local).is_link_local and IPv4Address(remote).is_link_local):
                return True
        return False
    raise OSError("Could not check the Windows TCP table.")


def mutex_api():
    api = c.WinDLL("kernel32", use_last_error=True)
    api.CreateMutexW.restype = api.OpenMutexW.restype = c.c_void_p
    api.CloseHandle.argtypes = [c.c_void_p]
    return api


def external_receiver():
    if sys.platform != "win32":
        return False
    api = mutex_api()
    handle = api.OpenMutexW(0x00100000, 0, MUTEX)  # SYNCHRONIZE
    if handle:
        api.CloseHandle(handle)
        return True
    return legacy_connection()


@contextmanager
def receiver_slot():
    """Keep the named object alive for this receiver's entire reconnect loop."""
    if sys.platform != "win32":
        yield
        return
    api = mutex_api()
    handle = api.CreateMutexW(None, 0, MUTEX)
    if not handle:
        raise c.WinError(c.get_last_error())
    try:
        if c.get_last_error() == 183 or legacy_connection():  # ERROR_ALREADY_EXISTS
            raise ExternalReceiver("Master TCP is already running in another window.")
        yield
    finally:
        api.CloseHandle(handle)


class Caps(c.Structure):
    _fields_ = [("manufacturer", c.c_uint16), ("product", c.c_uint16), ("version", c.c_uint32),
                ("name", c.c_wchar * 32), ("formats", c.c_uint32), ("channels", c.c_uint16),
                ("reserved", c.c_uint16), ("support", c.c_uint32)]


def check(status):
    if status:
        raise OutputError(f"Windows audio output error 0x{status & 0xffffffff:08x}.")


class OutputError(OSError):
    """Output selection or WASAPI failed. Do not retry on a different device."""


def name(api, device):
    caps = Caps()
    check(api.waveOutGetDevCapsW(device, c.byref(caps), c.sizeof(caps)))
    return caps.name


def outputs():
    api = c.WinDLL("winmm")
    return [name(api, c.c_size_t(i)) for i in range(api.waveOutGetNumDevs())]


def preferred(devices):
    for candidate in (CABLE, "CABLE Input (VB-Audio Virtual Cable)"[:31]):
        if devices.count(candidate) == 1:
            return candidate
    # WinMM shortens names, so match the driver string only if it is unambiguous.
    cables = [d for d in devices if " (vb-audio virtual" in d.casefold()]
    return cables[0] if len(cables) == 1 else ""


def cable_index(device=None):
    devices = outputs()
    if device is None:
        device = preferred(devices)
    if not device or devices.count(device) != 1:
        raise OutputError("Select one uniquely named playback device. Check --list.")
    return devices.index(device)


class Cable:
    """Shared WASAPI client. Track queue depth separately from TCP gaps."""
    def __init__(self, rate, device=CABLE):
        self.rate = rate
        self.device = device
        self.api = c.CDLL(str(asset_dir() / "wasapi.dll"))
        self.api.cable_close.restype = None
        self.queued = c.c_uint32()
        self.resets = 0

    def __enter__(self):
        check(self.api.cable_open(cable_index(self.device), self.rate, self.device))
        return self

    def __exit__(self, *_):
        self.api.cable_close()

    def write(self, pcm):
        result = self.api.cable_write(pcm, len(pcm) // 4, c.byref(self.queued))
        if result == 1:
            self.resets += 1
        else:
            check(result)


def receive(sock, token, dry_run, *, device=CABLE, update=None):
    sock.sendall(b"RX3PLAY1" + token)
    with sock.makefile("rb") as stream:
        greeting = stream.read(12)
        if len(greeting) != 12 or greeting[:8] != b"RX3PCM01":
            raise OSError("RX3 did not confirm the connection. Check the USB mod and pairing.")
        rate, = struct.unpack_from("<I", greeting, 8)
        if rate not in (44100, 48000, 88200, 96000, 176400, 192000):
            raise OSError(f"Unsupported sample rate {rate} Hz.")
        # Bound unread PCM to roughly 45 ms at the negotiated sample rate.
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, rate * 4 * 45 // 1000)
        opening = time.monotonic()
        with nullcontext() if dry_run else Cable(rate, device) as sink:
            # The RX3 starts transmitting as soon as it sends the format.
            # Discard only the initial backlog accumulated while WASAPI
            # opened. Retain one packet for clock jitter, then play normally.
            startup = min(rate // 10, int((time.monotonic() - opening) * rate)) if sink else 0
            if startup < rate // 200:
                startup = 0
            if not update:
                print(f"RX3 stereo PCM16 {rate} Hz -> " + ("dry run" if dry_run else device))
            total = gaps = 0
            next_seq = None
            report = 0 if update else time.monotonic() + 10
            while True:
                block = stream.read(8)
                if not block and total:
                    return total
                if len(block) != 8:
                    raise OSError("Incomplete PCM header.")
                seq, count = struct.unpack("<II", block)
                if not 1 <= count <= 1024:
                    raise OSError("Invalid PCM block size.")
                pcm = stream.read(count * 4)
                if len(pcm) != count * 4:
                    raise OSError("Incomplete PCM data.")
                if next_seq is not None and seq != next_seq:
                    gaps += 1
                next_seq = (seq + 1) & 0xFFFFFFFF
                if sink is not None:
                    if startup >= count:
                        startup -= count
                    else:
                        startup = 0
                        sink.write(pcm)
                total += count
                now = time.monotonic()
                if update and now >= report and sink and sink.queued.value:
                    update(state="streaming", rate=rate, gaps=gaps, resets=sink.resets,
                           queueMs=round(sink.queued.value * 1000 / rate))
                    report = now + 0.4
                elif not update and now >= report:
                    queue = "" if sink is None else (
                        f", queue {sink.queued.value * 1000 / rate:.0f} ms, resets {sink.resets}")
                    print(f"Received {total / rate:.1f} s, sequence gaps {gaps}{queue}")
                    report = now + 10


def run(host, dry_run, once, *, device=None, stop=None, update=None, on_socket=None):
    if host and not IPv4Address(host).is_link_local:
        raise ValueError("Use the RX3 link-local USB address.")
    try:
        token = pair_path().read_bytes()
    except FileNotFoundError:
        raise ValueError("Build a USB drive with Master TCP on this PC to pair it.") from None
    if not re.fullmatch(b"[a-fA-F0-9]{64}", token):
        raise ValueError("Invalid Master TCP pairing file.")
    if not dry_run:
        if device is None:
            device = preferred(outputs())
        cable_index(device)
        if not update:
            print("Press Ctrl+C to stop the receiver.")
    stop = stop or threading.Event()
    with receiver_slot():
        _listen(host, token, dry_run, once, device, stop, update, on_socket)


def _listen(host, token, dry_run, once, device, stop, update, on_socket):
    previous = None
    while not stop.is_set():
        try:
            local = local_ip()
            remote = peer(local, host)
            if stop.is_set():
                return
            with socket.create_connection((remote, PORT), timeout=3, source_address=(local, 0)) as sock:
                if on_socket:
                    on_socket(sock)
                if stop.is_set():
                    return
                if update:
                    update(peer=remote, message="")
                else:
                    print(f"USB {local} -> {remote}")
                previous = None
                frames = receive(sock, token, dry_run, device=device, update=update)
                if not update:
                    print(f"RX3 ended the stream ({frames} stereo frames).")
                if once:
                    return
        except OutputError:
            raise
        except (OSError, subprocess.SubprocessError) as error:
            if once:
                raise
            message = "Waiting for RX3." if isinstance(error, TimeoutError) else str(error)
            if previous != message:
                if not update:
                    print(message)
                previous = message
        finally:
            if on_socket:
                on_socket(None)
        if update and not stop.is_set():
            update(state="waiting", peer="", rate=0, queueMs=0, gaps=0, resets=0, message=previous or "")
        stop.wait(1)


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="List Windows playback endpoints and exit")
    parser.add_argument("--device", help="Exact Windows playback name from --list")
    parser.add_argument("--host", help="RX3 link-local IPv4 for manual connection instead of discovery")
    parser.add_argument("--dry-run", action="store_true", help="Check the stream without playback")
    parser.add_argument("--once", action="store_true", help="Disable retries")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("The Master TCP receiver requires Windows.")
    try:
        if args.list:
            devices = outputs()
            selected = preferred(devices)
            for device in devices:
                print("*" if device == selected else "-", device)
        else:
            run(args.host, args.dry_run, args.once, device=args.device)
    except KeyboardInterrupt:
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
