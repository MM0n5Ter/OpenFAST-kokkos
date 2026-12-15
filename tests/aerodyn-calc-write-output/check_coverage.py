"""Summarize source lines and GCC branch directions for the output unit."""
import argparse
from collections import defaultdict
from pathlib import Path
import re

RANGES = [
    ("geometry helpers", 43, 82),
    ("driver and dispatch", 86, 158),
    ("common output", 160, 429),
    ("BEMT output", 431, 521),
    ("FVW output", 528, 601),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gcov_report", type=Path)
    args = parser.parse_args()
    lines = defaultdict(list)
    branches = defaultdict(list)
    number = 0
    for line in args.gcov_report.read_text().splitlines():
        record = re.match(r"\s*([^:]+):\s*(\d+):(.*)", line)
        if record:
            count, location, _ = record.groups()
            number = int(location)
            if count.strip() != "-":
                lines[number].append(count.strip().rstrip("*"))
        elif line.startswith("branch "):
            hit = re.search(r"\btaken (\d+)\b", line)
            branches[number].append(int(hit[1]) if hit else 0)
    missing_any = False
    for name, first, last in RANGES:
        covered = [line for line in range(first, last + 1) if line in lines]
        directions = [hit for line in range(first, last + 1) for hit in branches[line]]
        if not covered or not directions:
            raise ValueError(f"Missing coverage data for {name}")
        missed = [line for line in covered if not any(c.isdigit() and int(c) > 0 for c in lines[line])]
        print(f"{name}: lines {len(covered)-len(missed)}/{len(covered)}, "
              f"directions {sum(hit > 0 for hit in directions)}/{len(directions)}")
        if missed:
            print("  Unexecuted source lines:", *missed)
            missing_any = True
    return int(missing_any)


if __name__ == "__main__":
    raise SystemExit(main())
