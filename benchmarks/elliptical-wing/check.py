#!/usr/bin/env python3
"""Verify the published inputs and regenerate the CPU tables offline."""
import json
import math
from pathlib import Path
from tempfile import TemporaryDirectory

from pack import unpack
from prepare import prepare_all
from render import render
from run import read_csv, sha

HERE = Path(__file__).resolve().parent


def verify_decks(raw, scratch):
    prepare_all(scratch)

    def hashes(root):
        return {p.relative_to(root): sha(p) for p in root.glob("*/*/input/*")}

    if hashes(raw) != hashes(scratch):
        raise ValueError("Archived decks differ from pinned r-test preparation")


def match(expected, actual):
    old, new = read_csv(expected), read_csv(actual)
    if len(old) != len(new) or not old or old[0].keys() != new[0].keys():
        raise ValueError(f"Table dimensions changed in {expected}")
    for line, (a, b) in enumerate(zip(old, new), start=2):
        for field, value in a.items():
            if value != b[field] and not math.isclose(
                float(value), float(b[field]), rel_tol=1e-10, abs_tol=1e-28
            ):
                raise ValueError(f"{expected}:{line} {field} differs from the archived runs")


def check():
    with TemporaryDirectory() as work:
        work = Path(work)
        raw = work / "raw"
        unpack(HERE, raw)
        verify_decks(raw, work / "prepared")
        home = render(raw, work)
        tables = set()
        for group in ("perf", "report", "reference"):
            expected = {f.relative_to(HERE) for f in (HERE / group).glob("*.csv")}
            if expected != {f.relative_to(home) for f in (home / group).glob("*.csv")}:
                raise ValueError(f"Table list changed in {group}")
            tables.update(expected)
        for table in sorted(tables):
            match(HERE / table, home / table)
        theory = Path("reference/theory.json")
        expected, actual = [json.loads((root / theory).read_text()) for root in (HERE, home)]
        if expected.keys() != actual.keys() or any(
            not math.isclose(v, actual[k], rel_tol=1e-13) for k, v in expected.items()
        ):
            raise ValueError("Theory values changed")
        for ext in ("png", "pdf"):
            figs = {p.name for p in (HERE / "report/figures").glob("*." + ext)}
            if len(figs) != 4 or figs != {p.name for p in (home / "report/figures").glob("*." + ext)}:
                raise ValueError(f"Unexpected {ext} figures")
        print(
            f"Verified {len(tables)} tables and the lifting-line reference. Rebuilt four figures and the PDF."
        )


if __name__ == "__main__":
    check()
