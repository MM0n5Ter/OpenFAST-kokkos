#!/usr/bin/env python3
"""Compare a pin run directory with a port run directory (unit adi-driver smoke). The two executables carry different
version banners (the pin tree was built from a git checkout, the worktree build has no git hash) and build dates, so:
  *.out     byte-identical from line 8 (lines 1-7: banner);
  *.outb    byte-identical after the version string in the header (the data and channel names follow it);
  other     text with run dates/times, build dates and version strings masked; binary files byte-identical.
stdout.log, rc, .start, __pycache__ are skipped (stdout: smoke_cmp.py --stdout <a> <b> prints 0 when equal). Prints "<files> <differing>"; names of
differing files go to --log.
  smoke_cmp.py <pin dir> <port dir> [--log FILE]
"""
import os
import re
import sys

SKIP = {"stdout.log", "rc", ".start", "time.txt"}
VER = re.compile(rb"commit (?:HEAD-HASH-NOTFOUND|[0-9a-f]{7,40})|-(?:HEAD-HASH-NOTFOUND|[0-9a-f]{8})\b")
DATE = re.compile(rb"\d{1,2}-[A-Z][a-z]{2}-\d{4}|[A-Z][a-z]{2} +\d{1,2} \d{4}")
TIME = re.compile(rb"\d{2}:\d{2}:\d{2}")
TIMING = re.compile(rb"(Total Real Time|Total CPU Time|Simulation CPU Time|Simulated Time Ratio|Simulation Time|Time Ratio)[^\n]*")


def mask(b):
    b = VER.sub(b"<ver>", b)
    b = DATE.sub(b"<date>", b)
    b = TIME.sub(b"<time>", b)
    return TIMING.sub(b"<timing>", b)


def files(d):
    out = set()
    for root, dirs, fs in os.walk(d):
        dirs[:] = [x for x in dirs if x != "__pycache__"]
        for f in fs:
            if f not in SKIP:
                out.add(os.path.relpath(os.path.join(root, f), d))
    return out


def after_version(b):
    m = VER.search(b)
    return b[m.end():] if m else b


def stdout_lines(p):
    # screen output: also drop VTK reader warnings (timestamps, addresses), the pyOpenFAST loader lines and the port's
    # "[ofk...] mode" announcements (printed by the ofk runtime of earlier units, not by this unit)
    # progress lines (carriage returns) and the RunTimes block depend on wall-clock time: split at CR, drop blank lines
    keep = [l for l in open(p, "rb").read().replace(b"\r", b"\n").split(b"\n") if l.strip() and b"Simulated Time:" not in l
            and not TIMING.search(l) and b"Estimated final completion" not in l]
    keep = [l for l in keep
            if b"vtkXMLDataReader" not in l and not l.startswith(b"[ofk") and b"Loading library from" not in l and b"Importing 'driver_utilities'" not in l]
    return [re.sub(rb"\.(ref1|ref2|adi|pin)\b", b".<run>", mask(l)) for l in keep]


def main():
    if sys.argv[1] == "--stdout":
        print(0 if stdout_lines(sys.argv[2]) == stdout_lines(sys.argv[3]) else 1)
        return
    a, b = sys.argv[1], sys.argv[2]
    log = sys.argv[sys.argv.index("--log") + 1] if "--log" in sys.argv else None
    fa, fb = files(a), files(b)
    bad = sorted(fa ^ fb)
    n = 0
    for f in sorted(fa & fb):
        n += 1
        x = open(os.path.join(a, f), "rb").read()
        y = open(os.path.join(b, f), "rb").read()
        if x == y:
            continue
        if f.endswith(".out"):
            ok = x.split(b"\n")[7:] == y.split(b"\n")[7:]
        elif f.endswith(".outb"):
            ok = after_version(x) == after_version(y)
        elif b"\0" in x[:4096] or b"\0" in y[:4096]:
            ok = False
        else:
            ok = mask(x) == mask(y)
        if not ok:
            bad.append(f)
    if log:
        with open(log, "a") as L:
            L.write(f"== smoke {a} vs {b}\n")
            for f in bad:
                L.write(f"    DIFF {f}\n")
    print(n, len(bad))


main()
