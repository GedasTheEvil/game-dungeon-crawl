#!/usr/bin/env python3
"""Summaries of the death log saves/deaths.tsv (plan death-log): deaths per level, zone, cause and difficulty, the
top cells, the time since the last save. Python standard library only.

  tools/deaths.py [FILE] [--since YYYY-MM-DD] [--top N]
"""

import argparse
import csv
import statistics
import sys
from collections import Counter
from pathlib import Path

DEFAULT_FILE = Path(__file__).resolve().parent.parent / "saves" / "deaths.tsv"


def load(path, since=None):
    """The rows of the file (dicts by the header's columns) from `since` (a date string) on. A short line is skipped."""
    with open(path, newline="") as f:
        rows = [r for r in csv.DictReader(f, delimiter="\t") if None not in r.values() and None not in r]
    return [r for r in rows if since is None or r["when"][:10] >= since]


def counted(rows, key):
    """(value, count) pairs, most deaths first, a tie by value."""
    counts = Counter(key(r) for r in rows)
    return sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))


def replay_stats(rows):
    """(median, max) of the play time since the last save, in seconds; None without rows."""
    times = [int(r["since_save_ms"]) / 1000 for r in rows]
    return (statistics.median(times), max(times)) if times else None


def table(title, pairs, limit=None):
    lines = [title]
    for value, count in pairs[:limit]:
        lines.append(f"  {count:5d}  {value}")
    return lines


def summary(rows, top=10):
    if not rows:
        return "No deaths."
    out = [f"Deaths: {len(rows)}  ({rows[0]['when'][:10]} .. {rows[-1]['when'][:10]})", ""]
    out += table("Per level:", sorted(counted(rows, lambda r: int(r["level"])), key=lambda kv: kv[0]))
    out += [""] + table("Per zone:", counted(rows, lambda r: r["zone"]))
    out += [""] + table("Per cause:", counted(rows, lambda r: r["cause"]))
    out += [""] + table("Per difficulty:", counted(rows, lambda r: r["difficulty"]))
    out += [""] + table(f"Top {top} cells (level col,row):", counted(rows, lambda r: f"{r['level']} {r['col']},{r['row']}"), top)
    median, longest = replay_stats(rows)
    out += ["", f"Play since the last save: median {median:.1f} s, max {longest:.1f} s"]
    return "\n".join(out)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("file", nargs="?", default=str(DEFAULT_FILE), help="the death log (default saves/deaths.tsv)")
    ap.add_argument("--since", metavar="DATE", help="only deaths from this date on (YYYY-MM-DD)")
    ap.add_argument("--top", type=int, default=10, help="how many cells to list")
    args = ap.parse_args(argv)
    if not Path(args.file).exists():
        print(f"No death log at {args.file}", file=sys.stderr)
        return 1
    print(summary(load(args.file, args.since), args.top))
    return 0


if __name__ == "__main__":
    sys.exit(main())
