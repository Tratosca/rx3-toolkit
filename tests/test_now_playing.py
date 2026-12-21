# SPDX-License-Identifier: MPL-2.0
import json
import unittest

from scripts.now_playing import decode


class NowPlayingTests(unittest.TestCase):
    def test_simulator_reorders_and_duplicates_without_changing_sequence(self):
        from scripts.simulate_now_playing import packets
        messages = list(packets(90, "reorder"))
        self.assertEqual(messages[0]["sequence"], 90)
        self.assertEqual([row["sequence"] for row in messages[1:]], [92, 92, 91, 93])
        self.assertEqual({row["deck"] for row in messages[0]["decks"]}, {1, 2})
        for message in messages:
            self.assertIsNotNone(decode(json.dumps(message).encode()))

    def test_simulator_loss_and_invalidation(self):
        from scripts.simulate_now_playing import packets
        loss = list(packets(20, "loss"))[1:]
        self.assertEqual([(p["deck"], p["part"]) for p in loss], [(1, 0), (2, 0)])
        cleared = list(packets(20, "clear"))[-1]
        self.assertIs(cleared["available"], False)
        self.assertEqual(cleared["deck"], 1)

    def test_original_state_packets_are_supported(self):
        message = {"type": "now-playing", "version": 1,
                   "decks": [{"loaded": True, "bpmX100": 13000}, {"loaded": False}]}
        self.assertEqual(decode(json.dumps(message).encode())["decks"][0]["bpm"], 130)
        message["decks"][0]["loadId"] = 1
        self.assertIsNone(decode(json.dumps(message).encode()))

    def test_malformed_packets_do_not_stop_the_listener(self):
        from scripts.simulate_now_playing import packets
        partial = list(packets(10, "normal"))[1]
        for field, value in (("parts", 3), ("part", 2), ("phrases", []), ("loadId", False)):
            self.assertIsNone(decode(json.dumps({**partial, field: value}).encode()))
        self.assertIsNone(decode(b"[" * 1500 + b"]" * 1500))

    def test_phrase_analysis_packets_are_validated(self):
        message = {
            "type": "track-analysis",
            "version": 1,
            "sessionId": 10,
            "sequence": 12,
            "deck": 1,
            "loadId": 3,
            "available": True,
            "trackId": 501,
            "mood": 1,
            "endBeat": 65,
            "bank": 0,
            "phraseCount": 2,
            "part": 0,
            "parts": 1,
            "phrases": [[1, 1, 1, 2, 0, 0, 0, 0],
                        [2, 33, 2, 3, 35, 0, 0, 0]],
        }
        self.assertEqual(decode(json.dumps(message).encode()), message)

        message["phrases"][1][0] = 3
        self.assertIsNone(decode(json.dumps(message).encode()))

    def test_track_changes_can_clear_a_phrase_map(self):
        message = {
            "type": "track-analysis",
            "version": 1,
            "sessionId": 10,
            "sequence": 13,
            "deck": 2,
            "loadId": 4,
            "available": False,
        }
        self.assertEqual(decode(json.dumps(message).encode()), message)

    def test_phrase_analysis_status_reports_loader_progress(self):
        message = {
            "type": "analysis-status",
            "version": 1,
            "sessionId": 10,
            "sequence": 14,
            "deck": 1,
            "trackId": 101,
            "loadId": 5,
            "status": "track-not-found-in-export-pdb",
        }
        self.assertEqual(decode(json.dumps(message).encode()), message)

        message["status"] = "mystery"
        self.assertIsNone(decode(json.dumps(message).encode()))
        message["status"] = ["ready"]
        self.assertIsNone(decode(json.dumps(message).encode()))

    def test_regular_deck_telemetry_still_decodes_bpm(self):
        message = {
            "type": "now-playing",
            "version": 1,
            "sessionId": 10,
            "decks": [
                {"deck": 1, "loaded": True, "loadId": 3, "bpmX100": 12750},
                {"deck": 2, "loaded": False, "loadId": 4, "bpmX100": 0},
            ],
        }
        decoded = decode(json.dumps(message).encode())
        self.assertEqual(decoded["decks"][0]["bpm"], 127.5)
        self.assertIsNone(decoded["decks"][1]["bpm"])

    def test_track_position_requires_a_real_absolute_beat_and_load_identity(self):
        message = {
            "type": "track-position",
            "version": 1,
            "sessionId": 10,
            "sequence": 20,
            "deck": 1,
            "trackId": 101,
            "loadId": 8,
            "valid": True,
            "beat": 45,
            "state": "playing",
            "positionFrame": 1_234_567,
        }
        self.assertEqual(decode(json.dumps(message).encode()), message)

        message["beat"] = 0
        self.assertIsNone(decode(json.dumps(message).encode()))
        message["beat"] = 45
        message["loadId"] = 0
        self.assertIsNone(decode(json.dumps(message).encode()))

    def test_track_position_can_explicitly_report_unavailable_sync(self):
        message = {
            "type": "track-position",
            "version": 1,
            "sessionId": 10,
            "sequence": 21,
            "deck": 1,
            "trackId": 101,
            "loadId": 8,
            "valid": False,
            "reason": "beat-grid-unavailable",
        }
        self.assertEqual(decode(json.dumps(message).encode()), message)


if __name__ == "__main__":
    unittest.main()
