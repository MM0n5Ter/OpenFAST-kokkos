"""Compare complete paired CTest JUnit reports by test name."""
import argparse
from collections import Counter
import csv
from pathlib import Path
import xml.etree.ElementTree as ET


def load(path, expected):
    cases = {}
    for case in ET.parse(path).iter("testcase"):
        name = case.attrib["name"]
        if name in cases:
            raise ValueError(f"Duplicate test {name!r} in {path}")
        failure = next((tag for tag in ("error", "failure", "skipped")
                        if case.find(tag) is not None), None)
        state = failure or case.get("status", "unknown")
        cases[name] = "passed" if state == "run" else state
    if len(cases) != expected:
        raise ValueError(f"Expected {expected} cases in {path}, found {len(cases)}")
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pin", type=Path)
    parser.add_argument("overlay", type=Path)
    parser.add_argument("csv", type=Path)
    parser.add_argument("--expected", type=int, default=209)
    args = parser.parse_args()
    pin = load(args.pin, args.expected)
    overlay = load(args.overlay, args.expected)
    print("Pin", dict(Counter(pin.values())))
    print("Overlay", dict(Counter(overlay.values())))
    regressions = []
    counts = Counter()
    with args.csv.open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(("test", "pin", "overlay", "comparison"))
        for name in sorted(pin.keys() | overlay.keys()):
            before = pin.get(name, "missing")
            after = overlay.get(name, "missing")
            if "missing" in (before, after):
                result = "registration difference"
            elif before not in {"passed", "failure", "error"} or after not in {"passed", "failure", "error"}:
                result = "incomplete execution"
            elif before == "passed" and after != "passed":
                result = "regression"
            elif before != "passed" and after == "passed":
                result = "improved"
            elif before != after:
                result = "changed non-pass"
            elif before != "passed":
                result = "shared non-pass"
            else:
                result = "matched pass"
            counts[result] += 1
            writer.writerow((name, before, after, result))
            if result != "matched pass":
                print(f"{result} | {name} | {before} -> {after}")
            if result in {"registration difference", "incomplete execution", "regression", "changed non-pass"}:
                regressions.append(name)
    print("Comparison", dict(counts))
    return int(bool(regressions))


if __name__ == "__main__":
    raise SystemExit(main())
