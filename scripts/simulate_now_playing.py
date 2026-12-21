#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Send diagnostic Toolkit v1 fixtures or replay listener JSONL via loopback only."""
import argparse
import json
from pathlib import Path
import socket
import time

if __package__:
    from .now_playing import PORT, VERSION, decode
else:
    from now_playing import PORT, VERSION, decode

SCENARIOS = ('normal', 'reorder', 'loss', 'clear')


def packets(sequence, scenario):
    session_id = 12345
    load_ids = {1: 1, 2: 2}

    def message(kind, offset, **fields):
        return {'type': kind, 'version': VERSION, 'sessionId': session_id,
                'sequence': (sequence + offset) & 0xffffffff, **fields}

    decks = [dict(deck=i, loaded=True, onAir=(i == 1), trackId=100+i,
                  loadId=load_ids[i], bpmX100=bpm, tempoRaw=0, playModeRaw=0,
                  title=f'SIM Deck {i}')
             for i, bpm in ((1, 12800), (2, 17400))]
    yield message('now-playing', 0, reason='heartbeat', decks=decks)

    def phrase_part(deck, offset, part, count):
        return message('track-analysis', offset, deck=deck, trackId=100+deck,
                       loadId=load_ids[deck], available=True, mood=deck,
                       endBeat=count*8+1, bank=0,
                       phraseCount=count, part=part, parts=(count+15)//16,
                       phrases=[[i+1, i*8+1, 1+i%3, 0, 0, 0, 0, 0]
                                for i in range(part*16, min(count, part*16+16))])

    first, second = phrase_part(1, 1, 0, 17), phrase_part(1, 2, 1, 17)
    if scenario == 'reorder':
        yield second
        yield second
        yield first
    else:
        yield first
        if scenario != 'loss':
            yield second
    yield phrase_part(2, 3, 0, 6)
    if scenario == 'clear':
        yield message('track-analysis', 4, deck=1, loadId=load_ids[1],
                      available=False)


def replay(path):
    with path.open('rb') as lines:
        for number, line in enumerate(lines, start=1):
            if not line.strip():
                continue
            payload = line.strip()
            if len(payload) > 4096 or decode(payload) is None:
                raise ValueError(f'line {number}: invalid or unsupported Toolkit v1 packet')
            yield payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--scenario', choices=SCENARIOS, default='normal')
    parser.add_argument('--replay', type=Path, help='JSONL output from scripts/now_playing.py')
    parser.add_argument('--sequence', type=int, default=1)
    parser.add_argument('--repeat', type=int, default=1, help='fixture bursts, one per second')
    parser.add_argument('--delay-ms', type=int, default=30, help='spacing between packets')
    args = parser.parse_args()
    if not (0 <= args.sequence <= 0xffffffff and 1 <= args.repeat <= 3600 and
            0 <= args.delay_ms <= 1000) or (args.replay and args.repeat != 1):
        parser.error('invalid sequence, repeat or delay')
    sent = 0
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            for i in range(args.repeat):
                datagrams = replay(args.replay) if args.replay else (
                    json.dumps(row, separators=(',', ':')).encode()
                    for row in packets(args.sequence + i*8, args.scenario))
                for payload in datagrams:
                    sock.sendto(payload, ('127.0.0.1', PORT))
                    sent += 1
                    time.sleep(args.delay_ms/1000)
                if i+1 < args.repeat:
                    time.sleep(1)
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
    print(f'Sent {sent} Toolkit v1 datagrams to 127.0.0.1:{PORT}')


if __name__ == '__main__':
    main()
