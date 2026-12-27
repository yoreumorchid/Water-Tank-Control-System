"""Run from the repository root with python -B -m unittest discover -s tests."""
import csv
import io
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

import analyse_part3 as analysis


LOGS = Path(__file__).resolve().parents[1] / "logs"
FIFO = LOGS / "part3_fifo.txt"
URGENT = LOGS / "part3_urgent_first.txt"


class GenerationTest(unittest.TestCase):
    def test_compare_by_id_even_in_reverse_file_order(self):
        with tempfile.TemporaryDirectory() as folder, redirect_stdout(io.StringIO()):
            output = Path(folder) / "inputs.csv"
            analysis.main([URGENT, FIFO], output)
            with output.open(newline="") as source:
                rows = list(csv.DictReader(source))
            self.assertEqual([int(r["msg_id"]) for r in rows], list(range(1, 22)))
            self.assertEqual([r["msg_id"] for r in rows if r["type"] == "HighWater"], ["3", "21"])
            for field, path in [("fifo_event_us", FIFO), ("urgent_first_event_us", URGENT)]:
                events = analysis.load(path)["gen"]
                for i, row in enumerate(rows, 1):
                    self.assertEqual(int(row[field]), events[i]["event"])
                    self.assertEqual(int(row["abs_diff_us"]),
                                     abs(int(row["fifo_event_us"]) - int(row["urgent_first_event_us"])))

    def test_exact_and_one_microsecond_apart(self):
        # Isolate the comparison from any particular Wokwi run's timing.
        fifo, urgent = analysis.load(FIFO), analysis.load(URGENT)
        for i, g in fifo["gen"].items():
            urgent["gen"][i]["event"] = g["event"]
        with redirect_stdout(io.StringIO()):
            self.assertTrue(analysis.compare_inputs([fifo, urgent]))
            urgent["gen"][14]["event"] += 1
            self.assertFalse(analysis.compare_inputs([fifo, urgent]))

    def test_reject_same_policy(self):
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "one FIFO"):
            analysis.main([FIFO, FIFO])

    def test_reject_duplicate_id_before_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / "duplicate.txt"
            log.write_text("GEN,1,Routine,100,100411,OK\n" + FIFO.read_text(encoding="utf-8"),
                           encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "duplicate GEN ID 1"):
                analysis.load(log)

    def test_reject_inconsistent_or_incomplete_trace(self):
        for field, value, reason in [
            ("type", "HighWater", "expected Routine"),
            ("planned", 101, "expected Routine"),
            ("status", "QUEUE_FULL", "not queued"),
        ]:
            with self.subTest(field=field), self.assertRaisesRegex(SystemExit, reason):
                run = analysis.load(FIFO)
                run["gen"][1][field] = value
                analysis.validate(FIFO, run)
        for tag in ("gen", "tx", "rx"):
            with self.subTest(tag=tag), self.assertRaisesRegex(SystemExit, "IDs"):
                run = analysis.load(FIFO)
                del run[tag][3]
                analysis.validate(FIFO, run)

    def test_reject_changed_message_in_transit(self):
        for tag in ("tx", "rx"):
            for field, value in [("type", "Routine"), ("event", -1)]:
                with self.subTest(tag=tag, field=field), self.assertRaisesRegex(SystemExit, "in transit"):
                    run = analysis.load(URGENT)
                    run[tag][3][field] = value
                    analysis.validate(URGENT, run)


if __name__ == "__main__":
    unittest.main()
