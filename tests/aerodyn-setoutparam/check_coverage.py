"""Extract source coverage for SetOutParam from GNU gcov -b -c output."""
import argparse
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()

    active = False
    ended = False
    found = set()
    missed = []
    directions = taken = 0
    for line in args.report.read_text().splitlines():
        record = re.match(r"\s*([^:]+):\s*(\d+):(.*)", line)
        if record:
            count, number, source = record.groups()
            if re.match(r"\s*subroutine SetOutParam\(", source, re.I):
                active = True
            if active and count != "-":
                found.add(int(number))
                if count.rstrip("*") in {"#####", "=====", "0"}:
                    missed.append(f"{number}: {source.strip()}")
            if active and re.match(r"\s*end subroutine SetOutParam\b", source, re.I):
                ended = True
                break
        elif active and line.startswith("branch "):
            directions += 1
            hits = re.search(r"\btaken (\d+)\b", line)
            if hits and int(hits[1]):
                taken += 1
    if not ended or not found or not directions:
        raise ValueError("SetOutParam or branch information missing")
    print(f"SetOutParam source lines hit: {len(found)-len(missed)}/{len(found)}")
    print(f"gcov branch directions taken: {taken}/{directions}")
    for line in missed:
        print(line)
    if missed:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
