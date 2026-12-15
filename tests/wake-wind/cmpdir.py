#!/usr/bin/env python3
"""Compare every output file of two run directories (unit 4b, wake-wind).

  cmpdir.py <dirA> <dirB> [--log FILE]

Prints one line "<files> <differing> <masked>": files compared, files that differ, and files equal only after
masking run-volatile text. The masked text is the run date and wall-clock time that OpenFAST writes into
headers ("generated on 11-Dec-2026 at 12:12:06", .outb FileID string included) and timing lines of the summary
files ("Total Real Time", "Total CPU Time", "Simulation CPU Time", "Simulated Time Ratio", "Simulation Time").
The mask replaces bytes in place (same length), so it cannot hide a difference in binary data outside those strings.
stdout.log and time.txt (wall times) are not compared. Differing names go to --log.
"""
import os
import re
import sys

SKIP = {"stdout.log", "time.txt"}
DATE = re.compile(rb"\d{1,2}-[A-Z][a-z]{2}-\d{4}")
TIME = re.compile(rb"\d{2}:\d{2}:\d{2}")
TIMING = re.compile(rb"(Total Real Time|Total CPU Time|Simulation CPU Time|Simulated Time Ratio|Simulation Time)[^\n]*")


def mask(b):
    b = DATE.sub(lambda m: b"#" * len(m.group(0)), b)
    b = TIME.sub(lambda m: b"#" * len(m.group(0)), b)
    return TIMING.sub(lambda m: b"#" * len(m.group(0)), b)


def files(d):
    out = set()
    for root, _, fs in os.walk(d):
        for f in fs:
            if f not in SKIP:
                out.add(os.path.relpath(os.path.join(root, f), d))
    return out


def main():
    a, b = sys.argv[1], sys.argv[2]
    log = sys.argv[sys.argv.index("--log") + 1] if "--log" in sys.argv else None
    fa, fb = files(a), files(b)
    bad, masked, notes = 0, 0, []
    for f in sorted(fa ^ fb):
        bad += 1
        notes.append("only in one: " + f)
    for f in sorted(fa & fb):
        x = open(os.path.join(a, f), "rb").read()
        y = open(os.path.join(b, f), "rb").read()
        if x == y:
            continue
        if len(x) == len(y) and mask(x) == mask(y):
            masked += 1
            notes.append("masked-equal: " + f)
        else:
            bad += 1
            notes.append("DIFF " + f)
    if log:
        with open(log, "a") as L:
            L.write("== %s vs %s\n" % (a, b))
            for n in notes:
                L.write("    %s\n" % n)
    print(len(fa & fb), bad, masked)


if __name__ == "__main__":
    main()
