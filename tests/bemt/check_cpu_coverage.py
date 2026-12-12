"""Audit existing GNU gcov reports for the BEMT/DBEMT CPU port at 12fa3fc."""
import argparse
from pathlib import Path
import re


def audit(path, routines, require_outcomes):
    active = None
    seen = set()
    directions = 0
    for line in path.read_text().splitlines():
        if line.startswith("function "):
            active = None
            match = re.match(r"function \S+_MOD_(\w+) called (\d+)", line)
            if match and match[1] in routines:
                active = match[1]
                if not int(match[2]):
                    raise ValueError(f"Uncalled: {active}")
                seen.add(active)
        if active and line.startswith("branch"):
            directions += 1
            if "never executed" in line or (require_outcomes and re.search(r"taken 0\b", line)):
                raise ValueError(f"{active}: {line}")
        if active and re.match(r"\s*(#####|=====):", line):
            raise ValueError(f"{active}: {line}")
    if seen != routines or not directions:
        raise ValueError(f"Missing functions or branch data: {routines - seen}")
    print(path.name, len(seen), "routines,", directions, "gcov directions at reached sites: PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bemt", type=Path)
    parser.add_argument("dbemt", type=Path)
    args = parser.parse_args()
    audit(args.bemt, set("""
        getrelativevelocity transform_clcd_to_cxcy inductionfactors0 gettangentialinduction
        inductionfactors2 ac_val axialinductionfromempiricalthrust axialinductionfromglauertmomentum
        getempiricalcoefficients secondordercoeffc1 sortroots swapint gethubtiplosscorrection
    """.split()), True)
    # Check reached executable lines, including error guards. Generated runtime
    # checks and abort propagation need not take both outcomes.
    audit(args.dbemt, set("""
        dbemt_updatestates computetau1 computetau2 dbemt_calcoutput dbemt_calccontstatederiv
        dbemt_rk4 dbemt_ab4 dbemt_abm4
    """.split()), False)
