#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Print what an RX3 running the now-playing module says each deck is playing.

Plug the computer into the rear USB-B port. Each line contains a JSON
object. Use --telemetry to include position, phrase maps and lookup status.

    python3 scripts/now_playing.py
    python3 scripts/now_playing.py --changes-only | your-overlay

The firewall has to let inbound UDP 50123 through. No dependency beyond the
standard library.
"""

from __future__ import annotations

import argparse
import json
import socket
import sys

PORT = 50123
VERSION = 1


_STATUS = {
    "waiting-for-track-load", "track-loading", "queued", "track-info-unavailable",
    "loader-unavailable", "track-path-invalid", "job-allocation-failed", "queue-full",
    "export-pdb-not-found", "track-not-found-in-export-pdb", "analysis-path-unsupported",
    "ext-file-not-found", "ext-invalid-or-no-pssi", "ready",
}


def _uint(value, minimum=0, maximum=0xffffffff):
    return type(value) is int and minimum <= value <= maximum


def _decks(message, legacy):
    decks = message.get("decks")
    if not isinstance(decks, list) or len(decks) != 2:
        return False
    for deck in decks:
        if not isinstance(deck, dict):
            return False
        if legacy and "loadId" in deck or not legacy and not _uint(deck.get("loadId")):
            return False
        raw = deck.get("bpmX100", 0)
        if not _uint(raw):
            return False
        deck["bpm"] = raw / 100 if deck.get("loaded") and raw else None
    return True


def _position(message):
    state = message.get("state")
    if message.get("valid") is True:
        return (state in ("playing", "paused") and _uint(message.get("beat"), 1, 65535)
                and _uint(message.get("positionFrame"), 0, 0x7fffffff))
    return (message.get("valid") is False and state in (None, "playing", "paused")
            and message.get("reason") in ("waiting-for-audio-position", "beat-grid-unavailable",
                                          "outside-beat-grid"))


def _phrases(message):
    if message.get("available") is False:
        return True
    if message.get("available") is not True:
        return False
    count, part = message.get("phraseCount"), message.get("part")
    if not (_uint(count, 1, 128) and _uint(part, 0, (count-1)//16)
            and _uint(message.get("parts")) and message["parts"] == (count+15)//16
            and _uint(message.get("mood"), 1, 3) and _uint(message.get("bank"), 0, 255)
            and _uint(message.get("endBeat"), 1, 65535) and _uint(message.get("trackId"), 1)):
        return False
    phrases = message.get("phrases")
    if not isinstance(phrases, list) or len(phrases) != min(16, count - part * 16):
        return False
    for index, phrase in enumerate(phrases, start=part * 16 + 1):
        if not isinstance(phrase, list) or len(phrase) != 8:
            return False
        if not all(_uint(field, 0, 65535) for field in phrase):
            return False
        if (phrase[0] != index or not 0 < phrase[1] < message["endBeat"]
                or not 1 <= phrase[2] <= 10 or phrase[3] > 3):
            return False
    return True


def decode(datagram: bytes) -> dict | None:
    """Accept original state packets as well as load-scoped telemetry."""
    try:
        message = json.loads(datagram.decode("utf-8"))
    except (ValueError, RecursionError):
        return None
    if not isinstance(message, dict) or not _uint(message.get("version"), VERSION, VERSION):
        return None
    kind = message.get("type")
    legacy = ("sessionId" not in message and "loadId" not in message
              and kind in ("now-playing", "track-analysis"))
    if not legacy and not _uint(message.get("sessionId"), 1):
        return None
    if kind == "now-playing":
        return message if _decks(message, legacy) else None
    if not _uint(message.get("deck"), 1, 2) or not _uint(message.get("sequence")):
        return None
    if not legacy and not _uint(message.get("loadId"), 0 if kind == "analysis-status" else 1):
        return None
    if kind == "track-analysis":
        return message if _phrases(message) else None
    if not _uint(message.get("trackId")):
        return None
    if kind == "analysis-status":
        status = message.get("status")
        return message if isinstance(status, str) and status in _STATUS else None
    if kind == "track-position" and _position(message):
        return message
    return None


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", type=int, default=PORT)
    parser.add_argument("--changes-only", action="store_true",
                        help="drop heartbeats that repeat the previous state")
    parser.add_argument("--telemetry", action="store_true",
                        help="also print position, phrase analysis and status")
    arguments = parser.parse_args(argv)

    listener = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(("", arguments.port))
    previous = None
    while True:
        datagram, sender = listener.recvfrom(4096)
        message = decode(datagram)
        if message is None:
            continue
        if message["type"] == "now-playing":
            if arguments.changes_only and message["decks"] == previous:
                continue
            previous = message["decks"]
        elif not arguments.telemetry:
            continue
        message["from"] = sender[0]
        print(json.dumps(message, ensure_ascii=False), flush=True)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        sys.exit(0)
