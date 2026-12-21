"""Check the frozen nodal channel table and report aliases without building OpenFAST."""
import argparse
from collections import defaultdict
from pathlib import Path
import re


def audit(path):
    text = path.read_text()
    ids = {name.lower(): int(value) for name, value in
           re.findall(r"::\s*(BldNd_\w+)\s*=\s*(\d+)", text, re.I)}
    limit = ids["bldnd_maxoutpts"]
    body = text.split("SUBROUTINE BldNdOuts_SetOutParam(", 1)[1]
    body = re.sub(r"!.*", "", body)

    def table(name):
        match = re.search(rf"::\s*{name}\((\d+)\)\s*=\s*\(/(.*?)/\)", body, re.S | re.I)
        if not match:
            raise ValueError(f"missing {name}")
        values = (re.findall(r"BldNd_\w+", match[2], re.I) if name == "ParamIndxAry"
                  else [v.rstrip() for v in re.findall(r'"([^"]*)"', match[2])])
        if len(values) != int(match[1]):
            raise ValueError(f"bad row count for {name}")
        return values

    names, indices, units = map(table, ("ValidParamAry", "ParamIndxAry", "ParamUnitsAry"))
    if not len(names) == len(indices) == len(units) or names != sorted(set(names)):
        raise ValueError("misaligned or unsorted channel table")
    aliases = defaultdict(list)
    for name, key, unit in zip(names, indices, units):
        aliases[ids[key.lower()]].append((name, unit))
    if set(aliases) != set(range(1, limit + 1)):
        raise ValueError("unexpected or missing channel ID")
    print(f"{len(names)} names, {len(aliases)} IDs, {len(names)-len(aliases)} extra spellings")
    for index, rows in sorted(aliases.items()):
        if len(rows) > 1:
            print(index, rows)
    return names, [ids[key.lower()] for key in indices], units


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="+")
    args = parser.parse_args()
    reference = audit(args.source[0])
    for source in args.source[1:]:
        if audit(source) != reference:
            raise ValueError(f"channel table differs in {source}")
