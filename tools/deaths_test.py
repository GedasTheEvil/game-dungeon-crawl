#!/usr/bin/env python3
"""Tests of tools/deaths.py on a small death log (make check runs it)."""

import io
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import deaths  # noqa: E402

HEADER = "when\tversion\tcharacter\tdifficulty\tlevel\tzone\tcol\trow\tcause\tplayer_level\tmax_hp\tsince_save_ms\tdeaths"
ROWS = [
    "2026-12-01 10:00:00\t1.20.0\tarcheologist\tnormal\t1\ttomb_entrance\t10\t5\tspikes\t1\t50\t4000\t1",
    "2026-12-02 10:00:00\t1.20.0\tarcheologist\tnormal\t1\ttomb_entrance\t10\t5\tgiant rat\t2\t60\t10000\t2",
    "2026-12-03 10:00:00\t1.20.0\tpriest\teasy\t2\tbat_galleries\t30\t7\tspikes\t3\t70\t20000\t1",
]


def log(rows=ROWS):
    f = tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False)
    f.write("\n".join([HEADER, *rows]) + "\n")
    f.close()
    return f.name


class Deaths(unittest.TestCase):
    def test_counts(self):
        rows = deaths.load(log())
        self.assertEqual(deaths.counted(rows, lambda r: r["cause"])[0], ("spikes", 2))
        self.assertEqual(deaths.counted(rows, lambda r: r["difficulty"]), [("normal", 2), ("easy", 1)])
        self.assertEqual(deaths.counted(rows, lambda r: f"{r['col']},{r['row']}")[0], ("10,5", 2))

    def test_replay(self):
        self.assertEqual(deaths.replay_stats(deaths.load(log())), (10.0, 20.0))
        self.assertIsNone(deaths.replay_stats([]))

    def test_since(self):
        self.assertEqual(len(deaths.load(log(), "2026-12-02")), 2)
        self.assertEqual(len(deaths.load(log(), "2027-01-01")), 0)

    def test_short_line_skipped(self):
        self.assertEqual(len(deaths.load(log([*ROWS, "2026-12-04 1\tbroken"]))), 3)

    def test_summary(self):
        text = deaths.summary(deaths.load(log()))
        for part in ("Deaths: 3", "Per level:", "Per zone:", "Per cause:", "Per difficulty:", "Top 10 cells", "median 10.0 s, max 20.0 s"):
            self.assertIn(part, text)
        self.assertEqual(deaths.summary([]), "No deaths.")

    def test_main(self):
        with redirect_stdout(io.StringIO()) as out, redirect_stderr(io.StringIO()):
            self.assertEqual(deaths.main([log(), "--since", "2026-12-03"]), 0)
            self.assertEqual(deaths.main(["/nonexistent/deaths.tsv"]), 1)
        self.assertIn("Deaths: 1", out.getvalue())


if __name__ == "__main__":
    unittest.main()
